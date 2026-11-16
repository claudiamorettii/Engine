#include "globals.h"
#include "D3D12Module.h"


#include <d3d12.h>

bool D3D12Module::init()
{

    //debub Layer
    /*
#if defined(_DEBUG)
    ComPtr<ID3D12Debug> debugInterface;
    D3D12GetDebugInterface(IID_PPV_ARGS(&debugInterface));
    debugInterface->EnableDebugLayer();
#endif
*/

    /*
#if defined(_DEBUG)
    ComPtr<ID3D12Debug> debugInterface;
    if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debugInterface))))
    {debugInterface->EnableDebugLayer();}
#endif
    */


#if defined(_DEBUG)
    ComPtr<ID3D12Debug> debugInterface;
    HRESULT hrDebug = D3D12GetDebugInterface(IID_PPV_ARGS(&debugInterface));

    if (FAILED(hrDebug))
        return false;

    debugInterface->EnableDebugLayer();
#endif



    //device creation
#if defined(_DEBUG)
    CreateDXGIFactory2(DXGI_CREATE_FACTORY_DEBUG, IID_PPV_ARGS(&factory));
#else
    CreateDXGIFactory2(0, IID_PPV_ARGS(&factory));
#endif


    //ComPtr<IDXGIAdapter4> adapter;
    //ComPtr<ID3D12Device5> device;



    HRESULT hr = S_OK;
    factory->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&adapter));
    hr = D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&device));






    //info queque
#if defined(_DEBUG)
    ComPtr<ID3D12InfoQueue> infoQueue;
    device.As(&infoQueue);
    infoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_CORRUPTION, TRUE);
    infoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_ERROR, TRUE);
    infoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_WARNING, TRUE);
#endif


    // Command Queue
    D3D12_COMMAND_QUEUE_DESC queueDesc = {};
    queueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    queueDesc.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;
    device->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&commandQueue));

    // Command Allocator
    device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,
        IID_PPV_ARGS(&commandAllocator));

    // Command List
    device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT,
        commandAllocator.Get(), nullptr,
        IID_PPV_ARGS(&commandList));
    commandList->Close();


    if (hWnd == nullptr) return false;   // without windows

    RECT rc;
    GetClientRect(hWnd, &rc);
    UINT width = rc.right - rc.left;
    UINT height = rc.bottom - rc.top;

    //swap chain
    DXGI_SWAP_CHAIN_DESC1 scDesc = {};
    scDesc.Width = width;
    scDesc.Height = height;
    scDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    scDesc.SampleDesc = { 1, 0 };
    scDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scDesc.BufferCount = FrameCount;
    scDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    scDesc.Scaling = DXGI_SCALING_STRETCH;
    scDesc.AlphaMode = DXGI_ALPHA_MODE_UNSPECIFIED;

    ComPtr<IDXGISwapChain1> tempSwapChain;
    hr = factory->CreateSwapChainForHwnd(
        commandQueue.Get(), hWnd, &scDesc, nullptr, nullptr, &tempSwapChain);
    if (FAILED(hr)) return false;

    //covert to swap chain
    tempSwapChain.As(&swapChain);

    //get current frame index
    frameIndex = swapChain->GetCurrentBackBufferIndex();

    return true;
}




