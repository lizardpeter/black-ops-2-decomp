// enhanced/gfx_vk/r_draw_xmodel.cpp: gfx_d3d/r_draw_xmodel.cpp's model surfaces for the Vulkan renderer: the faithful
// functions (src/gfx_d3d/r_draw_xmodel_store.cpp) with each Direct3D call, and each of r_store_local.h's helpers that
// makes one, the renderer's of the same name (enhanced/include/enhanced/gfx_vk/engine_objects.h), its arguments
// unchanged.
#define T6_SOURCE "gfx_d3d/r_draw_xmodel.cpp"
#if defined(T6_STORE) && defined(T6_EXPLICIT)
#include "gfx_d3d/r_store_local.h"
#define T6_GFX_ENGINE_HELPERS
#include "enhanced/gfx_vk/engine_objects.h"

// 1407747F0  gfx_d3d/r_draw_xmodel.cpp:250 (CoDMPServer_PC 00AA7AC0)
// Vulkan.
// Original Store MP 1407747F0, ZM 140772330, SP 140615F50.
unsigned int R_DrawXModelSurfLitInternal(const unsigned long long *__restrict drawSurfList,unsigned int drawSurfCount,const StoreCmdBufContext *context,const GfxDrawSurfListInfo *__restrict info)
{
    (void)info;
    GfxCmdBufSourceState *source=context->source;
    GfxCmdBufState *state=context->state;
    const GfxBackEndData *data=source->input.data;
    unsigned long long drawSurf=drawSurfList[0];
    const unsigned long long targetKey=drawSurf&0xffffffffc1ff0000ULL;
    const float eyeOff[4]={
        Store_MaskFloat(source->eyeOffset[0],g_keepXYZ.m128_u32[0]),
        Store_MaskFloat(source->eyeOffset[1],g_keepXYZ.m128_u32[1]),
        Store_MaskFloat(source->eyeOffset[2],g_keepXYZ.m128_u32[2]),
        Store_MaskFloat(source->eyeOffset[3],g_keepXYZ.m128_u32[3])-1.0f
    };
    const unsigned int firstDepthHackFlags=source->depthHackFlags;
    const unsigned int firstMaterialTimeBits=Store_FloatBits(source->materialTime);
    const unsigned int firstBurnBits=Store_FloatBits(source->destructibleBurnAmount);
    const GfxModelRigidSurface *modelSurf=reinterpret_cast<const GfxModelRigidSurface *>(
        reinterpret_cast<const char *>(data)+static_cast<unsigned int>(drawSurf&0xffffULL)*4u);
    const unsigned short firstGfxEntIndex=modelSurf->surf.info.gfxEntIndex;
    unsigned int surfIdx=0;
    for(;;){
        const StoreBspSurface *xsurf=modelSurf->surf.xsurf;
        R_SetModelLightingForSource(modelSurf->surf.info.lightingHandle,source);
        StoreCmdBufContext localCtx=*context;
        R_SetReflectionProbe(&localCtx,static_cast<unsigned int>((drawSurf>>25)&0x1fULL));
        const int pieceCount=-16-modelSurf->surf.skinnedCachedOffset;
        if(pieceCount>0){
            ID3D11Buffer *vb=xsurf->vb;
            ID3D11Buffer *ib=xsurf->ib;
            for(int p=0;p<pieceCount;++p){
                const GfxModelRigidSurfacePiece &piece=modelSurf->pieces[p];
                Store_SetModelPieceWorldMatrix(piece.placement,eyeOff,source);
                GfxDrawPrimArgs args{piece.vertCount,piece.triCount,piece.baseIndex};
                if(state->prim.indexBuffer!=ib){
                    state->prim.indexBuffer=ib;
                    Vk_IASetIndexBuffer(state->prim.device,
                                ib,0x39u,0u);
                }
                state->prim.vertDeclType=(state->pass->materialType==3)?2:1;
                R_UpdateVertexDecl(state);
                R_SetStreamSource(&state->prim,vb,0u,0x20u);
                const MaterialPass *pass=state->pass;
                if(pass->perPrimArgCount!=0){
                    const MaterialShaderArgument *arg=pass->args;
                    unsigned argCount=pass->perPrimArgCount;
                    while(arg->type==MTL_ARG_CODE_VERTEX_CONST){
                        localCtx=*context;
                        R_SetVertexShaderConstantFromCode(&localCtx,arg);
                        ++arg;
                        if(--argCount==0) break;
                    }
                }
                R_DrawIndexedPrimitive(state,&state->prim,&args);
            }
        }
        ++surfIdx;
        if(surfIdx==drawSurfCount) break;
        drawSurf=drawSurfList[surfIdx];
        if((drawSurf&0xffffffffc1ff0000ULL)!=targetKey) break;
        modelSurf=reinterpret_cast<const GfxModelRigidSurface *>(
            reinterpret_cast<const char *>(data)+static_cast<unsigned int>(drawSurf&0xffffULL)*4u);
        const unsigned short nextGfxEntIndex=modelSurf->surf.info.gfxEntIndex;
        if(nextGfxEntIndex!=firstGfxEntIndex){
            unsigned int diff;
            if(nextGfxEntIndex!=0){
                const GfxEntity &ent=data->gfxEnts[nextGfxEntIndex];
                diff=(firstBurnBits^Store_FloatBits(ent.destructibleBurnAmount))
                    |(firstMaterialTimeBits^Store_FloatBits(ent.materialTime))
                    |((ent.renderFxFlags&0x40000000u)^firstDepthHackFlags);
            } else {
                diff=firstBurnBits|firstMaterialTimeBits|firstDepthHackFlags;
            }
            if(diff!=0) break;
        }
    }
    return surfIdx;
}
#endif
