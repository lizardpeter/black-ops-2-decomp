// gfx_d3d/r_draw_xmodel.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_draw_xmodel.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 1407747F0  gfx_d3d/r_draw_xmodel.cpp:250 (CoDMPServer_PC 00AA7AC0)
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
                    T6_COM_CALL(state->prim.device,19,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Buffer *,unsigned,unsigned),
                                ib,0x39u,0u);
                }
                state->prim.vertDeclType=(state->pass->materialType==3)?2:1;
                R_UpdateVertexDecl(state);
                Store_SetStreamSource(&state->prim,vb,0u,0x20u);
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
                const GfxEntity &ent=GfxBackEndData_gfxEnts(data)[nextGfxEntIndex];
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

// 140774C00  gfx_d3d/r_draw_xmodel.cpp:340 (CoDMPServer_PC 00AA7D20)
// Original Store MP 140774C00, ZM 140772740, SP 140616360.
unsigned int R_DrawXModelSurfCameraInternal(const unsigned long long *__restrict drawSurfList,unsigned int drawSurfCount,const StoreCmdBufContext *context,const GfxDrawSurfListInfo *__restrict info)
{
    GfxCmdBufSourceState *source=context->source;
    const GfxBackEndData *data=source->input.data;
    unsigned long long drawSurf=drawSurfList[0];
    unsigned long long mask=0xffffffffc1ff0000ULL;
    if((drawSurf&0x0300000000000000ULL)==0 && info->baseTechType<=1)
        mask=0xfffff000c0000000ULL;
    const unsigned long long targetKey=drawSurf&mask;
    const float eyeOff[4]={
        Store_MaskFloat(source->eyeOffset[0],g_keepXYZ.m128_u32[0]),
        Store_MaskFloat(source->eyeOffset[1],g_keepXYZ.m128_u32[1]),
        Store_MaskFloat(source->eyeOffset[2],g_keepXYZ.m128_u32[2]),
        Store_MaskFloat(source->eyeOffset[3],g_keepXYZ.m128_u32[3])-1.0f
    };
    const unsigned int firstMaterialTimeBits=Store_FloatBits(source->materialTime);
    const unsigned int firstBurnBits=Store_FloatBits(source->destructibleBurnAmount);
    const GfxModelRigidSurface *modelSurf=reinterpret_cast<const GfxModelRigidSurface *>(
        reinterpret_cast<const char *>(data)+static_cast<unsigned int>(drawSurf&0xffffULL)*4u);
    const unsigned short firstGfxEntIndex=modelSurf->surf.info.gfxEntIndex;
    const unsigned int firstTextureOverride=(firstGfxEntIndex!=0)
        ?static_cast<unsigned int>(GfxBackEndData_gfxEnts(data)[firstGfxEntIndex].textureOverrideIndex)
        :0xffffffffu;
    unsigned int surfIdx=0;
    for(;;){
        const StoreBspSurface *xsurf=modelSurf->surf.xsurf;
        const int pieceCount=-16-modelSurf->surf.skinnedCachedOffset;
        for(int p=0;p<pieceCount;++p){
            const GfxModelRigidSurfacePiece &piece=modelSurf->pieces[p];
            Store_SetModelPieceWorldMatrix(piece.placement,eyeOff,source);
            const StoreCmdBufContext localCtx=*context;
            R_DrawTriangles(&localCtx,xsurf,reinterpret_cast<const StoreBspTriRange *>(&piece));
        }
        ++surfIdx;
        if(surfIdx==drawSurfCount) break;
        drawSurf=drawSurfList[surfIdx];
        if((drawSurf&mask)!=targetKey) break;
        modelSurf=reinterpret_cast<const GfxModelRigidSurface *>(
            reinterpret_cast<const char *>(data)+static_cast<unsigned int>(drawSurf&0xffffULL)*4u);
        if((mask&0x00000fff00000000ULL)!=0){
            const unsigned short nextGfxEntIndex=modelSurf->surf.info.gfxEntIndex;
            if(nextGfxEntIndex!=firstGfxEntIndex){
                // B0034: inlined R_DrawXModelSurfCheckBreak gates textureOverrideIndex comparison with bitwise & 1
                // (TEXTURE_OVERRIDE = 1), checking only parity bit 0.
                // B0035: passes 0 instead of source->depthHackFlags for depthHackFlags.
                unsigned int diff;
                if(nextGfxEntIndex!=0){
                    const GfxEntity &ent=GfxBackEndData_gfxEnts(data)[nextGfxEntIndex];
                    diff=((firstTextureOverride^static_cast<unsigned int>(ent.textureOverrideIndex))&1u)
                        |(firstBurnBits^Store_FloatBits(ent.destructibleBurnAmount))
                        |(firstMaterialTimeBits^Store_FloatBits(ent.materialTime))
                        |(ent.renderFxFlags&0x40000000u);
                } else {
                    diff=((~firstTextureOverride)&1u)|firstBurnBits|firstMaterialTimeBits;
                }
                if(diff!=0) break;
            }
        }
    }
    return surfIdx;
}

// 140774F50  gfx_d3d/r_draw_xmodel.cpp:445 (CoDMPServer_PC 00AA7FC0)
// Original Store MP 140774F50, ZM 140772A90, SP 1406166B0.
unsigned int R_DrawXModelSurfInternal(const unsigned long long *__restrict drawSurfList,unsigned int drawSurfCount,const StoreCmdBufContext *context,const GfxDrawSurfListInfo *__restrict info)
{
    GfxCmdBufSourceState *source=context->source;
    const GfxBackEndData *data=source->input.data;
    unsigned long long drawSurf=drawSurfList[0];
    unsigned long long mask=0xffffffffc0000000ULL;
    if((drawSurf&0x0300000000000000ULL)==0 && info->baseTechType<=1)
        mask=0xfffff000c0000000ULL;
    const unsigned long long targetKey=drawSurf&mask;
    const float eyeOff[4]={
        Store_MaskFloat(source->eyeOffset[0],g_keepXYZ.m128_u32[0]),
        Store_MaskFloat(source->eyeOffset[1],g_keepXYZ.m128_u32[1]),
        Store_MaskFloat(source->eyeOffset[2],g_keepXYZ.m128_u32[2]),
        Store_MaskFloat(source->eyeOffset[3],g_keepXYZ.m128_u32[3])-1.0f
    };
    unsigned int surfIdx=0;
    for(;;){
        const GfxModelRigidSurface *modelSurf=reinterpret_cast<const GfxModelRigidSurface *>(
            reinterpret_cast<const char *>(data)+static_cast<unsigned int>(drawSurf&0xffffULL)*4u);
        const StoreBspSurface *xsurf=modelSurf->surf.xsurf;
        const int pieceCount=-16-modelSurf->surf.skinnedCachedOffset;
        for(int p=0;p<pieceCount;++p){
            const GfxModelRigidSurfacePiece &piece=modelSurf->pieces[p];
            Store_SetModelPieceWorldMatrix(piece.placement,eyeOff,source);
            const StoreCmdBufContext localCtx=*context;
            R_DrawTriangles(&localCtx,xsurf,reinterpret_cast<const StoreBspTriRange *>(&piece));
        }
        ++surfIdx;
        if(surfIdx==drawSurfCount) break;
        drawSurf=drawSurfList[surfIdx];
        if((drawSurf&mask)!=targetKey) break;
    }
    return surfIdx;
}
#endif
