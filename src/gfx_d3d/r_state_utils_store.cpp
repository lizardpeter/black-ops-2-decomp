// gfx_d3d/r_state_utils.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_state_utils.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 140764AC0  gfx_d3d/r_state_utils.cpp:259 (CoDMPServer_PC 00A8BDF0)
// Original Store MP 140764AC0, ZM 140762600, SP 14060A820.
void R_InitCmdBufState(GfxCmdBufState *state,const GfxBackEndData *backEndData) {
    ID3D11DeviceContext *dev=state->prim.device;
    // The original clears everything but prim.device (kept) and the pointers it sets below (prim.constants[2..3],
    // vertexConstState, pixelConstState, depthRange*): the memsets follow its ranges.
    memset(state,0,offsetof(GfxCmdBufState,prim));
    memset(&state->prim.indexBuffer,0,offsetof(GfxCmdBufPrimState,constants[2])-offsetof(GfxCmdBufPrimState,indexBuffer));
    memset(&state->prim.constantsDirty,0,offsetof(GfxCmdBufState,depthRangeType)-offsetof(GfxCmdBufState,prim.constantsDirty));
    memset(state->vertexConstBuffer,0,sizeof(state->vertexConstBuffer));
    memset(state->pixelConstBuffer,0,sizeof(state->pixelConstBuffer));
    memset(state->alphaRef,0,offsetof(GfxCmdBufState,renderTargetId)-offsetof(GfxCmdBufState,alphaRef));
    memset(&state->stateOverride,0,0xb);  // 11 bytes from stateOverride, as the original (backEndData is set below)
    state->padTail=0;
    state->prim.device=dev;
    state->vertexConstState[0]=reinterpret_cast<unsigned long long *>(state->vertexConstBuffer);
    state->pixelConstState[0]=reinterpret_cast<unsigned long long *>(state->pixelConstBuffer);
    state->prim.constants[0]=state->prim.constantsBuffer;
    state->vertexConstState[1]=reinterpret_cast<unsigned long long *>(state->vertexConstBuffer+0x1320);
    state->pixelConstState[1]=reinterpret_cast<unsigned long long *>(state->pixelConstBuffer+0x1320);
    state->prim.constants[1]=state->prim.constantsBuffer+0x990;
    state->vertexConstState[2]=reinterpret_cast<unsigned long long *>(state->vertexConstBuffer+0x1b40);
    state->pixelConstState[2]=reinterpret_cast<unsigned long long *>(state->pixelConstBuffer+0x1b40);
    state->prim.constants[2]=state->prim.constantsBuffer+0xda0;
    state->vertexConstState[3]=reinterpret_cast<unsigned long long *>(state->vertexConstBuffer+0x1f40);
    state->pixelConstState[3]=reinterpret_cast<unsigned long long *>(state->pixelConstBuffer+0x1f40);
    state->prim.constants[3]=state->prim.constantsBuffer+0xfa0;
    state->backEndData=backEndData;
    state->depthRangeType=GFX_DEPTH_RANGE_FULL;
    state->depthRangeNear=1.0f;
    state->depthRangeFar=0.0f;
    state->renderTargetId=0;
    const D3D11_RECT scissor={0,0,8192,8192};
    // RSSetScissorRects (slot 45), OMSetBlendState (slot 35), OMSetDepthStencilState (slot 36), RSSetState (slot 43)
    T6_COM_CALL(dev,45,void(WINAPI *)(ID3D11DeviceContext *,unsigned,const D3D11_RECT *),1u,&scissor);
    T6_COM_CALL(dev,35,void(WINAPI *)(ID3D11DeviceContext *,ID3D11BlendState *,const float *,unsigned),nullptr,nullptr,0xffffffffu);
    T6_COM_CALL(dev,36,void(WINAPI *)(ID3D11DeviceContext *,ID3D11DepthStencilState *,unsigned),nullptr,0u);
    T6_COM_CALL(dev,43,void(WINAPI *)(ID3D11DeviceContext *,ID3D11RasterizerState *),nullptr);
    for(unsigned i=0;i<16;++i) {
        R_HW_ForceSamplerState(state->prim.device,i,1u);
        state->refSamplerState[i]=1;
        state->samplerState[i]=1u;
    }
    state->prim.vertexDecl=reinterpret_cast<ID3D11InputLayout *>(0xffffffffull);
    state->pixelShader=reinterpret_cast<const MaterialPixelShader *>(0xffffffffull);
    state->stateOverride=0;
}

// 140717650  gfx_d3d/r_state_utils.cpp:382 (CoDMPServer_PC 00A8BFD0)
// Original Store MP 140717650, ZM 140715200, SP 1405BE240.
void R_ShutdownCmdBufState(GfxCmdBufState *state) {
    if(state->prim.indexBuffer!=nullptr) {  // R_ChangeIndices(&state->prim, nullptr): IASetIndexBuffer (slot 19)
        state->prim.indexBuffer=nullptr;
        T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),nullptr,DXGI_FORMAT_R16_UINT,0);
    }
    R_ClearAllStreamSources(&state->prim);
    for(unsigned i=0;i<store_shaderImageSlotCount;++i) {  // R_DisableSampler: PSSetShaderResources (slot 8)
        void *nullView=nullptr;
        state->samplerTexture[i]=nullptr;
        T6_COM_CALL(state->prim.device,8,void(WINAPI *)(ID3D11DeviceContext *,unsigned,unsigned,void *const *),i,1,&nullView);
    }
    memset(state->prim.constants[3]+0xb0,0,8);
    state->prim.constantsDirty[3]=true;
}
#endif
