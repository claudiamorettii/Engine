#include "Globals.h"
#include "GpuResources.h"

#include "Application.h"
#include "D3D12Module.h"

#include "DirectXTex.h"

#include <vector>

bool GpuResources::init()
{
    ID3D12Device4* device = app->getD3D12()->getDevice();

    device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&commandAllocator));
    device->CreateCommandList1(0, D3D12_COMMAND_LIST_TYPE_DIRECT, D3D12_COMMAND_LIST_FLAG_NONE, IID_PPV_ARGS(&commandList));
    commandList->Reset(commandAllocator.Get(), nullptr);

    return true;
}

ComPtr<ID3D12Resource> GpuResources::createUploadBuffer(size_t size, const char* name)
{
    ID3D12Device2* device = app->getD3D12()->getDevice();

    ComPtr<ID3D12Resource> buffer;

    CD3DX12_HEAP_PROPERTIES heapProps = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_UPLOAD);
    CD3DX12_RESOURCE_DESC desc = CD3DX12_RESOURCE_DESC::Buffer(size);
    device->CreateCommittedResource(&heapProps, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&buffer));

    if (name)
    {
        buffer->SetName(std::wstring(name, name + strlen(name)).c_str());
    }

    return buffer;
}

ComPtr<ID3D12Resource> GpuResources::createDefaultBuffer(size_t size, D3D12_RESOURCE_FLAGS flags, const char* name)
{
    ID3D12Device2* device = app->getD3D12()->getDevice();

    ComPtr<ID3D12Resource> buffer;

    CD3DX12_HEAP_PROPERTIES heapProps = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_DEFAULT);
    CD3DX12_RESOURCE_DESC desc = CD3DX12_RESOURCE_DESC::Buffer(size, flags);
    device->CreateCommittedResource(&heapProps, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COMMON, nullptr, IID_PPV_ARGS(&buffer));

    if (name)
    {
        buffer->SetName(std::wstring(name, name + strlen(name)).c_str());
    }

    return buffer;
}

ComPtr<ID3D12Resource> GpuResources::createDefaultBuffer(const void* data, size_t size, const char* name)
{
    ComPtr<ID3D12Resource> buffer = createDefaultBuffer(size, D3D12_RESOURCE_FLAG_NONE, name);
    ComPtr<ID3D12Resource> upload = createUploadBuffer(size, nullptr);

    BYTE* pData = nullptr;
    CD3DX12_RANGE readRange(0, 0);
    upload->Map(0, &readRange, reinterpret_cast<void**>(&pData));
    memcpy(pData, data, size);
    upload->Unmap(0, nullptr);

    commandList->CopyBufferRegion(buffer.Get(), 0, upload.Get(), 0, size);
    commandList->Close();

    ID3D12CommandList* commandLists[] = { commandList.Get() };
    app->getD3D12()->getDrawCommandQueue()->ExecuteCommandLists(_countof(commandLists), commandLists);

    app->getD3D12()->flush();

    commandAllocator->Reset();
    commandList->Reset(commandAllocator.Get(), nullptr);

    return buffer;
}

ComPtr<ID3D12Resource> GpuResources::createTextureFromFile(const std::filesystem::path& path)
{
    // Resolve relative paths against the executable's directory when the file
    // isn't in the current working directory (e.g. launched from the IDE), so
    // assets load regardless of where the app is started from.
    std::filesystem::path resolved = path;
    if (!std::filesystem::exists(resolved))
    {
        wchar_t moduleName[MAX_PATH] = {};
        if (GetModuleFileNameW(nullptr, moduleName, MAX_PATH))
        {
            std::filesystem::path candidate = std::filesystem::path(moduleName).parent_path() / path;
            if (std::filesystem::exists(candidate))
                resolved = candidate;
        }
    }

    ScratchImage image;
    LoadFromDDSFile(resolved.c_str(), DDS_FLAGS_NONE, nullptr, image);

    // Generate mipmaps when the source image does not provide them, so mipmap
    // filtering works when a linear sampler is selected.
    if (image.GetMetadata().mipLevels <= 1)
    {
        ScratchImage mipChain;
        if (SUCCEEDED(GenerateMipMaps(image.GetImages()[0], TEX_FILTER_DEFAULT, 0, mipChain)))
            image = std::move(mipChain);
    }

    return createTextureFromImage(image, path.string().c_str());
}

ComPtr<ID3D12Resource> GpuResources::createTextureFromImage(const ScratchImage& image, const char* name)
{
    ID3D12Device2* device = app->getD3D12()->getDevice();

    ComPtr<ID3D12Resource> texture;
    const TexMetadata& metaData = image.GetMetadata();

    ID3D12Resource* texturePtr = nullptr;
    CreateTexture(device, metaData, &texturePtr);
    texture = texturePtr;
    texturePtr->Release();

    ComPtr<ID3D12Resource> upload = createUploadBuffer(GetRequiredIntermediateSize(texture.Get(), 0, UINT(image.GetImageCount())));

    std::vector<D3D12_SUBRESOURCE_DATA> subData;
    subData.reserve(image.GetImageCount());
    PrepareUpload(device, image.GetImages(), image.GetImageCount(), metaData, subData);
    UpdateSubresources(commandList.Get(), texture.Get(), upload.Get(), 0, 0, UINT(image.GetImageCount()), subData.data());

    CD3DX12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(texture.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    commandList->ResourceBarrier(1, &barrier);
    commandList->Close();

    ID3D12CommandList* commandLists[] = { commandList.Get() };
    app->getD3D12()->getDrawCommandQueue()->ExecuteCommandLists(_countof(commandLists), commandLists);

    app->getD3D12()->flush();

    commandAllocator->Reset();
    commandList->Reset(commandAllocator.Get(), nullptr);

    texture->SetName(std::wstring(name, name + strlen(name)).c_str());
    return texture;
}
