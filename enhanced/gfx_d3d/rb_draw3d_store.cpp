// gfx_d3d/rb_draw3d.cpp, Store build, enhanced (both renderers): the emissive effects pass.
#define T6_SOURCE "gfx_d3d/rb_draw3d.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 1407178B0  gfx_d3d/rb_draw3d.cpp:1559 (CoDMPServer_PC 00A26520)
// Store MP 1407178B0, ZM 140715460, SP 1405BE570 (server R_DrawEmissiveFXCallback 00A26520).
// Enhanced: P0051, the two code images.
void R_DrawEmissiveFXCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo){
    struct EmissiveFXCallbackData {
        unsigned char renderTargetId;
        unsigned char pad[3];
        int drawSurfType;
    };
    const auto *cbData=static_cast<const EmissiveFXCallbackData *>(userData);
    const unsigned char rtId=cbData->renderTargetId;
    const int drawSurfType=cbData->drawSurfType;
    StoreCmdBufContext localCtx=*context;
    R_SetRenderTarget(&localCtx,rtId);
    if(!viewInfo->isExtraCamera&&viewInfo->drawList[drawSurfType].needResolve!=0){
        localCtx=*context;
        R_Resolve(&localCtx,store_renderTargets[6].image);
    }
    // P0051 (B0041): the resolved scene and float Z go to the source this draw uses, beside the two constants; the
    // original wrote them to the global gfxCmdBufSourceState, which R_DrawEmissiveFX's stack source doesn't read
    GfxCmdBufSourceState *source=context->source;
    source->input.codeImages[10]=store_renderTargets[6].image;
    source->input.codeImages[18]=Image_GetProg(11);
    float *c86=source->input.consts[86];
    if(c86[0]!=0.0f||c86[1]!=0.0f||c86[2]!=1.0f||c86[3]!=1.0f){
        c86[0]=0.0f;
        c86[1]=0.0f;
        c86[2]=1.0f;
        c86[3]=1.0f;
        source->constVersions[86]+=1;
    }
    const float c107X=(rtId==viewInfo->sceneComposition.mainSceneMSAA)?0.0f:1.0f;
    float *c107=source->input.consts[107];
    if(c107[0]!=c107X||c107[1]!=0.0f||c107[2]!=0.0f||c107[3]!=0.0f){
        c107[0]=c107X;
        c107[1]=0.0f;
        c107[2]=0.0f;
        c107[3]=0.0f;
        source->constVersions[107]+=1;
    }
    localCtx=*context;
    R_DrawSurfs(&localCtx,&viewInfo->drawList[drawSurfType]);
}

#endif
