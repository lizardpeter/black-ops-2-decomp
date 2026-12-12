// enhanced/gfx_vk/rb_draw3d.cpp: gfx_d3d/rb_draw3d.cpp's view drawing for the Vulkan renderer: the faithful functions
// (src/gfx_d3d/rb_draw3d_store.cpp) with the workers' command lists executed as the renderer's (vk_pass.h
// ExecuteCommandList), the frame's fence an event query and the sonar target's clears the renderer's.
#define T6_SOURCE "gfx_d3d/rb_draw3d.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "gfx_d3d/r_store_local.h"
#define T6_GFX_ENGINE_HELPERS
#include "enhanced/gfx_vk/engine_objects.h"

// 140717D30, Vulkan.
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
    gfxvk::PassState *pass=gfxvk::RendererPass(gfxvk::g_renderer,gfxCmdBufState.prim.device);
    unsigned char rtId=gfxCmdBufState.renderTargetId;
    if(store_renderTargets[rtId].colorView!=nullptr){
        static const float colorBlackBlank[4]={0.0f,0.0f,0.0f,0.0f};
        if(pass!=nullptr)
            gfxvk::ClearColor(pass,gfxvk::TargetOf(store_renderTargets[rtId].colorView),colorBlackBlank);
        rtId=gfxCmdBufState.renderTargetId;
    }
    if(pass!=nullptr)
        gfxvk::ClearDepthStencil(pass,gfxvk::TargetOf(store_renderTargets[rtId].depthView),3u,0.0f,0);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    if(viewInfo->drawList[6].drawSurfCount!=0){
        GfxWorkerData *workerData=const_cast<GfxWorkerData *>(&data->workerData[viewInfo->viewInfoIndex]);
        if(workerData->cmdBufValid[6]!=0){
            Sys_AssistAndWaitWorkerCmdInternal(&workerData->cmdBufBatchGroup[6]);
            EnterCriticalSection(&s_criticalSectionDxDevice);
            Vk_ExecuteAndReleaseDeferredCmdList(workerData->cmdBuf[6].commandList);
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

// 140717F80, Vulkan.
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
            Vk_ExecuteAndReleaseDeferredCmdList(workerData->cmdBuf[idx].commandList);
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

// 140718110, Vulkan.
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
        Vk_ExecuteAndReleaseDeferredCmdList(workerData->cmdBuf[cmdBufType].commandList);
    }else{
        EnterCriticalSection(&s_criticalSectionDxDevice);
        GfxCmdBuf cmdBuf{};
        cmdBuf.device=DX(context);
        drawFunction(viewInfo,&cmdBuf);
    }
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
        Vk_ExecuteAndReleaseDeferredCmdList(workerData->cmdBuf[cmdBufType].commandList);
    }else{
        EnterCriticalSection(&s_criticalSectionDxDevice);
        GfxCmdBuf cmdBuf;
        cmdBuf.device=DX(context);
        drawFunction(viewInfo,&cmdBuf);
    }
    LeaveCriticalSection(&s_criticalSectionDxDevice);
}

// 140718370, Vulkan.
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
                    Vk_ExecuteAndReleaseDeferredCmdList(workerData->cmdBuf[cmdBufType].commandList);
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
                Vk_ExecuteAndReleaseDeferredCmdList(recorded.commandList);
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
            Vk_ExecuteAndReleaseDeferredCmdList(workerData->cmdBuf[0x20].commandList);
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
    Vk_EndEventQuery(fenceData->endFence);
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
