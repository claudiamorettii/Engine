#include "Globals.h"
#include "Scene.h"

#include "Application.h"
#include "D3D12Module.h"
#include "CameraRig.h"
#include "GpuResources.h"
#include "DescriptorCache.h"
#include "ReadData.h"

#include <algorithm>
#include <winreg.h>

bool Scene::init()
{
    struct Vertex
    {
        Vector3 position;
        Vector2 uv;
    };

    static const Vertex vertices[6] =
    {
        { Vector3(-1.0f, -1.0f, 0.0f), Vector2(-0.2f, 1.2f) },
        { Vector3(-1.0f,  1.0f, 0.0f), Vector2(-0.2f, -0.2f) },
        { Vector3( 1.0f,  1.0f, 0.0f), Vector2( 1.2f, -0.2f) },
        { Vector3(-1.0f, -1.0f, 0.0f), Vector2(-0.2f, 1.2f) },
        { Vector3( 1.0f,  1.0f, 0.0f), Vector2( 1.2f, -0.2f) },
        { Vector3( 1.0f, -1.0f, 0.0f), Vector2( 1.2f, 1.2f) },
    };

    vertexBuffer = app->getResources()->createDefaultBuffer(vertices, sizeof(vertices), "QuadVB");
    if (!vertexBuffer)
        return false;

    vertexBufferView.BufferLocation = vertexBuffer->GetGPUVirtualAddress();
    vertexBufferView.StrideInBytes = sizeof(Vertex);
    vertexBufferView.SizeInBytes = sizeof(vertices);

    if (!createRootSignature() || !createPSO())
        return false;

    texture = app->getResources()->createTextureFromFile(std::wstring(L"Assets/Textures/dog.dds"));
    if (!texture)
        return false;

    textureDescriptor = app->getDescriptors()->allocTable();
    textureDescriptor.createTextureSRV(texture.Get());

    D3D12Module* d3d12 = app->getD3D12();
    debugDraw = std::make_unique<DebugDrawPass>(d3d12->getDevice(), d3d12->getDrawCommandQueue(), false);
    gui = std::make_unique<ImGuiPass>(d3d12->getDevice(), d3d12->getHWnd());

    // Read the CPU name from the registry for the diagnostics panel.
    HKEY key;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", 0, KEY_READ, &key) == ERROR_SUCCESS)
    {
        char value[256] = {};
        DWORD size = sizeof(value);
        if (RegQueryValueExA(key, "ProcessorNameString", nullptr, nullptr, reinterpret_cast<LPBYTE>(value), &size) == ERROR_SUCCESS)
            cpuName = value;
        RegCloseKey(key);
    }

    SYSTEM_INFO sysInfo = {};
    GetSystemInfo(&sysInfo);
    cpuCores = sysInfo.dwNumberOfProcessors;

    return true;
}

bool Scene::cleanUp()
{
    gui.reset();
    return true;
}

