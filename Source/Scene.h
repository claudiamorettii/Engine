#pragma once

#include "Module.h"
#include "DebugDrawPass.h"
#include "ImGuiPass.h"
#include "SamplerLibrary.h"
#include "DescriptorTable.h"

#include <string>

// Scene hosts the active demo. In the finished engine this is the texture
// viewer: a textured quad with camera controls, sampler selection, debug
// grid/axis, and a live diagnostics panel.
class Scene : public Module
{
public:
    bool init() override;
    bool cleanUp() override;
    void render() override;

private:
    bool createRootSignature();
    bool createPSO();

    ComPtr<ID3D12Resource>          texture;
    DescriptorTable                 textureDescriptor;
    ComPtr<ID3D12Resource>          vertexBuffer;
    D3D12_VERTEX_BUFFER_VIEW        vertexBufferView;
    ComPtr<ID3D12RootSignature>     rootSignature;
    ComPtr<ID3D12PipelineState>     pso;
    std::unique_ptr<DebugDrawPass>  debugDraw;
    std::unique_ptr<ImGuiPass>      gui;
    bool                            showAxis = true;
    bool                            showGrid = true;
    int                             sampler = int(SamplerLibrary::LINEAR_WRAP);

    float       fpsHistory[128] = {};
    int         fpsHistoryIndex = 0;
    std::string cpuName;
    unsigned    cpuCores = 0;
};
