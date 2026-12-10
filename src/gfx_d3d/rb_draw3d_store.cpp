// gfx_d3d/rb_draw3d.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/rb_draw3d.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 1407195E0  gfx_d3d/rb_draw3d.cpp:455 (CoDMPServer_PC 00A25200)
void RB_CompositeSceneGroup()
{
    GfxBackEndData *data=backEndData;
    unsigned int count=data->viewInfoCount;
    if(count==0){
        return;
    }
    if(count==1){
        GfxViewInfo *v0=data->viewInfo;
        // the frame buffer's size (target 2, 142C3F7E8): composite only when the view doesn't cover it
        unsigned short rt2W=store_renderTargets[2].width;
        unsigned short rt2H=store_renderTargets[2].height;
        if(v0->displayViewport.x!=0||v0->displayViewport.width!=rt2W||v0->displayViewport.y!=0||v0->displayViewport.height!=rt2H){
            gfxCmdBufSourceState.renderTargetWidth=rt2W;
            gfxCmdBufSourceState.renderTargetHeight=rt2H;
            gfxCmdBufSourceState.viewportBehavior=1;
            StoreCmdBufContext ctx=gfxCmdBufContext;
            R_SetRenderTarget(&ctx,2);
            gfxCmdBufSourceState.sceneViewport.x=0;
            gfxCmdBufSourceState.sceneViewport.y=0;
            gfxCmdBufSourceState.sceneViewport.width=gfxCmdBufSourceState.renderTargetWidth;
            gfxCmdBufSourceState.sceneViewport.height=gfxCmdBufSourceState.renderTargetHeight;
            gfxCmdBufSourceState.viewMode=VIEW_MODE_NONE;
            gfxCmdBufSourceState.viewportIsDirty=true;
            R_Set2D(&gfxCmdBufSourceState);
            ctx=gfxCmdBufContext;
            R_Resolve(&ctx,store_renderTargets[7].image);  // 142C3F870
            gfxCmdBufSourceState.input.codeImages[8]=store_renderTargets[7].image;  // Store slot 8 (142C47DB0)
            float clearColor[4];
            Store_GetUnpackedColor(r_viewportBackingColor,clearColor);
            ID3D11DeviceContext *dev=gfxCmdBufState.prim.device;
            unsigned char curRt=gfxCmdBufState.renderTargetId;
            if(store_renderTargets[curRt].colorView!=nullptr){
                T6_COM_CALL(dev,50,void(WINAPI *)(void *,void *,const float *),store_renderTargets[curRt].colorView,clearColor);
            }
            RB_DrawStretchPic(
                store_feedbackReplaceMaterial,
                static_cast<float>(v0->displayViewport.x),
                static_cast<float>(v0->displayViewport.y),
                static_cast<float>(v0->displayViewport.width),
                static_cast<float>(v0->displayViewport.height),
                0.0f,0.0f,1.0f,1.0f,0xFFFFFFFFu);
            RB_EndTessSurface();
            count=data->viewInfoCount;
        }
    }
    for(unsigned int i=0;i<count;++i){
        GfxViewInfo *viewInfo=&data->viewInfo[i];
        if(!viewInfo->isExtraCamera){
            viewInfo->input->data=backEndData;
            R_InitCmdBufSourceState(&gfxCmdBufSourceState,&gfxCmdBufInput,0);
            gfxCmdBufSourceState.input.data=backEndData;
            R_InitCmdBufState(&gfxCmdBufState,backEndData);
            gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[3].width;
            gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[3].height;
            gfxCmdBufSourceState.viewportBehavior=0;
            StoreCmdBufContext ctx=gfxCmdBufContext;
            R_SetRenderTarget(&ctx,3);
            if(viewInfo->sonarRenderTargetInUse){  // the server's RB_SetSonarCodeImages, inlined
                gfxCmdBufSourceState.input.codeImages[41]=Image_GetProg(35);
                gfxCmdBufSourceState.input.codeImages[42]=Image_GetProg(37);
            }
            R_BeginView(&gfxCmdBufSourceState,&viewInfo->sceneDef,&viewInfo->viewParms);
            ++gfxCmdBufSourceState.constVersions[155];
            ++gfxCmdBufSourceState.constVersions[156];
            gfxCmdBufSourceState.sceneViewport=viewInfo->displayViewport;
            gfxCmdBufSourceState.viewMode=VIEW_MODE_NONE;
            gfxCmdBufSourceState.viewportIsDirty=true;
            for(int k=0;k<4;++k){
                gfxCmdBufSourceState.input.consts[155][k]=0.0f;
                gfxCmdBufSourceState.input.consts[156][k]=0.0f;
            }
            if(viewInfo->cmds!=nullptr){
                if(store_renderTargets[17].image!=nullptr){
                    gfxCmdBufSourceState.input.codeImages[33]=store_renderTargets[17].image;
                }
                RB_UI3D_SetShaderConstants(&gfxCmdBufSourceState,&viewInfo->rbUI3D);
                RB_QRCode_SetShaderConstants(&gfxCmdBufSourceState,&viewInfo->rbQRCode);
                if(store_renderTargets[19].image!=nullptr){
                    gfxCmdBufSourceState.input.codeImages[34]=store_renderTargets[19].image;
                }
                RB_ExecuteRenderCommandsLoop(viewInfo->cmds,nullptr);
            }
            R_ShutdownCmdBufState(&gfxCmdBufState);
        }
    }
    R_InitCmdBufState(&gfxCmdBufState,backEndData);
    GfxViewInfo *v0=backEndData->viewInfo;
    R_InitCmdBufSourceState(&gfxCmdBufSourceState,v0->input,0);
    R_InitCmdBufState(&gfxCmdBufState,backEndData);
    gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[2].width;
    gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[2].height;
    gfxCmdBufSourceState.viewportBehavior=1;
    StoreCmdBufContext ctx=gfxCmdBufContext;
    R_SetRenderTarget(&ctx,2);
    R_BeginView(&gfxCmdBufSourceState,&v0->sceneDef,&v0->viewParms);
    gfxCmdBufSourceState.sceneViewport=v0->displayViewport;
    gfxCmdBufSourceState.viewMode=VIEW_MODE_NONE;
    gfxCmdBufSourceState.viewportIsDirty=true;
    R_Set2D(&gfxCmdBufSourceState);
    R_ShutdownCmdBufState(&gfxCmdBufState);
}

