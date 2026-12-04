// gfx_d3d/r_draw_sunshadow.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_draw_sunshadow.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 14077CF90  gfx_d3d/r_draw_sunshadow.cpp:23 (CoDMPServer_PC 00AAC910)
void R_DrawSunShadowMapCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo)
{
    (void)viewInfo;
    const SunShadowDrawData *data=static_cast<const SunShadowDrawData *>(userData);
    StoreCmdBufContext rtCtx=*context;
    R_SetRenderTarget(&rtCtx,15);
    GfxCmdBufState *state=context->state;
    if(data->partition->partitionIndex==0){
        unsigned char rtId=state->renderTargetId;
        ID3D11DeviceContext *dev=state->prim.device;
        if(store_renderTargets[rtId].colorView!=nullptr){
            static const float shadowmapClearColor[4]={0.0f,0.0f,0.0f,0.0f};
            T6_COM_CALL(dev,50,void(WINAPI *)(void *,void *,const float *),store_renderTargets[rtId].colorView,shadowmapClearColor);
            rtId=state->renderTargetId;
        }
        T6_COM_CALL(dev,53,void(WINAPI *)(void *,void *,unsigned int,float,unsigned char),store_renderTargets[rtId].depthView,1u,0.0f,0);
    }
    state->scissorEnabled=1;
    int left=data->partition->viewport.x;
    int top=static_cast<int>(DX(sunShadowPartition))*data->partition->partitionIndex+data->partition->viewport.y;
    D3D11_RECT rect{left,top,left+data->partition->viewport.width,top+data->partition->viewport.height};
    T6_COM_CALL(state->prim.device,45,void(WINAPI *)(void *,unsigned int,const D3D11_RECT *),1u,&rect);
    StoreCmdBufContext drawCtx=*context;
    R_DrawSurfsDepthOnly(&drawCtx,data->drawList);
    state->scissorEnabled=0;
    D3D11_RECT fullRect{0,0,8192,8192};
    T6_COM_CALL(state->prim.device,45,void(WINAPI *)(void *,unsigned int,const D3D11_RECT *),1u,&fullRect);
}

// 14077D100  gfx_d3d/r_draw_sunshadow.cpp:88 (CoDMPServer_PC 00AACA40)
void R_DrawSunShadowMap(const GfxViewInfo *viewInfo,unsigned int partitionIndex,GfxCmdBuf *cmdBuf)
{
    GfxCmdBufSourceState source{};
    R_InitCmdBufSourceState(&source,viewInfo->input,0);
    const GfxBackEndData *data=viewInfo->input->data;
    const GfxSunShadowPartition *partition=&GfxBackEndData_sunShadowPartitions(data)[partitionIndex];
    const GfxDrawSurfListInfo *drawList=&viewInfo->drawList[partitionIndex+23u];
    source.viewportBehavior=0;
    source.renderTargetWidth=store_renderTargets[15].width;
    source.renderTargetHeight=store_renderTargets[15].height;
    float proj22=partition->shadowViewParms.projectionMatrix.m[2][2];
    float scale=Dvar_GetFloat(sm_polygonOffsetScale);
    int bias=Dvar_GetInt(sm_polygonOffsetBias);
    float biasVal=static_cast<float>(bias)*0.25f*proj22;
    if(source.input.consts[16][0]!=biasVal||source.input.consts[16][1]!=scale||source.input.consts[16][2]!=0.0f||source.input.consts[16][3]!=0.0f){
        ++source.constVersions[16];
        source.input.consts[16][0]=biasVal;
        source.input.consts[16][1]=scale;
        source.input.consts[16][2]=0.0f;
        source.input.consts[16][3]=0.0f;
    }
    int partSize=DX(sunShadowPartition);
    source.sceneViewport.x=0;
    source.sceneViewport.y=partSize*static_cast<int>(partitionIndex);
    source.sceneViewport.width=partSize;
    source.sceneViewport.height=partSize;
    source.viewMode=VIEW_MODE_NONE;
    source.viewportIsDirty=true;
    SunShadowDrawData cbData{partition,drawList};
    R_DrawCall(R_DrawSunShadowMapCallback,&cbData,&source,viewInfo,&partition->shadowViewParms,cmdBuf);
}
#endif
