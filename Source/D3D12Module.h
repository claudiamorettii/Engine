#pragma once

#include "Module.h"

#include <string>

// D3D12Module owns the Direct3D 12 device and swap chain: device/adapter
// creation, back-buffer + depth-stencil render targets, frame synchronization,
// and window resizing.
class D3D12Module : public Module
{
public:
    D3D12Module(HWND hWnd);
    ~D3D12Module();

    bool init() override;
    bool cleanUp() override;

    void preRender() override;
    void postRender() override;

    void resize();
    void flush();

    HWND                        getHWnd()                    { return hWnd; }
    IDXGISwapChain4*            getSwapChain()               { return swapChain.Get(); }
    ID3D12Device5*              getDevice()                  { return device.Get(); }
    const std::string&          getGPUName() const           { return gpuName; }
    ID3D12GraphicsCommandList*  getCommandList()             { return commandList.Get(); }
    ID3D12CommandAllocator*     getCommandAllocator()        { return commandAllocators[currentBackBufferIdx].Get(); }
    ID3D12Resource*             getBackBuffer()              { return backBuffers[currentBackBufferIdx].Get(); }
    ID3D12CommandQueue*         getDrawCommandQueue()        { return drawCommandQueue.Get(); }

    unsigned                    getCurrentBackBufferIdx() const { return currentBackBufferIdx; }

    D3D12_CPU_DESCRIPTOR_HANDLE getRenderTargetDescriptor();
    D3D12_CPU_DESCRIPTOR_HANDLE getDepthStencilDescriptor();

    UINT                        signalDrawQueue();

    unsigned                    getCurrentFrame() const      { return frameIndex; }
    unsigned                    getLastCompletedFrame() const { return lastCompletedFrame; }

    unsigned                    getWindowWidth() const       { return windowWidth; }
    unsigned                    getWindowHeight() const      { return windowHeight; }

private:
    void     getWindowSize(unsigned& width, unsigned& height);
    void     enableDebugLayer();
    void     createFactory();
    void     createDevice();
    void     setupInfoQueue();
    void     createDrawCommandQueue();
    void     createSwapChain();
    void     createRenderTargets();
    void     createDepthStencil();
    void     createCommandAllocator();
    void     createDrawFence();

    HWND                           hWnd = NULL;
    ComPtr<IDXGIFactory6>          factory;
    ComPtr<IDXGIAdapter4>          adapter;
    ComPtr<ID3D12Device5>          device;
    std::string                    gpuName;

    ComPtr<IDXGISwapChain4>        swapChain;
    ComPtr<ID3D12DescriptorHeap>   rtDescriptorHeap;
    ComPtr<ID3D12Resource>         backBuffers[FRAMES_IN_FLIGHT];
    ComPtr<ID3D12DescriptorHeap>   dsDescriptorHeap;
    ComPtr<ID3D12Resource>         depthStencilBuffer;

    ComPtr<ID3D12CommandAllocator>      commandAllocators[FRAMES_IN_FLIGHT];
    ComPtr<ID3D12GraphicsCommandList4>  commandList;
    ComPtr<ID3D12CommandQueue>          drawCommandQueue;

    ComPtr<ID3D12Fence1>          drawFence;
    HANDLE                        drawEvent = NULL;
    unsigned                      drawFenceCounter = 0;
    unsigned                      drawFenceValues[FRAMES_IN_FLIGHT] = { 0, 0, 0 };
    unsigned                      frameValues[FRAMES_IN_FLIGHT] = { 0, 0, 0 };
    unsigned                      frameIndex = 0;
    unsigned                      lastCompletedFrame = 0;

    bool                          allowTearing = false;
    bool                          vsync = false;
    unsigned                      currentBackBufferIdx = 0;

    unsigned                      windowWidth = 0;
    unsigned                      windowHeight = 0;
};