void Scene::render()
{
    gui->startFrame();

    D3D12Module* d3d12 = app->getD3D12();
    CameraRig* camera = app->getCamera();
    DescriptorCache* descriptors = app->getDescriptors();
    SamplerLibrary* samplers = app->getSamplers();

    ID3D12GraphicsCommandList* commandList = d3d12->getCommandList();

    commandList->Reset(d3d12->getCommandAllocator(), pso.Get());

    CD3DX12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        d3d12->getBackBuffer(),
        D3D12_RESOURCE_STATE_PRESENT,
        D3D12_RESOURCE_STATE_RENDER_TARGET);
    commandList->ResourceBarrier(1, &barrier);

    unsigned width = d3d12->getWindowWidth();
    unsigned height = d3d12->getWindowHeight();

    Matrix model = Matrix::Identity;
    const Matrix& view = camera->getView();
    Matrix proj = camera->getPerspectiveProj(float(width) / float(height));
    Matrix mvp = (model * view * proj).Transpose();

    D3D12_VIEWPORT viewport = { 0.0f, 0.0f, float(width), float(height), 0.0f, 1.0f };
    D3D12_RECT scissor = { 0, 0, LONG(width), LONG(height) };

    const float clearColor[4] = { 0.2f, 0.2f, 0.2f, 1.0f };
    D3D12_CPU_DESCRIPTOR_HANDLE rtv = d3d12->getRenderTargetDescriptor();
    D3D12_CPU_DESCRIPTOR_HANDLE dsv = d3d12->getDepthStencilDescriptor();

    commandList->RSSetViewports(1, &viewport);
    commandList->RSSetScissorRects(1, &scissor);
    commandList->OMSetRenderTargets(1, &rtv, false, &dsv);
    commandList->ClearRenderTargetView(rtv, clearColor, 0, nullptr);
    commandList->ClearDepthStencilView(dsv, D3D12_CLEAR_FLAG_DEPTH | D3D12_CLEAR_FLAG_STENCIL, 1.0f, 0, 0, nullptr);

    commandList->SetGraphicsRootSignature(rootSignature.Get());
    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    commandList->IASetVertexBuffers(0, 1, &vertexBufferView);

    ID3D12DescriptorHeap* descriptorHeaps[] = { descriptors->getHeap(), samplers->getHeap() };
    commandList->SetDescriptorHeaps(2, descriptorHeaps);

    commandList->SetGraphicsRoot32BitConstants(0, sizeof(Matrix) / sizeof(UINT32), &mvp, 0);
    commandList->SetGraphicsRootDescriptorTable(1, textureDescriptor.getGPUHandle());
    commandList->SetGraphicsRootDescriptorTable(2, samplers->getGPUHandle(SamplerLibrary::Type(sampler)));

    commandList->DrawInstanced(6, 1, 0, 0);

    if (showGrid) dd::xzSquareGrid(-10.0f, 10.0f, 0.0f, 1.0f, dd::colors::LightGray);
    if (showAxis) dd::axisTriad(ddConvert(Matrix::Identity), 0.1f, 1.0f);

    debugDraw->record(commandList, width, height, view, proj);

    // Diagnostics panel.
    ImGui::SetNextWindowSize(ImVec2(380, 320), ImGuiCond_FirstUseEver);
    ImGui::Begin("Texture Viewer");
    ImGui::Text("FPS: %.1f", app->getFPS());
    ImGui::Text("Frame time: %.2f ms", float(app->getElapsedMilis()));

    const float fps = 1000.0f / std::max(1.0f, float(app->getElapsedMilis()));
    fpsHistory[fpsHistoryIndex % 128] = fps;
    fpsHistoryIndex++;
    ImGui::PlotLines("Framerate", fpsHistory, 128, fpsHistoryIndex % 128, nullptr, 0.0f, 200.0f, ImVec2(0, 80));

    ImGui::Text("CPU: %s (%u cores)", cpuName.c_str(), cpuCores);
    ImGui::Text("GPU: %s", app->getD3D12()->getGPUName().c_str());

    ImGui::Separator();
    ImGui::Checkbox("Show grid", &showGrid);
    ImGui::Checkbox("Show axis", &showAxis);
    ImGui::Combo("Sampler", &sampler, "Linear/Wrap\0Point/Wrap\0Linear/Clamp\0Point/Clamp", SamplerLibrary::COUNT);
    ImGui::End();

    ImGuiIO& io = ImGui::GetIO();
    camera->setEnable(!io.WantCaptureMouse);

    gui->record(commandList);

    barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        d3d12->getBackBuffer(),
        D3D12_RESOURCE_STATE_RENDER_TARGET,
        D3D12_RESOURCE_STATE_PRESENT);
    commandList->ResourceBarrier(1, &barrier);

    if (SUCCEEDED(commandList->Close()))
    {
        ID3D12CommandList* commandLists[] = { commandList };
        d3d12->getDrawCommandQueue()->ExecuteCommandLists(_countof(commandLists), commandLists);
    }
}

bool Scene::createRootSignature()
{
    CD3DX12_ROOT_SIGNATURE_DESC rootSignatureDesc;
    CD3DX12_ROOT_PARAMETER rootParameters[3] = {};
    CD3DX12_DESCRIPTOR_RANGE srvRange, sampRange;

    srvRange.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0);
    sampRange.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER, SamplerLibrary::COUNT, 0);

    rootParameters[0].InitAsConstants(sizeof(Matrix) / sizeof(UINT32), 0, 0, D3D12_SHADER_VISIBILITY_VERTEX);
    rootParameters[1].InitAsDescriptorTable(1, &srvRange, D3D12_SHADER_VISIBILITY_PIXEL);
    rootParameters[2].InitAsDescriptorTable(1, &sampRange, D3D12_SHADER_VISIBILITY_PIXEL);

    rootSignatureDesc.Init(3, rootParameters, 0, nullptr, D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT);

    ComPtr<ID3DBlob> rootSignatureBlob;
    if (FAILED(D3D12SerializeRootSignature(&rootSignatureDesc, D3D_ROOT_SIGNATURE_VERSION_1, &rootSignatureBlob, nullptr)))
        return false;

    return SUCCEEDED(app->getD3D12()->getDevice()->CreateRootSignature(
        0, rootSignatureBlob->GetBufferPointer(), rootSignatureBlob->GetBufferSize(), IID_PPV_ARGS(&rootSignature)));
}

bool Scene::createPSO()
{
    D3D12_INPUT_ELEMENT_DESC inputLayout[] =
    {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
    };

    auto dataVS = DX::ReadData(L"TexturedQuadVS.cso");
    auto dataPS = DX::ReadData(L"TexturedQuadPS.cso");

    D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc = {};
    psoDesc.InputLayout = { inputLayout, _countof(inputLayout) };
    psoDesc.pRootSignature = rootSignature.Get();
    psoDesc.VS = { dataVS.data(), dataVS.size() };
    psoDesc.PS = { dataPS.data(), dataPS.size() };
    psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    psoDesc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
    psoDesc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
    psoDesc.SampleDesc = { 1, 0 };
    psoDesc.SampleMask = 0xffffffff;
    psoDesc.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
    psoDesc.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
    psoDesc.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
    psoDesc.NumRenderTargets = 1;

    return SUCCEEDED(app->getD3D12()->getDevice()->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&pso)));
}
