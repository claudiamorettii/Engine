#include "Globals.h"
#include "DescriptorCache.h"

#include "Application.h"
#include "D3D12Module.h"

DescriptorCache::DescriptorCache()
{
}

DescriptorCache::~DescriptorCache()
{
    handles.forceCollectGarbage();

    _ASSERTE(handles.getFreeCount() == handles.getSize());
}

bool DescriptorCache::init()
{
    ID3D12Device2* device = app->getD3D12()->getDevice();

    D3D12_DESCRIPTOR_HEAP_DESC heapDesc = {};
    heapDesc.NumDescriptors = NUM_DESCRIPTORS * DESCRIPTORS_PER_TABLE;
    heapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;

    device->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&heap));

    heap->SetName(L"Descriptor Cache Heap");

    descriptorSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

    gpuStart = heap->GetGPUDescriptorHandleForHeapStart();
    cpuStart = heap->GetCPUDescriptorHandleForHeapStart();

    return true;
}

void DescriptorCache::preRender()
{
    collectGarbage();
}

DescriptorTable DescriptorCache::allocTable()
{
    UINT handle = alloc();

    _ASSERTE(handles.validHandle(handle));

    return DescriptorTable(handle, &refCounts[indexFromHandle(handle)]);
}

void DescriptorCache::deferRelease(UINT handle)
{
    if (handle)
    {
        handles.deferRelease(handle, app->getD3D12()->getCurrentFrame());
    }
}

void DescriptorCache::collectGarbage()
{
    handles.collectGarbage(app->getD3D12()->getLastCompletedFrame());
}