// 140719390  gfx_d3d/rb_draw3d.cpp:895 (CoDMPServer_PC 00A25550)
void R_SetAndClearSceneTarget(const GfxViewInfo *viewInfo)
{
    float clearColor[4];
    if(viewInfo->isExtraCamera){
        EnterCriticalSection(&s_criticalSectionDxDevice);
        R_InitCmdBufState(&gfxCmdBufState,backEndData);
        unsigned char rtId=viewInfo->sceneComposition.mainSceneMSAA;
        gfxCmdBufSourceState.viewportBehavior=s_viewportBehaviorForRenderTarget[rtId];
        gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[rtId].width;
        gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[rtId].height;
        StoreCmdBufContext ctx=gfxCmdBufContext;
        R_SetRenderTarget(&ctx,rtId);
        clearColor[0]=0.0f;
        clearColor[1]=0.0f;
        clearColor[2]=0.0f;
        clearColor[3]=1.0f;
    }else{
        EnterCriticalSection(&s_criticalSectionDxDevice);
        R_InitCmdBufState(&gfxCmdBufState,backEndData);
        unsigned char rtId=viewInfo->sceneComposition.mainSceneMSAA;
        gfxCmdBufSourceState.viewportBehavior=s_viewportBehaviorForRenderTarget[rtId];
        gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[rtId].width;
        gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[rtId].height;
        StoreCmdBufContext ctx=gfxCmdBufContext;
        R_SetRenderTarget(&ctx,rtId);
        const dvar_t *colorDvar=((Sys_Milliseconds()&0x200)!=0)?r_clearColor2:r_clearColor;
        Store_GetUnpackedColor(colorDvar,clearColor);
    }
    unsigned char curRt=gfxCmdBufState.renderTargetId;
    ID3D11DeviceContext *dev=gfxCmdBufState.prim.device;
    if(store_renderTargets[curRt].colorView!=nullptr){
        T6_COM_CALL(dev,50,void(WINAPI *)(void *,void *,const float *),store_renderTargets[curRt].colorView,clearColor);
        curRt=gfxCmdBufState.renderTargetId;
    }
    T6_COM_CALL(dev,53,void(WINAPI *)(void *,void *,unsigned int,float,unsigned char),store_renderTargets[curRt].depthView,3u,0.0f,0);
    R_ShutdownCmdBufState(&gfxCmdBufState);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
}

// 140717720  gfx_d3d/rb_draw3d.cpp:1481 (CoDMPServer_PC 00A262C0)
// Store MP 140717720, ZM 1407152D0, SP 1405BE3E0 (server R_DrawEmissiveOpaqueCallback 00A262C0).
void R_DrawEmissiveOpaqueCallback(const void *,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo){
    StoreCmdBufContext localCtx=*context;
    R_SetRenderTarget(&localCtx,viewInfo->sceneComposition.mainSceneMSAA);
    GfxCmdBufSourceState *source=context->source;
    Store_SetSonarCodeImagesIfNeeded(context,viewInfo);
    source->input.codeImages[35]=store_renderTargets[21].image;
    source->input.codeImages[36]=store_renderTargets[22].image;
    source->input.codeImages[37]=store_renderTargets[23].image;
    source->input.codeImages[38]=store_renderTargets[24].image;
    localCtx=*context;
    R_DrawSurfs(&localCtx,&viewInfo->drawList[17]);
}

