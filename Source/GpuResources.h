#pragma once

#include "Module.h"

#include <filesystem>

namespace DirectX { class ScratchImage; }

// GpuResources creates GPU buffers and textures. It owns a temporary upload
// command list used to copy host data into default (device-local) resources.
class GpuResources : public Module
{
public:
    bool init() override;

    ComPtr<ID3D12Resource> createDefaultBuffer(const void* data, size_t size, const char* name = nullptr);
    ComPtr<ID3D12Resource> createTextureFromFile(const std::filesystem::path& path);

private:
    ComPtr<ID3D12Resource> createUploadBuffer(size_t size, const char* name = nullptr);
    ComPtr<ID3D12Resource> createDefaultBuffer(size_t size, D3D12_RESOURCE_FLAGS flags, const char* name = nullptr);
    ComPtr<ID3D12Resource> createTextureFromImage(const DirectX::ScratchImage& image, const char* name);

    ComPtr<ID3D12CommandAllocator>      commandAllocator;
    ComPtr<ID3D12GraphicsCommandList>   commandList;
};
