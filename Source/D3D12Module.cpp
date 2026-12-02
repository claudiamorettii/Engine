#include "Globals.h"
#include "D3D12Module.h"

#include "d3dx12.h"

D3D12Module::D3D12Module(HWND wnd) : hWnd(wnd)
{
}

D3D12Module::~D3D12Module()
{
    flush();
}

bool D3D12Module::init()
{
#if defined(_DEBUG)
    PIXLoadLatestWinPixGpuCapturerLibrary();
    enableDebugLayer();
#endif

    getWindowSize(windowWidth, windowHeight);

    createFactory();
    createDevice();

#if defined(_DEBUG)
    setupInfoQueue();
#endif
    createDrawCommandQueue();

    createSwapChain();
    createRenderTargets();
    createDepthStencil();
    createCommandAllocator();
    createDrawFence();

    currentBackBufferIdx = swapChain->GetCurrentBackBufferIndex();

    return true;
}

bool D3D12Module::cleanUp()
{
    if (drawEvent) CloseHandle(drawEvent);
    drawEvent = NULL;

    return true;
}

void D3D12Module::preRender()
{
    currentBackBufferIdx = swapChain->GetCurrentBackBufferIndex();
    if (drawFenceValues[currentBackBufferIdx] != 0)
    {
        drawFence->SetEventOnCompletion(drawFenceValues[currentBackBufferIdx], drawEvent);
        WaitForSingleObject(drawEvent, INFINITE);

        lastCompletedFrame = std::max(frameValues[currentBackBufferIdx], lastCompletedFrame);
    }

    frameIndex++;
    frameValues[currentBackBufferIdx] = frameIndex;

    commandAllocators[currentBackBufferIdx]->Reset();
}

void D3D12Module::postRender()
{
    UINT syncInterval = vsync ? 1 : 0;
    UINT presentFlags = (!vsync && allowTearing) ? DXGI_PRESENT_ALLOW_TEARING : 0;

    swapChain->Present(syncInterval, presentFlags);

    signalDrawQueue();
}

UINT D3D12Module::signalDrawQueue()
{
    drawFenceValues[currentBackBufferIdx] = ++drawFenceCounter;
    drawCommandQueue->Signal(drawFence.Get(), drawFenceValues[currentBackBufferIdx]);

    return drawFenceCounter;
}

void D3D12Module::resize()
{
    unsigned width, height;
    getWindowSize(width, height);

    if (width != windowWidth || height != windowHeight)
    {
        windowWidth = width;
        windowHeight = height;

        flush();

        for (unsigned i = 0; i < FRAMES_IN_FLIGHT; ++i)
        {
            backBuffers[i].Reset();
            drawFenceValues[i] = 0;
        }

        DXGI_SWAP_CHAIN_DESC swapChainDesc = {};
        swapChain->GetDesc(&swapChainDesc);
        swapChain->ResizeBuffers(FRAMES_IN_FLIGHT, windowWidth, windowHeight, swapChainDesc.BufferDesc.Format, swapChainDesc.Flags);

        if (windowWidth > 0 && windowHeight > 0)
        {
            createRenderTargets();
            createDepthStencil();
        }
    }
}

void D3D12Module::flush()
{
    drawCommandQueue->Signal(drawFence.Get(), ++drawFenceCounter);

    drawFence->SetEventOnCompletion(drawFenceCounter, drawEvent);
    WaitForSingleObject(drawEvent, INFINITE);
}

void D3D12Module::enableDebugLayer()
{
    ComPtr<ID3D12Debug> debugInterface;

    D3D12GetDebugInterface(IID_PPV_ARGS(&debugInterface));

    debugInterface->EnableDebugLayer();
}

void D3D12Module::createFactory()
{
    UINT createFactoryFlags = 0;
#if defined(_DEBUG)
    createFactoryFlags = DXGI_CREATE_FACTORY_DEBUG;
#endif

    CreateDXGIFactory2(createFactoryFlags, IID_PPV_ARGS(&factory));
}

void D3D12Module::createDevice()
{
    factory->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&adapter));

    DXGI_ADAPTER_DESC adapterDesc = {};
    if (SUCCEEDED(adapter->GetDesc(&adapterDesc)))
    {
        char buffer[128] = {};
        WideCharToMultiByte(CP_UTF8, 0, adapterDesc.Description, -1, buffer, sizeof(buffer), nullptr, nullptr);
        gpuName = buffer;
    }

    D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&device));

    // Check for tearing to disable V-Sync when the monitor supports it.
    BOOL tearing = FALSE;
    factory->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &tearing, sizeof(tearing));
    allowTearing = tearing == TRUE;
}

void D3D12Module::setupInfoQueue()
{
    ComPtr<ID3D12InfoQueue> pInfoQueue;
    device.As(&pInfoQueue);

    // Break only on corruption/errors. Warnings are logged but must not
    // terminate the app (the debug layer emits benign warnings such as
    // CLEARRENDERTARGETVIEW_MISMATCHINGCLEARVALUE on every frame).
    pInfoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_CORRUPTION, TRUE);
    pInfoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_ERROR, TRUE);
}

