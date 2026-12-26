// gfx_d3d/rb_tess.cpp, Store build, enhanced (Direct3D; the Vulkan renderer's copy is enhanced/gfx_vk/rb_tess.cpp)
#define T6_SOURCE "gfx_d3d/rb_tess.cpp"
#if defined(T6_STORE) && !defined(T6_EXPLICIT)
#include "gfx_d3d/r_store_local.h"
#include "enhanced/xmodel_break.h"

// 140771D60  gfx_d3d/rb_tess.cpp:1558 (CoDMPServer_PC 00AA0EE0)
// Original Store MP 140771D60, ZM 14076F8A0, SP 140613520. Enhanced: P0049, the batch check below.
unsigned int R_TessXModelSkinnedDrawSurfList(const GfxDrawSurfListArgs *listArgs)
{
    const GfxDrawSurfListInfo *info=listArgs->info;
    const unsigned char baseTechType=info->baseTechType;
    StoreCmdBufContext localCtx=listArgs->context;
    GfxCmdBufSourceState *source=localCtx.source;
    GfxCmdBufState *state=localCtx.state;
    const unsigned int firstIdx=listArgs->firstDrawSurfIndex;
    const unsigned int drawSurfCount=info->drawSurfCount-firstIdx;
    const unsigned long long *drawSurfList=&info->drawSurfs[firstIdx];
    unsigned long long drawSurf=drawSurfList[0];
    const GfxBackEndData *data=source->input.data;
    R_SetObjectPlacement(source,&source->skinnedPlacement);
    unsigned long long mask=0xffffffffc1ff0000ULL;
    const GfxModelSkinnedSurface *modelSurf=reinterpret_cast<const GfxModelSkinnedSurface *>(
        reinterpret_cast<const char *>(data)+static_cast<unsigned int>(drawSurf&0xffffULL)*4u);
    const unsigned short firstGfxEntIndex=modelSurf->info.gfxEntIndex;
    unsigned int depthHackFlags=0;
    float materialTime=0.0f;
    float burnAmount=0.0f;
    int currTextureOverride=-1;
    int updatedBurn=0;
    if(info->cameraView!=0){
        if(firstGfxEntIndex!=0){
            const GfxEntity &ent=data->gfxEnts[firstGfxEntIndex];
            depthHackFlags=ent.renderFxFlags&0x40000000u;
            materialTime=ent.materialTime;
            burnAmount=ent.destructibleBurnAmount;
            currTextureOverride=ent.textureOverrideIndex;
            if(currTextureOverride!=-1){
                localCtx=listArgs->context;
                R_TextureOverride(data,&localCtx,modelSurf->info.dobjModelIndex,currTextureOverride);
            }
        }
        const unsigned int surfType=static_cast<unsigned int>((drawSurf>>52)&0xfULL);
        if(surfType-6u>4u || ((drawSurf>>18)&0x7fULL)==0){
            const float burnVec[4]={burnAmount,0.0f,0.0f,0.0f};
            updatedBurn=R_UpdateCodeConstantFromVec4(source,106u,burnVec);
        }
    } else {
        if(firstGfxEntIndex!=0)
            materialTime=data->gfxEnts[firstGfxEntIndex].materialTime;
    }
    const int updatedTime=R_UpdateMaterialTime(source,materialTime,burnAmount);
    const MaterialPass *pass=state->pass;
    if(pass->stableArgCount!=0){
        localCtx=listArgs->context;
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
    if((updatedTime|updatedBurn)!=0)
        Store_SetPassVertexShaderStableArgs(&localCtx);
    Store_SetDepthHackFlags(source,depthHackFlags);
    if(info->cameraView!=0){
        R_ChangeDepthRange(state,static_cast<GfxDepthRangeType>(depthHackFlags));
        localCtx=listArgs->context;
        R_SetupPassPerObjectArgs(&localCtx);
        if(baseTechType!=4)
            Store_SetPassPrimVertexShaderArgs(&localCtx);
    } else {
        R_ChangeDepthRange(state,GFX_DEPTH_RANGE_FULL);
        localCtx=listArgs->context;
        R_SetupPassPerObjectArgs(&localCtx);
        Store_SetPassPrimVertexShaderArgs(&localCtx);
        mask=0xffffffffc0000000ULL;
    }
    const unsigned int firstMaterialTimeBits=Store_FloatBits(materialTime);
    const unsigned int firstBurnBits=Store_FloatBits(burnAmount);
    const unsigned long long targetKey=drawSurf&mask;
    unsigned int surfIdx=0;
    for(;;){
        if(baseTechType==4){
            R_SetModelLightingForSource(modelSurf->info.lightingHandle,source);
            localCtx=listArgs->context;
            R_SetReflectionProbe(&localCtx,static_cast<unsigned int>((drawSurf>>25)&0x1fULL));
            Store_SetPassPrimVertexShaderArgs(&localCtx);
        }
        localCtx=listArgs->context;
        R_DrawXModelSkinnedModelSurf(&localCtx,modelSurf);
        ++surfIdx;
        if(surfIdx==drawSurfCount) break;
        drawSurf=drawSurfList[surfIdx];
        if((drawSurf&mask)!=targetKey) break;
        modelSurf=reinterpret_cast<const GfxModelSkinnedSurface *>(
            reinterpret_cast<const char *>(data)+static_cast<unsigned int>(drawSurf&0xffffULL)*4u);
        if(info->cameraView!=0){
            const unsigned short nextGfxEntIndex=modelSurf->info.gfxEntIndex;
            if(nextGfxEntIndex!=firstGfxEntIndex){
                // P0049 (B0034): the whole override index, not its lowest bit
                const GfxEntity *ent=nextGfxEntIndex!=0?&data->gfxEnts[nextGfxEntIndex]:nullptr;
                if(Enhanced_XModelEntityBreaksBatch(ent,currTextureOverride,depthHackFlags,firstMaterialTimeBits,firstBurnBits))
                    break;
            }
        }
    }
    return surfIdx;
}

#endif