// 1407177E0  gfx_d3d/rb_draw3d.cpp:1522 (CoDMPServer_PC 00A26450)
// Store MP 1407177E0, ZM 140715390, SP 1405BE4A0 (server R_DrawEmissiveOpaque 00A26450).
void R_DrawEmissiveOpaque(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf){
    GfxCmdBufSourceState source;
    R_InitCmdBufSourceState(&source,viewInfo->input,1);
    R_SetDebugShaderFeatures(&source);
    Store_SetupSourceForRenderTarget(&source,viewInfo,viewInfo->sceneComposition.mainSceneMSAA);
    R_DrawCall(R_DrawEmissiveOpaqueCallback,nullptr,&source,viewInfo,&viewInfo->viewParms,cmdBuf);
}

// 1407178B0  gfx_d3d/rb_draw3d.cpp:1559 (CoDMPServer_PC 00A26520)
// Store MP 1407178B0, ZM 140715460, SP 1405BE570 (server R_DrawEmissiveFXCallback 00A26520).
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
    // B0041: R_DrawEmissiveFXCallback writes codeImages[4] and codeImages[12] to the global gfxCmdBufSourceState
    // instead of context->source, while updating code constants 86 and 107 on context->source.
    gfxCmdBufSourceState.input.codeImages[10]=store_renderTargets[6].image;
    gfxCmdBufSourceState.input.codeImages[18]=Image_GetProg(11);
    GfxCmdBufSourceState *source=context->source;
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

// 140717A30  gfx_d3d/rb_draw3d.cpp:1745 (CoDMPServer_PC 00A26690)
// Store MP 140717A30, ZM 1407155E0, SP 1405BE6F0 (server R_DrawEmissiveFX 00A26690).
void R_DrawEmissiveFX(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf,int drawSurfType,int,unsigned char renderTargetId){
    GfxCmdBufSourceState source;
    R_InitCmdBufSourceState(&source,viewInfo->input,1);
    R_SetDebugShaderFeatures(&source);
    Store_SetupSourceForRenderTarget(&source,viewInfo,viewInfo->sceneComposition.mainSceneMSAA);
    struct {
        unsigned char renderTargetId;
        unsigned char pad[3];
        int drawSurfType;
    } cbData={renderTargetId,{0,0,0},drawSurfType};
    R_DrawCall(R_DrawEmissiveFXCallback,&cbData,&source,viewInfo,&viewInfo->viewParms,cmdBuf);
}

// 140717B30  gfx_d3d/rb_draw3d.cpp:1763 (CoDMPServer_PC 00A26770)
// Store MP 140717B30, ZM 1407156E0, SP 1405BE7F0 (server R_DrawEmissiveFX 00A26770).
void R_DrawEmissiveFX(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf){
    R_DrawEmissiveFX(viewInfo,cmdBuf,18,2,viewInfo->sceneComposition.mainSceneMSAA);
}

// 140717B50  gfx_d3d/rb_draw3d.cpp:1769 (CoDMPServer_PC 00A267A0)
// Store MP 140717B50, ZM 140715700, SP 1405BE810 (server R_DrawViewmodelFX 00A267A0).
void R_DrawViewmodelFX(const GfxViewInfo *viewInfo,GfxCmdBuf *cmdBuf){
    R_DrawEmissiveFX(viewInfo,cmdBuf,20,2,viewInfo->sceneComposition.mainSceneMSAA);
}

// 140717B70  gfx_d3d/rb_draw3d.cpp:1785 (CoDMPServer_PC 00A267D0)
void R_DrawPostBlur(const GfxViewInfo *viewInfo,unsigned char renderTarget)
{
    if(viewInfo->drawList[22].drawSurfCount==0){
        return;
    }
    EnterCriticalSection(&s_criticalSectionDxDevice);
    GfxCmdBuf cmdBuf{};
    cmdBuf.device=DX(context);
    R_DrawPostBlur(viewInfo,&cmdBuf,renderTarget);
    R_InitCmdBufState(&gfxCmdBufState,backEndData);
    StoreCmdBufContext ctx=gfxCmdBufContext;
    R_SetRenderTarget(&ctx,renderTarget);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
}

// 140717C00  gfx_d3d/rb_draw3d.cpp:1820 (CoDMPServer_PC 00A26840)
void R_DrawSuperflare(const GfxViewInfo *viewInfo,unsigned char renderTarget,int superflareDrawlistModes)
{
    if(viewInfo->drawList[19].drawSurfCount==0){
        return;
    }
    if(Dvar_GetInt(r_superflare_drawlist)!=superflareDrawlistModes){
        return;
    }
    EnterCriticalSection(&s_criticalSectionDxDevice);
    GfxCmdBuf cmdBuf{};
    cmdBuf.device=DX(context);
    if(Dvar_GetBool(r_superFlareDraw)){
        R_DrawEmissiveFX(viewInfo,&cmdBuf,19,0,renderTarget);
    }
    R_InitCmdBufState(&gfxCmdBufState,backEndData);
    StoreCmdBufContext ctx=gfxCmdBufContext;
    R_SetRenderTarget(&ctx,renderTarget);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
}

