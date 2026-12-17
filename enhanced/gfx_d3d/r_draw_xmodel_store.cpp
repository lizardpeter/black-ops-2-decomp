// gfx_d3d/r_draw_xmodel.cpp, Store build, enhanced (both renderers)
#define T6_SOURCE "gfx_d3d/r_draw_xmodel.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"
#include "enhanced/xmodel_break.h"

// 140774C00  gfx_d3d/r_draw_xmodel.cpp:340 (CoDMPServer_PC 00AA7D20)
// Original Store MP 140774C00, ZM 140772740, SP 140616360. Enhanced: P0049, the batch check below.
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
    const unsigned int firstDepthHackFlags=source->depthHackFlags;  // as the caller set them for the batch
    const unsigned int firstMaterialTimeBits=Store_FloatBits(source->materialTime);
    const unsigned int firstBurnBits=Store_FloatBits(source->destructibleBurnAmount);
    const GfxModelRigidSurface *modelSurf=reinterpret_cast<const GfxModelRigidSurface *>(
        reinterpret_cast<const char *>(data)+static_cast<unsigned int>(drawSurf&0xffffULL)*4u);
    const unsigned short firstGfxEntIndex=modelSurf->surf.info.gfxEntIndex;
    const unsigned int firstTextureOverride=(firstGfxEntIndex!=0)
        ?static_cast<unsigned int>(data->gfxEnts[firstGfxEntIndex].textureOverrideIndex)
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
                // P0049: the whole override index (B0034) and the batch's own depth-hack flags (B0035)
                const GfxEntity *ent=nextGfxEntIndex!=0?&data->gfxEnts[nextGfxEntIndex]:nullptr;
                if(Enhanced_XModelEntityBreaksBatch(ent,static_cast<int>(firstTextureOverride),firstDepthHackFlags,
                                                    firstMaterialTimeBits,firstBurnBits))
                    break;
            }
        }
    }
    return surfIdx;
}

#endif
