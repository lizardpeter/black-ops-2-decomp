// gfx_d3d/rb_tess.cpp, enhanced, both renderers (P0125, B0036): the static models' draw. The rest of the file's enhanced
// functions are in rb_tess_store.cpp and enhanced/gfx_vk/rb_tess.cpp.
#define T6_SOURCE "gfx_d3d/rb_tess.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 140772C80  gfx_d3d/rb_tess.cpp:2022 (CoDMPServer_PC 00AA1890)
// Original Store MP 140772C80, ZM 1407707C0, SP 140614440.
unsigned int R_TessStaticModelRigidList(const GfxDrawSurfListArgs *listArgs)
{
    const GfxDrawSurfListInfo *info=listArgs->info;
    const unsigned char baseTechType=info->baseTechType;
    StoreCmdBufContext localCtx=listArgs->context;
    GfxCmdBufSourceState *source=localCtx.source;
    GfxCmdBufState *state=localCtx.state;
    const MaterialPass *pass=state->pass;
    if(pass->stableArgCount!=0){
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
    // P0125 (B0036): the time set here is the scene's own, so the source has to say so. The original left the last entity's
    // materialTime, and the next entity with that same time kept this clock instead of its own.
    source->materialTime=0.0f;
    const float t=source->sceneDef.floatTime;
    const float frac=t-floorf(t);
    const float angle=frac*6.2831854820251465f;
    source->input.consts[25][0]=sinf(angle);
    source->input.consts[25][1]=cosf(angle);
    source->input.consts[25][2]=frac;
    source->input.consts[25][3]=t;
    ++source->constVersions[25];
    Store_SetPassVertexShaderStableArgs(&localCtx);
    source->objectPlacement=&s_manualObjectPlacement;
    Store_SetDepthHackFlags(source,0u);
    R_ChangeDepthRange(state,(source->cameraView!=0)?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
    const unsigned long long drawSurf=info->drawSurfs[listArgs->firstDrawSurfIndex];
    const StoreStaticModelDrawSurfList *primDrawSurfPos=reinterpret_cast<const StoreStaticModelDrawSurfList *>(
        &source->input.data->primDrawSurfsBuf[static_cast<unsigned int>(drawSurf&0xffffULL)*2u]);
    localCtx=listArgs->context;
    R_SetupPassPerObjectArgs(&localCtx);
    if(baseTechType==4){
        if(state->samplerState[15]!=0x72){
            state->samplerState[15]=0x72;
            R_HW_ForceSamplerState(state->prim.device,15u,0x72u);
        }
        localCtx=listArgs->context;
        R_DrawStaticModelsLit(primDrawSurfPos,&localCtx,info);
    } else {
        localCtx=listArgs->context;
        R_DrawStaticModels(primDrawSurfPos,&localCtx,info);
    }
    return 1;
}
#endif