// 140717D30  gfx_d3d/rb_draw3d.cpp:2012 (CoDMPServer_PC 00A26B10)
void RB_SonarRenderToTexture(const GfxBackEndData *data,const GfxViewInfo *viewInfo)
{
    if(!viewInfo->sonarRenderTargetInUse&&viewInfo->drawList[6].drawSurfCount==0){
        return;
    }
    EnterCriticalSection(&s_criticalSectionDxDevice);
    R_InitCmdBufSourceState(&gfxCmdBufSourceState,viewInfo->input,0);
    R_InitCmdBufState(&gfxCmdBufState,backEndData);
    gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[0x39].width;
    gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[0x39].height;
    gfxCmdBufSourceState.viewportBehavior=1;
    StoreCmdBufContext ctx=gfxCmdBufContext;
    R_SetRenderTarget(&ctx,0x39);
    ID3D11DeviceContext *dev=gfxCmdBufState.prim.device;
    unsigned char rtId=gfxCmdBufState.renderTargetId;
    if(store_renderTargets[rtId].colorView!=nullptr){
        static const float colorBlackBlank[4]={0.0f,0.0f,0.0f,0.0f};
        T6_COM_CALL(dev,50,void(WINAPI *)(void *,void *,const float *),store_renderTargets[rtId].colorView,colorBlackBlank);
        rtId=gfxCmdBufState.renderTargetId;
    }
    T6_COM_CALL(dev,53,void(WINAPI *)(void *,void *,unsigned int,float,unsigned char),store_renderTargets[rtId].depthView,3u,0.0f,0);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    if(viewInfo->drawList[6].drawSurfCount!=0){
        GfxWorkerData *workerData=const_cast<GfxWorkerData *>(&data->workerData[viewInfo->viewInfoIndex]);
        if(workerData->cmdBufValid[6]!=0){
            Sys_AssistAndWaitWorkerCmdInternal(&workerData->cmdBufBatchGroup[6]);
            EnterCriticalSection(&s_criticalSectionDxDevice);
            Store_ExecuteAndReleaseDeferredCmdList(workerData->cmdBuf[6].commandList);
            LeaveCriticalSection(&s_criticalSectionDxDevice);
        }else{
            EnterCriticalSection(&s_criticalSectionDxDevice);
            GfxCmdBuf cmdBuf{};
            cmdBuf.device=DX(context);
            R_DrawSonar(viewInfo,&cmdBuf);
            LeaveCriticalSection(&s_criticalSectionDxDevice);
        }
    }
    EnterCriticalSection(&s_criticalSectionDxDevice);
    float blur=viewInfo->sonarBlur;
    if(blur>0.0f){
        RB_GaussianFilter(blur,blur,0x39,0x39,0x3a);
    }
    R_ShutdownCmdBufState(&gfxCmdBufState);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
}

// 140717F80  gfx_d3d/rb_draw3d.cpp:2118 (CoDMPServer_PC 00A26CB0)
int RB_DrawLitCommandBuffer(const GfxBackEndData *data,const GfxViewInfo *viewInfo,unsigned char cmdBufType,unsigned int cmdBufCount,void (*drawFunction)(const GfxViewInfo *,GfxCmdBuf *,int),int phase,const char *label,unsigned int drawList,int timer)
{
    (void)timer;
    if(viewInfo->drawList[drawList].drawSurfCount==0){
        return 0;
    }
    GfxWorkerData *workerData=const_cast<GfxWorkerData *>(&data->workerData[viewInfo->viewInfoIndex]);
    if(workerData->cmdBufValid[cmdBufType]!=0){
        for(unsigned int i=0;i<cmdBufCount;++i){
            va("wait %s",label);
            unsigned char idx=static_cast<unsigned char>(cmdBufType+i);
            Sys_AssistAndWaitWorkerCmdInternal(&workerData->cmdBufBatchGroup[idx]);
            EnterCriticalSection(&s_criticalSectionDxDevice);
            Store_ExecuteAndReleaseDeferredCmdList(workerData->cmdBuf[idx].commandList);
            LeaveCriticalSection(&s_criticalSectionDxDevice);
        }
    }else{
        EnterCriticalSection(&s_criticalSectionDxDevice);
        GfxCmdBuf cmdBuf{};
        cmdBuf.device=DX(context);
        drawFunction(viewInfo,&cmdBuf,phase);
        LeaveCriticalSection(&s_criticalSectionDxDevice);
    }
    return static_cast<int>(viewInfo->drawList[drawList].drawSurfCount);
}

