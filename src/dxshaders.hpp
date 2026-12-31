#pragma once
#include "batches.hpp"
#include "finish_map.hpp"
#include <array>
#include <bit>

namespace tc::dx {
inline constexpr UINT finishMips=std::bit_width(UINT(FinishMap::size));

// Both input assemblers use command.hlsl. D3D11 splits positions and
// attributes into separate buffers, D3D12 also uses its mesh for DXR.
template<class Element,auto vertex,auto instance>
constexpr std::array<Element,8> modelLayout(bool split) {
    const UINT attributes=split?1u:0u,models=attributes+1;
    constexpr auto row=DXGI_FORMAT_R32G32B32A32_FLOAT;
    return {{
        {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,vertex,0},
        {"NORMAL",0,DXGI_FORMAT_R16G16B16A16_SNORM,attributes,split?0u:UINT(offsetof(Vertex,normal)),vertex,0},
        {"MODEL",0,row,models,0,instance,1},
        {"MODEL",1,row,models,16,instance,1},
        {"MODEL",2,row,models,32,instance,1},
        {"MODEL",3,row,models,48,instance,1},
        {"PROPERTIES",0,row,models,offsetof(ModelInstance,params),instance,1},
        {"COLOR",0,DXGI_FORMAT_R8G8B8A8_UNORM,attributes,split?8u:UINT(offsetof(Vertex,color)),vertex,0}
    }};
}

template<class Element,auto instance>
constexpr std::array<Element,6> particleLayout() {
    constexpr auto row=DXGI_FORMAT_R32G32B32A32_FLOAT;
    return {{
        {"ORIGIN",0,row,0,offsetof(Particle,start),instance,1},
        {"TIP",0,row,0,offsetof(Particle,end),instance,1},
        {"EXTRA",0,row,0,offsetof(Particle,extra),instance,1},
        {"COLOR",0,DXGI_FORMAT_R8G8B8A8_UNORM,0,offsetof(Particle,color),instance,1},
        {"LOOK",0,DXGI_FORMAT_R32G32_FLOAT,0,offsetof(Particle,gain),instance,1},
        {"SHAPE",0,DXGI_FORMAT_R32_UINT,0,offsetof(Particle,shape),instance,1}
    }};
}

#include "tc_shadowVS.inc"
#include "tc_sceneVS.inc"
#include "tc_scenePS.inc"
#include "tc_sceneLitePS.inc"
#include "tc_spriteVS.inc"
#include "tc_spritePS.inc"
#include "tc_spriteLitePS.inc"
#include "tc_hudVS.inc"
#include "tc_hudPS.inc"
#include "tc_postVS.inc"
#include "tc_ambientPS.inc"
#include "tc_bloomPS.inc"
#include "tc_finishPS.inc"
#include "tc_resamplePS.inc"
} // namespace tc::dx
