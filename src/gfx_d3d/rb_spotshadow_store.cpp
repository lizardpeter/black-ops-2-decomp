// gfx_d3d/rb_spotshadow.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/rb_spotshadow.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 1407687E0  gfx_d3d/rb_spotshadow.cpp:34 (CoDMPServer_PC 00A96260)
void R_DrawSpotShadowMapCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo)
{
    (void)viewInfo;
    const SpotShadowDrawData *data=static_cast<const SpotShadowDrawData *>(userData);
    StoreCmdBufContext ctx=*context;
    R_SetRenderTarget(&ctx,data->spotShadow->renderTargetId);
    if(data->spotShadow->clearScreen!=0){
        GfxCmdBufState *state=context->state;
        unsigned char rtId=state->renderTargetId;
        ID3D11DeviceContext *dev=state->prim.device;
        if(store_renderTargets[rtId].colorView!=nullptr){
            static const float shadowmapClearColor[4]={0.0f,0.0f,0.0f,0.0f};
            T6_COM_CALL(dev,50,void(WINAPI *)(void *,void *,const float *),store_renderTargets[rtId].colorView,shadowmapClearColor);
            rtId=state->renderTargetId;
        }
        T6_COM_CALL(dev,53,void(WINAPI *)(void *,void *,unsigned int,float,unsigned char),store_renderTargets[rtId].depthView,1u,0.0f,0);
    }
    StoreCmdBufContext drawCtx=*context;
    R_DrawSurfsDepthOnly(&drawCtx,data->drawList);
}

// 1407688C0  gfx_d3d/rb_spotshadow.cpp:92 (CoDMPServer_PC 00A96300)
void R_DrawSpotShadowMap(const GfxViewInfo *viewInfo,unsigned int spotShadowIndex,GfxCmdBuf *cmdBuf)
{
    GfxCmdBufSourceState source{};
    R_InitCmdBufSourceState(&source,viewInfo->input,0);
    const GfxBackEndData *data=viewInfo->input->data;
    const GfxSpotShadow *spotShadow=&GfxBackEndData_spotShadows(data)[spotShadowIndex];
    const GfxDrawSurfListInfo *drawList=&viewInfo->drawList[spotShadowIndex+25u];
    unsigned char rtId=spotShadow->renderTargetId;
    source.viewportBehavior=s_viewportBehaviorForRenderTarget[rtId];
    source.renderTargetWidth=store_renderTargets[rtId].width;
    source.renderTargetHeight=store_renderTargets[rtId].height;
    float scale=Dvar_GetFloat(sm_polygonOffsetScale);
    int bias=Dvar_GetInt(sm_polygonOffsetBias);
    float biasVal=static_cast<float>(bias)*0.25f;
    if(source.input.consts[16][0]!=biasVal||source.input.consts[16][1]!=scale||source.input.consts[16][2]!=0.0f||source.input.consts[16][3]!=0.0f){
        ++source.constVersions[16];
        source.input.consts[16][0]=biasVal;
        source.input.consts[16][1]=scale;
        source.input.consts[16][2]=0.0f;
        source.input.consts[16][3]=0.0f;
    }
    source.sceneViewport.x=spotShadow->viewport.x;
    source.sceneViewport.y=spotShadow->viewport.y;
    source.sceneViewport.width=spotShadow->viewport.width;
    source.sceneViewport.height=spotShadow->viewport.height;
    source.viewMode=VIEW_MODE_NONE;
    source.viewportIsDirty=true;
    SpotShadowDrawData cbData{spotShadow,drawList};
    R_DrawCall(R_DrawSpotShadowMapCallback,&cbData,&source,viewInfo,&spotShadow->shadowViewParms,cmdBuf);
}
#endif
