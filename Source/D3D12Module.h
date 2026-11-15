#pragma once

#include "Globals.h"
#include "module.h"

#include <windows.h>
#include <wrl.h>
#include <d3d12.h>
#include "dxgi1_6.h"

class D3D12Module :	public Module
{
public:

    bool init() override;
    D3D12Module(HWND hWnd) : hWnd(hWnd) {};

private:

    static const UINT FrameCount = 2;

    ComPtr<IDXGIFactory6> factory;
    ComPtr<IDXGIAdapter4> adapter;
    ComPtr<ID3D12Device5> device;

    ComPtr<ID3D12CommandQueue> commandQueue;
    ComPtr<ID3D12CommandAllocator> commandAllocator;
    ComPtr<ID3D12GraphicsCommandList> commandList;

    ComPtr<IDXGISwapChain4> swapChain;
    UINT frameIndex = 0;

    HWND hWnd = nullptr;

};
