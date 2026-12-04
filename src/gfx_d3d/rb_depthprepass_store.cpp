// gfx_d3d/rb_depthprepass.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/rb_depthprepass.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 1407692C0  gfx_d3d/rb_depthprepass.cpp:118 (CoDMPServer_PC 00A96810)
void R_DepthPrepassCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo)
{
    (void)userData;
    bool full=Dvar_GetBool(r_fullPrepass);
    StoreCmdBufContext rtCtx=*context;
    R_SetRenderTarget(&rtCtx,5);
    const int *lists=full?prepassDrawLists:partialPrepassDrawLists;
    int count=full?8:5;
    for(int i=0;i<count;++i){
        GfxDrawSurfListInfo info=viewInfo->drawList[lists[i]];
        if(info.drawSurfCount!=0){
            info.baseTechType=0;
            if(info.occlusionReportsMode==2){
                info.occlusionReportsMode=1;
            }
            StoreCmdBufContext drawCtx=*context;
            R_DrawSurfsDepthOnly(&drawCtx,&info);
        }
    }
}

// 1407693F0  gfx_d3d/rb_depthprepass.cpp:177 (CoDMPServer_PC 00A96920)
void R_DepthPrepass(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf)
{
    GfxCmdBufSourceState source{};
    R_InitCmdBufSourceState(&source,viewInfo->input,1);
    unsigned char rtId=viewInfo->sceneComposition.mainSceneMSAA;
    source.viewportBehavior=s_viewportBehaviorForRenderTarget[rtId];
    source.renderTargetWidth=store_renderTargets[rtId].width;
    source.renderTargetHeight=store_renderTargets[rtId].height;
    source.sceneViewport=viewInfo->sceneViewport;
    source.viewMode=VIEW_MODE_NONE;
    source.viewportIsDirty=true;
    R_DrawCall(R_DepthPrepassCallback,nullptr,&source,viewInfo,&viewInfo->viewParms,cmdBuf);
}
#endif