void D3D12Module::createDrawCommandQueue()
{
    D3D12_COMMAND_QUEUE_DESC desc = {};
    desc.Type     = D3D12_COMMAND_LIST_TYPE_DIRECT;
    desc.Priority = D3D12_COMMAND_QUEUE_PRIORITY_NORMAL;
    desc.Flags    = D3D12_COMMAND_QUEUE_FLAG_NONE;
    desc.NodeMask = 0;

    device->CreateCommandQueue(&desc, IID_PPV_ARGS(&drawCommandQueue));
}

void D3D12Module::createSwapChain()
{
    DXGI_SWAP_CHAIN_DESC1 swapChainDesc = {};
    swapChainDesc.Width = windowWidth;
    swapChainDesc.Height = windowHeight;
    swapChainDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    swapChainDesc.Stereo = FALSE;
    swapChainDesc.SampleDesc = { 1, 0 };
    swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    swapChainDesc.BufferCount = FRAMES_IN_FLIGHT;
    swapChainDesc.Scaling = DXGI_SCALING_STRETCH;
    swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    swapChainDesc.AlphaMode = DXGI_ALPHA_MODE_UNSPECIFIED;
    swapChainDesc.Flags = allowTearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0;

    ComPtr<IDXGISwapChain1> swapChain1;
    factory->CreateSwapChainForHwnd(drawCommandQueue.Get(), hWnd, &swapChainDesc, nullptr, nullptr, &swapChain1);
    swapChain1.As(&swapChain);

    // Disable the Alt+Enter fullscreen toggle feature.
    factory->MakeWindowAssociation(hWnd, DXGI_MWA_NO_ALT_ENTER);
}

void D3D12Module::createDepthStencil()
{
    D3D12_CLEAR_VALUE clearValue = {};
    clearValue.Format = DXGI_FORMAT_D32_FLOAT;
    clearValue.DepthStencil.Depth = 1.0f;
    clearValue.DepthStencil.Stencil = 0;
    CD3DX12_HEAP_PROPERTIES heapProps = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_DEFAULT);
    CD3DX12_RESOURCE_DESC desc = CD3DX12_RESOURCE_DESC::Tex2D(DXGI_FORMAT_D32_FLOAT, windowWidth, windowHeight, 1, 0, 1, 0, D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL | D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE);

    device->CreateCommittedResource(&heapProps, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_DEPTH_WRITE, &clearValue, IID_PPV_ARGS(&depthStencilBuffer));
    depthStencilBuffer->SetName(L"Depth/Stencil Texture");

    D3D12_DESCRIPTOR_HEAP_DESC dsvHeapDesc = {};
    dsvHeapDesc.NumDescriptors = 1;
    dsvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
    dsvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    device->CreateDescriptorHeap(&dsvHeapDesc, IID_PPV_ARGS(&dsDescriptorHeap));
    dsDescriptorHeap->SetName(L"Depth/Stencil Resource Heap");

    device->CreateDepthStencilView(depthStencilBuffer.Get(), nullptr, dsDescriptorHeap->GetCPUDescriptorHandleForHeapStart());
}

void D3D12Module::createRenderTargets()
{
    D3D12_DESCRIPTOR_HEAP_DESC desc = {};
    desc.NumDescriptors = FRAMES_IN_FLIGHT;
    desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;

    device->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&rtDescriptorHeap));

    UINT rtvDescriptorSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle(rtDescriptorHeap->GetCPUDescriptorHandleForHeapStart());

    for (int i = 0; i < FRAMES_IN_FLIGHT; ++i)
    {
        swapChain->GetBuffer(i, IID_PPV_ARGS(&backBuffers[i]));
        backBuffers[i]->SetName(L"BackBuffer");
        device->CreateRenderTargetView(backBuffers[i].Get(), nullptr, rtvHandle);
        rtvHandle.ptr += rtvDescriptorSize;
    }
}

void D3D12Module::createCommandAllocator()
{
    for (unsigned i = 0; i < FRAMES_IN_FLIGHT; ++i)
    {
        device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&commandAllocators[i]));
    }

    device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, commandAllocators[0].Get(), nullptr, IID_PPV_ARGS(&commandList));
    commandList->Close();
}

void D3D12Module::createDrawFence()
{
    device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&drawFence));
    drawEvent = CreateEvent(NULL, FALSE, FALSE, NULL);
}

void D3D12Module::getWindowSize(unsigned& width, unsigned& height)
{
    RECT clientRect = {};
    GetClientRect(hWnd, &clientRect);

    width  = unsigned(clientRect.right - clientRect.left);
    height = unsigned(clientRect.bottom - clientRect.top);
}

D3D12_CPU_DESCRIPTOR_HANDLE D3D12Module::getRenderTargetDescriptor()
{
    return CD3DX12_CPU_DESCRIPTOR_HANDLE(rtDescriptorHeap->GetCPUDescriptorHandleForHeapStart(), currentBackBufferIdx, device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV));
}

D3D12_CPU_DESCRIPTOR_HANDLE D3D12Module::getDepthStencilDescriptor()
{
    return dsDescriptorHeap->GetCPUDescriptorHandleForHeapStart();
}
