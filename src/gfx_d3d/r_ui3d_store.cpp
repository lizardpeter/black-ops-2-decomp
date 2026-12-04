// gfx_d3d/r_ui3d.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_ui3d.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 1407236E0  gfx_d3d/r_ui3d.cpp:189 (CoDMPServer_PC 00A40790)
void R_UI3D_Shutdown()
{
    if(!g_ui3dStatus.initialized){
        return;
    }
    g_ui3dStatus.initialized=false;
    while(g_ui3dStatus.rendering){
        Sleep(1);
    }
    if(g_ui3dStatus.hasPingPongBuffer){
        StoreRenderTarget &pp=store_renderTargets[18];
        if(pp.colorView!=nullptr){
            IUnknown_Release(pp.colorView);
        }
        if(pp.depthView!=nullptr){
            IUnknown_Release(pp.depthView);
        }
        if(pp.image!=nullptr){
            Image_Release(pp.image);
        }
        memset(&pp,0,sizeof(pp));
    }
    StoreRenderTarget &rt=store_renderTargets[17];
    if(rt.colorView!=nullptr){
        IUnknown_Release(rt.colorView);
    }
    if(rt.depthView!=nullptr){
        IUnknown_Release(rt.depthView);
    }
    if(rt.image!=nullptr){
        Image_Release(rt.image);
    }
    g_ui3dStatus.hasPingPongBuffer=false;
    g_ui3dStatus.blurRadius=0.0f;
    memset(&rt,0,sizeof(rt));
    g_ui3dStatus.initialized=false;
}

// 140723D60  gfx_d3d/r_ui3d.cpp:431 (CoDMPServer_PC 00A40FB0)
void RB_UI3D_RenderToTexture(const void *cmds,const GfxUI3DBackend *rbUI3D,GfxCmdBufInput *input)
{
    if(rbUI3D->totalRenderCmds<1||rbUI3D->totalRenderCmdsThatDrawsSomething<1||cmds==nullptr){
        return;
    }
    int validWindows[6];
    int validCount=0;
    for(int i=0;i<6;++i){
        if(rbUI3D->renderCmdCount[i]>=1&&rbUI3D->renderCmdThatDrawsSomethingCount[i]>=1&&rbUI3D->viewport[i].height>0&&rbUI3D->viewport[i].width>0){
            validWindows[validCount++]=i;
        }
    }
    if(validCount==0){
        return;
    }
    // rendering marks the render as under way; nothing renders until the target is initialized
    g_ui3dStatus.rendering=true;
    if(!g_ui3dStatus.initialized){
        g_ui3dStatus.rendering=false;
        return;
    }
    R_InitCmdBufSourceState(&gfxCmdBufSourceState,input,0);
    gfxCmdBufSourceState.input.data=backEndData;
    R_InitCmdBufState(&gfxCmdBufState,backEndData);
    gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[17].width;
    gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[17].height;
    gfxCmdBufSourceState.viewportBehavior=0;
    StoreCmdBufContext ctx=gfxCmdBufContext;
    R_SetRenderTarget(&ctx,17);
    unsigned char curRt=gfxCmdBufState.renderTargetId;
    if(store_renderTargets[curRt].colorView!=nullptr){
        float zeroColor[4]={0.0f,0.0f,0.0f,0.0f};
        T6_COM_CALL(gfxCmdBufState.prim.device,50,void(WINAPI *)(void *,void *,const float *),store_renderTargets[curRt].colorView,zeroColor);
    }
    // the Store's code-image slots: 40 the arrow, 8 the blur source (142C47EB0, 142C47DB0)
    for(int i=0;i<validCount;++i){
        int wIdx=validWindows[i];
        gfxCmdBufSourceState.input.codeImages[40]=(store_ui3dArrowImage!=nullptr)?store_ui3dArrowImage:store_whiteImage;
        gfxCmdBufState.scissorEnabled=1;
        const GfxViewport &vp=rbUI3D->viewport[wIdx];
        D3D11_RECT rect{vp.x,vp.y,vp.x+vp.width,vp.y+vp.height};
        T6_COM_CALL(gfxCmdBufState.prim.device,45,void(WINAPI *)(void *,unsigned int,const D3D11_RECT *),1u,&rect);
        gfxCmdBufSourceState.sceneViewport=vp;
        gfxCmdBufSourceState.viewMode=VIEW_MODE_NONE;
        gfxCmdBufSourceState.viewportIsDirty=true;
        R_Set2D(&gfxCmdBufSourceState);
        int windowArg=wIdx;
        RB_ExecuteRenderCommandsLoop(cmds,&windowArg);
    }
    gfxCmdBufState.scissorEnabled=0;
    D3D11_RECT fullRect{0,0,8192,8192};
    T6_COM_CALL(gfxCmdBufState.prim.device,45,void(WINAPI *)(void *,unsigned int,const D3D11_RECT *),1u,&fullRect);
    R_ShutdownCmdBufState(&gfxCmdBufState);
    float blurRadius=rbUI3D->blurRadius;
    if(blurRadius>0.0f&&store_renderTargets[18].image!=nullptr&&
       store_renderTargets[17].width==store_renderTargets[18].width&&
       store_renderTargets[17].height==store_renderTargets[18].height){
        unsigned int color=0xFFFFFFFFu;
        if(blurRadius<1.0f){
            int alpha=Store_FloorToInt(blurRadius*255.0f+0.5f);
            blurRadius=1.0f;
            color=0x00FFFFFFu|(static_cast<unsigned int>(alpha&0xFF)<<24);
        }
        gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[11].width;
        gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[11].height;
        gfxCmdBufSourceState.viewportBehavior=1;
        ctx=gfxCmdBufContext;
        R_SetRenderTarget(&ctx,11);
        R_Set2D(&gfxCmdBufSourceState);
        gfxCmdBufSourceState.input.codeImages[8]=store_renderTargets[17].image;
        float *c85=gfxCmdBufSourceState.input.consts[85];
        if(c85[0]!=0.0f||c85[1]!=0.0f||c85[2]!=1.0f||c85[3]!=1.0f){
            ++gfxCmdBufSourceState.constVersions[85];
            c85[0]=0.0f;
            c85[1]=0.0f;
            c85[2]=1.0f;
            c85[3]=1.0f;
        }
        RB_FullScreenColoredFilter(store_feedbackReplaceMaterial,0xFFFFFFFFu);
        RB_GaussianFilter(blurRadius,blurRadius,11,9,10);
        gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[17].width;
        gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[17].height;
        gfxCmdBufSourceState.viewportBehavior=0;
        ctx=gfxCmdBufContext;
        R_SetRenderTarget(&ctx,17);
        gfxCmdBufSourceState.input.codeImages[8]=store_renderTargets[9].image;
        RB_FullScreenColoredFilter(store_feedbackBlendMaterial,color);
    }
    g_ui3dStatus.rendering=false;
}
#endif
