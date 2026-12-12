// enhanced/gfx_vk/r_draw_staticmodel.cpp: gfx_d3d/r_draw_staticmodel.cpp's static models for the Vulkan renderer: the
// faithful functions (src/gfx_d3d/r_draw_staticmodel_store.cpp) with each Direct3D call, and each of r_store_local.h's
// helpers that makes one, the renderer's of the same name (enhanced/include/enhanced/gfx_vk/engine_objects.h), its
// arguments unchanged.
#define T6_SOURCE "gfx_d3d/r_draw_staticmodel.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "gfx_d3d/r_store_local.h"
#define T6_GFX_ENGINE_HELPERS
#include "enhanced/gfx_vk/engine_objects.h"

// 140775820  gfx_d3d/r_draw_staticmodel.cpp:592 (CoDMPServer_PC 00AA4070)
// Vulkan.
// Original Store MP 140775820, ZM 140773360, SP 140616F80.
void R_DrawStaticModelLitNoPrepass(StoreStaticModelDrawSurf *drawStream,const StoreCmdBufContext *context)
{
    GfxCmdBufState *state=context->state;
    const StoreXSurface *xsurf=drawStream->xsurf;
    GfxDrawPrimArgs args{xsurf->vertexCount,xsurf->triCount,0};
    ID3D11DeviceContext *device=state->prim.device;
    if(state->prim.indexBuffer!=xsurf->ib){
        state->prim.indexBuffer=xsurf->ib;
        Vk_IASetIndexBuffer(device,
                    xsurf->ib,0x39u,0u);
    }
    const unsigned int useProbe=drawStream->customSamplerFlags&1u;
    const GfxTexture *probeTextures=g_worldDraw->reflectionProbeTextures;
    float ref[3]={0.0f,0.0f,0.0f};
    if(drawStream->cullDist!=0.0f){
        ref[0]=drawStream->lightingOrigin[0];
        ref[1]=drawStream->lightingOrigin[1];
        ref[2]=drawStream->lightingOrigin[2];
    }
    const GfxStaticModelDrawInst *insts=store_world->dpvs.smodelDrawInsts;
    for(unsigned i=0;i<drawStream->instCount;++i){
        const GfxStaticModelDrawInst &inst=insts[drawStream->instIndices[i]];
        if(useProbe!=0){
            const unsigned int probeIdx=inst.reflectionProbeIndex;
            const GfxTexture *probeTex=&probeTextures[probeIdx];
            if(drawStream->reflectionProbeTexture!=probeTex){
                drawStream->reflectionProbeTexture=probeTex;
                Vk_PSSetShaderResources(device,
                            15u,1u,probeTex);
                const GfxReflectionProbe &probe=g_worldDraw->reflectionProbes[probeIdx];
                memcpy(state->prim.constants[3]+0x80,&probe.lightingSH,0x30);
                state->prim.constantsDirty[3]=true;
            }
        }
        float sh[4][4];
        R_SetStaticModelLightingConsts(inst.lightingHandle,inst.visibility,&inst.lightingSH,sh[0],sh[1],sh[2],sh[3]);
        float (*dst)[4]=reinterpret_cast<float (*)[4]>(state->prim.constants[3]);
        memcpy(dst[4],sh,0x40);
        const float s=inst.scale;
        dst[0][0]=inst.axis[0][0]*s; dst[0][1]=inst.axis[1][0]*s; dst[0][2]=inst.axis[2][0]*s; dst[0][3]=inst.origin[0]-ref[0];
        dst[1][0]=inst.axis[0][1]*s; dst[1][1]=inst.axis[1][1]*s; dst[1][2]=inst.axis[2][1]*s; dst[1][3]=inst.origin[1]-ref[1];
        dst[2][0]=inst.axis[0][2]*s; dst[2][1]=inst.axis[1][2]*s; dst[2][2]=inst.axis[2][2]*s; dst[2][3]=inst.origin[2]-ref[2];
        dst[3][0]=0.0f; dst[3][1]=0.0f; dst[3][2]=0.0f; dst[3][3]=1.0f;
        state->prim.constantsDirty[3]=true;
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
}

// 140775B20  gfx_d3d/r_draw_staticmodel.cpp:846 (CoDMPServer_PC 00AA43E0)
// Vulkan.
// Original Store MP 140775B20, ZM 140773660, SP 140617280.
void R_DrawStaticModelLitLightmapVCNoPrepass(StoreStaticModelDrawSurf *drawStream,const StoreCmdBufContext *context)
{
    GfxCmdBufState *state=context->state;
    const StoreXSurface *xsurf=drawStream->xsurf;
    GfxDrawPrimArgs args{xsurf->vertexCount,xsurf->triCount,0};
    ID3D11DeviceContext *device=state->prim.device;
    if(state->prim.indexBuffer!=xsurf->ib){
        state->prim.indexBuffer=xsurf->ib;
        Vk_IASetIndexBuffer(device,
                    xsurf->ib,0x39u,0u);
    }
    const unsigned int useProbe=drawStream->customSamplerFlags&1u;
    const GfxTexture *probeTextures=g_worldDraw->reflectionProbeTextures;
    float ref[3]={0.0f,0.0f,0.0f};
    if(drawStream->cullDist!=0.0f){
        ref[0]=drawStream->lightingOrigin[0];
        ref[1]=drawStream->lightingOrigin[1];
        ref[2]=drawStream->lightingOrigin[2];
    }
    const GfxStaticModelDrawInst *insts=store_world->dpvs.smodelDrawInsts;
    const unsigned char *lodData=context->source->input.data->lodData[drawStream->viewInfoIndex];
    for(unsigned i=0;i<drawStream->instCount;++i){
        const unsigned short smodelIdx=drawStream->instIndices[i];
        const GfxStaticModelDrawInst &inst=insts[smodelIdx];
        const unsigned char lod=lodData[smodelIdx];
        if(useProbe!=0){
            const unsigned int probeIdx=inst.reflectionProbeIndex;
            const GfxTexture *probeTex=&probeTextures[probeIdx];
            if(drawStream->reflectionProbeTexture!=probeTex){
                drawStream->reflectionProbeTexture=probeTex;
                Vk_PSSetShaderResources(device,
                            15u,1u,probeTex);
                const GfxReflectionProbe &probe=g_worldDraw->reflectionProbes[probeIdx];
                memcpy(state->prim.constants[3]+0x80,&probe.lightingSH,0x30);
                state->prim.constantsDirty[3]=true;
            }
        }
        const unsigned int stride2=4u;
        const unsigned int offset2=static_cast<unsigned int>(drawStream->xsurf->baseVertIndex)<<2;
        ID3D11Buffer * const *vb2=&inst.lmapVertexInfo[lod].lmapVertexColorsVB;
        Vk_IASetVertexBuffers(device,
                    2u,1u,vb2,&stride2,&offset2);
        float sh[4][4];
        R_SetStaticModelLightingConsts(inst.lightingHandle,inst.visibility,&inst.lightingSH,sh[0],sh[1],sh[2],sh[3]);
        float (*dst)[4]=reinterpret_cast<float (*)[4]>(state->prim.constants[3]);
        memcpy(dst[4],sh,0x40);
        const float s=inst.scale;
        dst[0][0]=inst.axis[0][0]*s; dst[0][1]=inst.axis[1][0]*s; dst[0][2]=inst.axis[2][0]*s; dst[0][3]=inst.origin[0]-ref[0];
        dst[1][0]=inst.axis[0][1]*s; dst[1][1]=inst.axis[1][1]*s; dst[1][2]=inst.axis[2][1]*s; dst[1][3]=inst.origin[1]-ref[1];
        dst[2][0]=inst.axis[0][2]*s; dst[2][1]=inst.axis[1][2]*s; dst[2][2]=inst.axis[2][2]*s; dst[2][3]=inst.origin[2]-ref[2];
        dst[3][0]=0.0f; dst[3][1]=0.0f; dst[3][2]=0.0f; dst[3][3]=1.0f;
        state->prim.constantsDirty[3]=true;
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
    state->prim.streams.strides[2]=0;
    state->prim.streams.vbs[2]=nullptr;
    state->prim.streams.offsets[2]=0;
    Vk_IASetVertexBuffers(device,
                2u,1u,&state->prim.streams.vbs[2],&state->prim.streams.strides[2],&state->prim.streams.offsets[2]);
}

// 1407756A0  gfx_d3d/r_draw_staticmodel.cpp:1317 (CoDMPServer_PC 00AA52C0)
// Vulkan.
// Original Store MP 1407756A0, ZM 1407731E0, SP 140616E00.
void R_DrawStaticModelSurf(const StoreStaticModelDrawSurf *drawSurf,const StoreCmdBufContext *context) {
    GfxCmdBufState *state=context->state;
    const StoreXSurface *xsurf=drawSurf->xsurf;
    GfxDrawPrimArgs args{xsurf->vertexCount,xsurf->triCount,0};
    if(state->prim.indexBuffer!=xsurf->ib) {  // IASetIndexBuffer (slot 19)
        state->prim.indexBuffer=xsurf->ib;
        Vk_IASetIndexBuffer(state->prim.device,
                    xsurf->ib,0x39u,0u);
    }
    float ref[3]={0.0f,0.0f,0.0f};
    if(drawSurf->cullDist!=0.0f) {
        ref[0]=drawSurf->lightingOrigin[0];
        ref[1]=drawSurf->lightingOrigin[1];
        ref[2]=drawSurf->lightingOrigin[2];
    }
    const GfxStaticModelDrawInst *insts=store_world->dpvs.smodelDrawInsts;
    for(unsigned i=0;i<drawSurf->instCount;++i) {
        const GfxStaticModelDrawInst &inst=insts[drawSurf->instIndices[i]];
        const float s=inst.scale;
        float (*dst)[4]=reinterpret_cast<float (*)[4]>(state->prim.constants[3]);
        dst[0][0]=inst.axis[0][0]*s; dst[0][1]=inst.axis[1][0]*s; dst[0][2]=inst.axis[2][0]*s; dst[0][3]=inst.origin[0]-ref[0];
        dst[1][0]=inst.axis[0][1]*s; dst[1][1]=inst.axis[1][1]*s; dst[1][2]=inst.axis[2][1]*s; dst[1][3]=inst.origin[1]-ref[1];
        dst[2][0]=inst.axis[0][2]*s; dst[2][1]=inst.axis[1][2]*s; dst[2][2]=inst.axis[2][2]*s; dst[2][3]=inst.origin[2]-ref[2];
        dst[3][0]=0.0f; dst[3][1]=0.0f; dst[3][2]=0.0f; dst[3][3]=1.0f;
        state->prim.constantsDirty[3]=true;
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
}
#endif