// 140718110  gfx_d3d/rb_draw3d.cpp:2191 (CoDMPServer_PC 00A26E00)
void RB_DrawMiscCommandBuffer(const GfxBackEndData *data,const GfxViewInfo *viewInfo,unsigned char cmdBufType,void (*drawFunction)(const GfxViewInfo *,GfxCmdBuf *),const char *label,unsigned int drawList,int timer)
{
    (void)timer;
    if(viewInfo->drawList[drawList].drawSurfCount==0){
        return;
    }
    GfxWorkerData *workerData=const_cast<GfxWorkerData *>(&data->workerData[viewInfo->viewInfoIndex]);
    if(workerData->cmdBufValid[cmdBufType]!=0){
        va("wait %s",label);
        Sys_AssistAndWaitWorkerCmdInternal(&workerData->cmdBufBatchGroup[cmdBufType]);
        EnterCriticalSection(&s_criticalSectionDxDevice);
        Store_ExecuteAndReleaseDeferredCmdList(workerData->cmdBuf[cmdBufType].commandList);
    }else{
        EnterCriticalSection(&s_criticalSectionDxDevice);
        GfxCmdBuf cmdBuf{};
        cmdBuf.device=DX(context);
        drawFunction(viewInfo,&cmdBuf);
    }
    LeaveCriticalSection(&s_criticalSectionDxDevice);
}
// 140718220  gfx_d3d/rb_draw3d.cpp:2257 (CoDMPServer_PC 00A26F00)
void RB_DrawWaypoints(const GfxViewInfo *viewInfo,unsigned char renderTarget)
{
    if(viewInfo->isExtraCamera){
        return;
    }
    if(s_rbWaypointCount[viewInfo->localClientNum]<=0){
        return;
    }
    if(viewInfo->drawWaypointsPostBloom){
        RB_DrawWaypoints_Client(viewInfo->localClientNum,viewInfo);
        return;
    }
    EnterCriticalSection(&s_criticalSectionDxDevice);
    R_InitCmdBufSourceState(&gfxCmdBufSourceState,viewInfo->input,0);
    R_InitCmdBufState(&gfxCmdBufState,backEndData);
    gfxCmdBufSourceState.viewportBehavior=s_viewportBehaviorForRenderTarget[renderTarget];
    gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[renderTarget].width;
    gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[renderTarget].height;
    StoreCmdBufContext ctx=gfxCmdBufContext;
    R_SetRenderTarget(&ctx,renderTarget);
    R_BeginView(&gfxCmdBufSourceState,&viewInfo->sceneDef,&viewInfo->viewParms);
    gfxCmdBufSourceState.viewportIsDirty=true;
    gfxCmdBufSourceState.viewMode=VIEW_MODE_NONE;
    gfxCmdBufSourceState.sceneViewport=viewInfo->sceneViewport;
    RB_DrawWaypoints_Client(viewInfo->localClientNum,viewInfo);
    R_ShutdownCmdBufState(&gfxCmdBufState);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
}


void RB_DrawCoronas(int localClientNum);       // 140724C80
void RB_DrawOcclusionQuerySprite(OcclusionQuery *occlusionQuery);
void RB_SSAO(const GfxViewInfo *viewInfo);
void RB_BloomLDR(const GfxViewInfo *viewInfo);
void RB_UI3D_RenderToTexture(const void *cmds,const GfxUI3DBackend *rbUI3D,GfxCmdBufInput *input);
extern OcclusionQuery s_occlusionQueries[40];
extern SunFlareDynamic sunFlareArray[4];
extern const dvar_t *store_developer;

// The source's render target size and viewport behaviour for a target, as R_SetRenderTargetSize sets them
static void Store_SetRenderTargetSize(unsigned char renderTarget)
{
    gfxCmdBufSourceState.viewportBehavior=static_cast<GfxViewportBehavior>(s_viewportBehaviorForRenderTarget[renderTarget]);
    gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[renderTarget].width;
    gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[renderTarget].height;
}

// The scene's depth target (4), set as R_SetRenderTargetSize and R_SetRenderTarget would
static void Store_SetSceneDepthTarget()
{
    gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[4].width;
    gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[4].height;
    gfxCmdBufSourceState.viewportBehavior=static_cast<GfxViewportBehavior>(1);
    StoreCmdBufContext ctx=gfxCmdBufContext;
    R_SetRenderTarget(&ctx,4);
}

// RB_DrawMiscCommandBuffer, inlined, for the passes after the opaque scene: a worker's command list when it
// recorded one, otherwise the draw on the immediate context
static void Store_DrawMiscCommandBuffer(const GfxBackEndData *data,const GfxViewInfo *viewInfo,unsigned char cmdBufType,
    void (*drawFunction)(const GfxViewInfo *,GfxCmdBuf *),const char *label,unsigned int drawList)
{
    if(viewInfo->drawList[drawList].drawSurfCount==0)
        return;
    GfxWorkerData *workerData=const_cast<GfxWorkerData *>(&data->workerData[viewInfo->viewInfoIndex]);
    if(workerData->cmdBufValid[cmdBufType]!=0){
        va("wait %s",label);
        Sys_AssistAndWaitWorkerCmdInternal(&workerData->cmdBufBatchGroup[cmdBufType]);
        EnterCriticalSection(&s_criticalSectionDxDevice);
        Store_ExecuteAndReleaseDeferredCmdList(workerData->cmdBuf[cmdBufType].commandList);
    }else{
        EnterCriticalSection(&s_criticalSectionDxDevice);
        GfxCmdBuf cmdBuf;
        cmdBuf.device=DX(context);
        drawFunction(viewInfo,&cmdBuf);
    }
    LeaveCriticalSection(&s_criticalSectionDxDevice);
}

// 140718370  gfx_d3d/rb_draw3d.cpp (Xbox 360 client MAP: RB_StandardDrawCommands 82CA9C38)
// One view of the scene: the UI3D and sonar textures, the sun's and the spot lights' shadow maps, the scene target,
// the depth prepass (or the stencil depth hack's lit pass), the lit passes before and after the opaque resolve,
// SSAO, the emissive and quasi-opaque passes, transparency, the occlusion queries, the sun and the coronas, the
// effects, viewmodel passes and superflares, the waypoints and the post-blur list, the frame's fence, and bloom.
// The PC records most passes on worker threads (deferred contexts); a pass a worker recorded is waited for and its
// command list executed, otherwise it is drawn here. The Store inlines RB_SunShadowMaps, RB_SpotShadowMaps,
// RB_DrawDepthPrepassCommandBuffer, RB_ResolveScene, RB_DrawOcclusionQueries, RB_DrawSun, four
// RB_DrawMiscCommandBuffer calls and RB_EndSceneRendering.
void RB_StandardDrawCommands(GfxViewInfo *viewInfo)
{
    const bool isExtraCamera=viewInfo->isExtraCamera;
    GfxBackEndData *const data=backEndData;
    if(!isExtraCamera){
        EnterCriticalSection(&s_criticalSectionDxDevice);
        RB_UI3D_RenderToTexture(viewInfo->cmds,&viewInfo->rbUI3D,viewInfo->input);
        LeaveCriticalSection(&s_criticalSectionDxDevice);
        RB_SonarRenderToTexture(data,viewInfo);
    }
    const int isRenderingFullScreen=viewInfo->isRenderingFullScreen;
    const GfxViewport savedViewport=viewInfo->sceneViewport;
    if(viewInfo->dynamicShadowType==1){
        // RB_SunShadowMaps
        if(data->shadowableLightHasShadowMap[store_world->sunPrimaryLightIndex]){
            for(unsigned int partition=0;partition<2;++partition){
                GfxWorkerData *workerData=&data->workerData[viewInfo->viewInfoIndex];
                const unsigned char cmdBufType=static_cast<unsigned char>(partition+0x1a);
                if(workerData->cmdBufValid[cmdBufType]!=0){
                    Sys_AssistAndWaitWorkerCmdInternal(&workerData->cmdBufBatchGroup[cmdBufType]);
                    EnterCriticalSection(&s_criticalSectionDxDevice);
                    Store_ExecuteAndReleaseDeferredCmdList(workerData->cmdBuf[cmdBufType].commandList);
                }else{
                    EnterCriticalSection(&s_criticalSectionDxDevice);
                    GfxCmdBuf cmdBuf;
                    cmdBuf.device=DX(context);
                    R_DrawSunShadowMap(viewInfo,partition,&cmdBuf);
                }
                LeaveCriticalSection(&s_criticalSectionDxDevice);
            }
        }
        // RB_SpotShadowMaps
        for(unsigned int spot=0;spot<data->spotShadowCount;++spot){
            GfxWorkerData *workerData=&data->workerData[viewInfo->viewInfoIndex];
            const unsigned char cmdBufType=static_cast<unsigned char>(spot+0x1c);
            if(workerData->cmdBufValid[cmdBufType]!=0){
                Sys_AssistAndWaitWorkerCmdInternal(&workerData->cmdBufBatchGroup[cmdBufType]);
                const GfxCmdBuf recorded=workerData->cmdBuf[cmdBufType];
                EnterCriticalSection(&s_criticalSectionDxDevice);
                Store_ExecuteAndReleaseDeferredCmdList(recorded.commandList);
            }else{
                EnterCriticalSection(&s_criticalSectionDxDevice);
                GfxCmdBuf cmdBuf;
                cmdBuf.device=DX(context);
                R_DrawSpotShadowMap(viewInfo,spot,&cmdBuf);
            }
            LeaveCriticalSection(&s_criticalSectionDxDevice);
        }
    }
    R_SetAndClearSceneTarget(viewInfo);
    RB_DrawLitCommandBuffer(data,viewInfo,0x10,1,R_DrawLit,13,"DEPTH_HACK",13,0);
    if(!isExtraCamera){
        // RB_DrawDepthPrepassCommandBuffer
        GfxWorkerData *workerData=&data->workerData[viewInfo->viewInfoIndex];
        if(workerData->cmdBufValid[0x20]!=0){
            Sys_AssistAndWaitWorkerCmdInternal(&workerData->cmdBufBatchGroup[0x20]);
            EnterCriticalSection(&s_criticalSectionDxDevice);
            Store_ExecuteAndReleaseDeferredCmdList(workerData->cmdBuf[0x20].commandList);
        }else{
            EnterCriticalSection(&s_criticalSectionDxDevice);
            GfxCmdBuf cmdBuf;
            cmdBuf.device=DX(context);
            StoreCmdBufContext ctx=gfxCmdBufContext;
            R_SetRenderTarget(&ctx,5);
            R_DepthPrepass(viewInfo,&cmdBuf);
            Store_SetSceneDepthTarget();
        }
        LeaveCriticalSection(&s_criticalSectionDxDevice);
    }
    RB_DrawLitCommandBuffer(data,viewInfo,0,1,R_DrawLitBsp,0,"LIT_BSP",0,0);
    RB_DrawLitCommandBuffer(data,viewInfo,1,1,R_DrawLitStaticModel,1,"LIT_STATIC_MODEL",1,0);
    RB_DrawLitCommandBuffer(data,viewInfo,2,1,R_DrawLit,2,"LIT",2,0);
    RB_DrawLitCommandBuffer(data,viewInfo,7,2,R_DrawLitBsp,7,"LIGHT_MAP_BSP",7,0);
    RB_DrawLitCommandBuffer(data,viewInfo,9,2,R_DrawLitStaticModel,8,"LIGHT_MAP_STATIC_MODEL",8,0);
    RB_DrawLitCommandBuffer(data,viewInfo,0xb,2,R_DrawLit,9,"LIGHT_MAP",9,0);
    RB_DrawMiscCommandBuffer(data,viewInfo,0x14,R_DrawEmissiveOpaque,"EMISSIVE_OPAQUE",0x11,0);
    RB_DrawMiscCommandBuffer(data,viewInfo,0x13,R_DrawLitQuasiOpaque,"LIT_QUASI_OPAQUE",0x10,0);
    if(!isExtraCamera){
        // RB_ResolveScene: the opaque scene, its depth, and SSAO
        EnterCriticalSection(&s_criticalSectionDxDevice);
        if(viewInfo->needResolveOpaque){
            StoreCmdBufContext ctx=gfxCmdBufContext;
            R_Resolve(&ctx,store_renderTargets[7].image);
        }
        StoreCmdBufContext ctx=gfxCmdBufContext;
        R_ResolveFloatZ(&ctx);
        Store_SetSceneDepthTarget();
        LeaveCriticalSection(&s_criticalSectionDxDevice);
        EnterCriticalSection(&s_criticalSectionDxDevice);
        RB_SSAO(viewInfo);
        LeaveCriticalSection(&s_criticalSectionDxDevice);
    }
    int postResolveCount=RB_DrawLitCommandBuffer(data,viewInfo,3,1,R_DrawLitBsp,3,"LIT_BSP_POST_RESOLVE",3,0);
    postResolveCount+=RB_DrawLitCommandBuffer(data,viewInfo,4,1,R_DrawLitStaticModel,4,"LIT_STATIC_MODEL_POST_RESOLVE",4,0);
    postResolveCount+=RB_DrawLitCommandBuffer(data,viewInfo,5,1,R_DrawLit,5,"LIT_POST_RESOLVE",5,0);
    postResolveCount+=RB_DrawLitCommandBuffer(data,viewInfo,0xd,1,R_DrawLitBsp,10,"LIGHT_MAP_BSP_POST_RESOLVE",10,0);
    postResolveCount+=RB_DrawLitCommandBuffer(data,viewInfo,0xe,1,R_DrawLitStaticModel,0xb,"LIGHT_MAP_STATIC_MODEL_POST_RESOLVE",0xb,0);
    postResolveCount=RB_DrawLitCommandBuffer(data,viewInfo,0xf,1,R_DrawLit,0xc,"LIGHT_MAP_POST_RESOLVE",0xc,0)+postResolveCount;
    if(postResolveCount>0&&!isExtraCamera){
        // the scene's depth again, after the passes drawn into it
        EnterCriticalSection(&s_criticalSectionDxDevice);
        R_InitCmdBufState(&gfxCmdBufState,backEndData);
        StoreCmdBufContext ctx=gfxCmdBufContext;
        R_ResolveFloatZ(&ctx);
        Store_SetSceneDepthTarget();
        R_ShutdownCmdBufState(&gfxCmdBufState);
        LeaveCriticalSection(&s_criticalSectionDxDevice);
    }
    RB_DrawMiscCommandBuffer(data,viewInfo,0x11,R_DrawTrans,"TRANS",0xe,0);
    EnterCriticalSection(&s_criticalSectionDxDevice);
    R_InitCmdBufSourceState(&gfxCmdBufSourceState,viewInfo->input,0);
    R_InitCmdBufState(&gfxCmdBufState,backEndData);
    {
        Store_SetRenderTargetSize(viewInfo->sceneComposition.mainSceneMSAA);
        StoreCmdBufContext ctx=gfxCmdBufContext;
        R_SetRenderTarget(&ctx,viewInfo->sceneComposition.mainSceneMSAA);
    }
    R_BeginView(&gfxCmdBufSourceState,&viewInfo->sceneDef,&viewInfo->viewParms);
    gfxCmdBufSourceState.viewMode=VIEW_MODE_NONE;
    gfxCmdBufSourceState.viewportIsDirty=true;
    gfxCmdBufSourceState.sceneViewport=viewInfo->sceneViewport;
    if(!isExtraCamera){
        // RB_DrawOcclusionQueries
        const int localClientNum=viewInfo->localClientNum;
        RB_SetIdentity();
        for(OcclusionQuery *query=s_occlusionQueries;query<s_occlusionQueries+40;++query){
            if(query->enabled&&query->localClientNum==localClientNum){
                RB_DrawOcclusionQuerySprite(query);
                if(tess.indexCount!=0)
                    RB_EndTessSurface();
            }
        }
        // RB_DrawSun: the sun's occlusion query placed at the sun, and what it saw last
        if(store_world->sun.hasValidData){
            SunFlareDynamic *sunFlare=&sunFlareArray[viewInfo->localClientNum];
            RB_SetIdentity();
            const GfxWorld *world=store_world;
            OcclusionQuery *query=&s_occlusionQueries[sunFlare->occlusionQueryHandle];
            query->position[0]=world->sun.sunFxPosition[0];
            query->position[1]=world->sun.sunFxPosition[1];
            query->position[2]=world->sun.sunFxPosition[2];
            query->isValidPos=true;
            const bool tessPending=tess.indexCount!=0;
            sunFlare->lastVisibility=s_occlusionQueries[sunFlare->occlusionQueryHandle].lastVisibility;
            const float *forward=gfxCmdBufSourceState.viewParms3D->axis[0];
            sunFlare->lastDot=world->sun.sunFxPosition[1]*forward[1]+world->sun.sunFxPosition[0]*forward[0]
                +world->sun.sunFxPosition[2]*forward[2];
            if(tessPending)
                RB_EndTessSurface();
        }
        RB_DrawCoronas(viewInfo->localClientNum);
    }
    if(viewInfo->sceneComposition.mainSceneMSAA==4){
        Store_SetSceneDepthTarget();
        StoreCmdBufContext ctx=gfxCmdBufContext;
        R_Resolve(&ctx,store_renderTargets[6].image);
    }
    R_ShutdownCmdBufState(&gfxCmdBufState);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    Store_DrawMiscCommandBuffer(data,viewInfo,0x15,R_DrawEmissiveFX,"EMISSIVE_FX",0x12);
    Store_DrawMiscCommandBuffer(data,viewInfo,0x12,R_DrawTransPostFX,"TRANS_POST_FX",0xf);
    R_DrawSuperflare(viewInfo,viewInfo->sceneComposition.mainSceneMSAA,1);
    Store_DrawMiscCommandBuffer(data,viewInfo,0x16,R_DrawViewmodelFX,"VIEWMODEL_FX",0x14);
    Store_DrawMiscCommandBuffer(data,viewInfo,0x18,R_DrawViewModelTrans,"VIEWMODEL_TRANS",0x15);
    R_DrawSuperflare(viewInfo,viewInfo->sceneComposition.mainSceneMSAA,2);
    if(!viewInfo->drawWaypointsPostBloom)
        RB_DrawWaypoints(viewInfo,viewInfo->sceneComposition.mainSceneMSAA);
    if(!viewInfo->drawPostBlur)
        R_DrawPostBlur(viewInfo,viewInfo->sceneComposition.mainSceneMSAA);
    // RB_EndSceneRendering: the frame's fence, then the view set up again for what follows
    EnterCriticalSection(&s_criticalSectionDxDevice);
    GfxCmdBufInput *const input=viewInfo->input;
    GfxBackEndData *const fenceData=backEndData;
    const StoreCmdBufContext context=gfxCmdBufContext;
    fenceData->endFence=DX(fencePool)[DX(nextFence)];
    DX(nextFence)=(DX(nextFence)+1)&7;
    EnterCriticalSection(&s_criticalSectionDxDevice);
    T6_COM_CALL(DX(context),28,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Query *),fenceData->endFence);  // End
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    R_InitCmdBufSourceState(context.source,input,0);
    R_InitCmdBufState(context.state,input->data);
    Store_SetRenderTargetSize(viewInfo->sceneComposition.mainSceneMSAA);
    R_BeginView(&gfxCmdBufSourceState,&viewInfo->sceneDef,&viewInfo->viewParms);
    gfxCmdBufSourceState.viewMode=VIEW_MODE_NONE;
    gfxCmdBufSourceState.viewportIsDirty=true;
    gfxCmdBufSourceState.sceneViewport=viewInfo->sceneViewport;
    {
        StoreCmdBufContext ctx=gfxCmdBufContext;
        R_SetRenderTarget(&ctx,viewInfo->sceneComposition.mainSceneMSAA);
    }
    if(store_developer!=nullptr&&Dvar_GetInt(store_developer)!=0)
        Store_Set3DView(&gfxCmdBufSourceState);
    R_ShutdownCmdBufState(context.state);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    if(!isExtraCamera){
        EnterCriticalSection(&s_criticalSectionDxDevice);
        RB_BloomLDR(viewInfo);
        LeaveCriticalSection(&s_criticalSectionDxDevice);
    }
    if(isRenderingFullScreen==0&&!isExtraCamera)
        viewInfo->sceneViewport=savedViewport;
}
#endif
