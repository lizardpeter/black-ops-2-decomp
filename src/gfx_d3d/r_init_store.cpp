// gfx_d3d/r_init.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_init.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 140720F70  gfx_d3d/r_init.cpp (not in the server under this name; file inferred: with the server's R_SetVidRestart (r_init.cpp:3481))
void R_CheckVidRestartDvars()
{
    if(!Dvar_ValuesEqual(static_cast<dvarType_t>(r_mode->type),r_mode->current,r_mode->latched)||
       !Dvar_ValuesEqual(static_cast<dvarType_t>(r_fullscreen->type),r_fullscreen->current,r_fullscreen->latched)||
       !Dvar_ValuesEqual(static_cast<dvarType_t>(r_aaSamples->type),r_aaSamples->current,r_aaSamples->latched)||
       !Dvar_ValuesEqual(static_cast<dvarType_t>(r_monitor->type),r_monitor->current,r_monitor->latched)){
        if(s_hiResShot.active==0){
            if(!store_disableVidRestart){
                DX(vidRestart)=true;
            }
        }
    }
}

// 14071E440  gfx_d3d/r_init.cpp (not in the server under this name; file inferred: device and window set-up)
void R_StoreWindowSettings(const GfxWindowParms *wndParms)
{
    vidConfig.sceneWidth=wndParms->sceneWidth;
    vidConfig.sceneHeight=wndParms->sceneHeight;
    vidConfig.displayFrequency=wndParms->hz;
    vidConfig.displayWidth=wndParms->displayWidth;
    vidConfig.displayHeight=wndParms->displayHeight;
    vidConfig.isFullscreen=wndParms->fullscreen;
    int aspectMode=Dvar_GetInt(r_aspectRatio);
    float aspect=vidConfig.aspectRatioWindow;
    if(aspectMode==0){
        int w=wndParms->displayWidth;
        int h=wndParms->displayHeight;
        if(wndParms->fullscreen&&DX(adapterNativeIsValid)){
            w=DX(adapterNativeWidth);
            h=DX(adapterNativeHeight);
        }
        int ratioClass=Store_FloorToInt((static_cast<float>(h)*16.0f)/static_cast<float>(w)+0.5f);
        if(ratioClass==10){
            aspect=1.6f;
        }else if(ratioClass<10){
            aspect=1.7777778f;
        }else{
            aspect=1.3333334f;
        }
        vidConfig.aspectRatioWindow=aspect;
    }else if(aspectMode==1){
        aspect=1.3333334f;
        vidConfig.aspectRatioWindow=aspect;
    }else if(aspectMode==2){
        aspect=1.6f;
        vidConfig.aspectRatioWindow=aspect;
    }else if(aspectMode==3){
        aspect=1.7777778f;
        vidConfig.aspectRatioWindow=aspect;
    }
    vidConfig.isWideScreen=1;
    vidConfig.isHiDef=(static_cast<unsigned int>(wndParms->displayWidth*wndParms->displayHeight)>=0x75300u)?1:0;
    if(aspect==1.3333334f){
        vidConfig.isWideScreen=0;
    }
    Dvar_SetFloatFromSource(r_aspectRatioWindow,aspect,DVAR_SOURCE_INTERNAL);
    bool wide=(vidConfig.aspectRatioWindow!=1.3333334f);
    Dvar_SetBoolFromSource(com_wideScreen,wide,DVAR_SOURCE_INTERNAL);
    vidConfig.isToolMode=false;
    vidConfig.aspectRatioScenePixel=(static_cast<float>(static_cast<int>(vidConfig.sceneHeight))*vidConfig.aspectRatioWindow)/static_cast<float>(static_cast<int>(vidConfig.sceneWidth));
    if(vidConfig.isFullscreen==0){
        vidConfig.aspectRatioDisplayPixel=1.0f;
    }else{
        vidConfig.aspectRatioDisplayPixel=(static_cast<float>(static_cast<int>(vidConfig.displayHeight))*vidConfig.aspectRatioWindow)/static_cast<float>(static_cast<int>(vidConfig.displayWidth));
    }
}

// 14071EE90  gfx_d3d/r_init.cpp (not in the server under this name; file inferred: device and window set-up)
// The dynamic index buffers and the model lighting's staging volumes are never released (bugs.tsv B0123).
void R_ReleaseDxResources()
{
    if(DX(backBuffer)!=nullptr){
        IUnknown_Release(DX(backBuffer));
        DX(backBuffer)=nullptr;
    }
    // the back buffer's view, which R_InitRenderTargets stored here without a reference (bugs.tsv B0122)
    for(int i=0;i<DX(windowCount);++i){
        do{
            IUnknown_Release(DX(windows)[i].view);
            bool retry=alwaysfails!=0;
            DX(windows)[i].view=nullptr;
            if(!retry)break;
        }while(true);
    }
    R_ShutdownRenderTargets();
    if(modelLightGlob.image!=nullptr){
        Image_Release(modelLightGlob.image);
        modelLightGlob.image=nullptr;
    }
    for(int i=0;i<2;++i){
        if(store_dynamicVertexBufferPool[i].buffer!=nullptr){
            do{
                IUnknown_Release(store_dynamicVertexBufferPool[i].buffer);
                bool retry=alwaysfails!=0;
                store_dynamicVertexBufferPool[i].buffer=nullptr;
                if(!retry)break;
            }while(true);
        }
    }
    if(store_particleCloudVertexBuffer!=nullptr){
        do{
            IUnknown_Release(store_particleCloudVertexBuffer);
        }while(alwaysfails!=0);
        store_particleCloudVertexBuffer=nullptr;
    }
    if(store_particleCloudIndexBuffer!=nullptr){
        do{
            IUnknown_Release(store_particleCloudIndexBuffer);
        }while(alwaysfails!=0);
        store_particleCloudIndexBuffer=nullptr;
    }
    if(!g_allocateMinimalResources){
        R_FreeRenderBuffers();
    }
    if(DX(flushGpuQuery)!=nullptr){
        do{
            IUnknown_Release(DX(flushGpuQuery));
            bool retry=alwaysfails!=0;
            DX(flushGpuQuery)=nullptr;
            if(!retry)break;
        }while(true);
    }
    for(int i=0;i<8;++i){
        if(DX(fencePool)[i]!=nullptr){
            do{
                IUnknown_Release(DX(fencePool)[i]);
                bool retry=alwaysfails!=0;
                DX(fencePool)[i]=nullptr;
                if(!retry)break;
            }while(true);
        }
    }
    for(int i=0;i<4;++i){
        unsigned short handle=sunFlareArray[i].occlusionQueryHandle;
        if(handle!=0xFFFFu){
            EnterCriticalSection(&s_criticalSectionOcclusionQuery);
            s_occlusionQueries[handle].enabled=false;
            LeaveCriticalSection(&s_criticalSectionOcclusionQuery);
            sunFlareArray[i].occlusionQueryHandle=0xFFFFu;
        }
    }
    for(unsigned int client=0;client<gfxCfg.maxClientViews;++client){
        for(int i=0;i<16;++i){
            RB_FreeSunFlareQueries(&coronaState[client].active[i]);
        }
        for(int i=0;i<16;++i){
            RB_FreeSunFlareQueries(&coronaState[client].pending[i]);
        }
    }
    EnterCriticalSection(&s_criticalSectionOcclusionQuery);
    for(int i=0;i<40;++i){
        for(int j=0;j<2;++j){
            if(s_occlusionQueries[i].query[j]!=nullptr){
                do{
                    IUnknown_Release(s_occlusionQueries[i].query[j]);
                    bool retry=alwaysfails!=0;
                    s_occlusionQueries[i].query[j]=nullptr;
                    if(!retry)break;
                }while(true);
            }
        }
    }
    LeaveCriticalSection(&s_criticalSectionOcclusionQuery);
    for(int i=0;i<4;++i){
        if(store_pixelCountQueries[i]!=nullptr){
            do{
                IUnknown_Release(store_pixelCountQueries[i]);
                bool retry=alwaysfails!=0;
                store_pixelCountQueries[i]=nullptr;
                if(!retry)break;
            }while(true);
        }
    }
}

// 14071F190  gfx_d3d/r_init.cpp (not in the server under this name; file inferred: device and window set-up)
void R_GetMonitorDimensions(int *x,int *y,int *width,int *height)
{
    int monitorIdx=Dvar_GetInt(r_monitor);
    if(DX(device)==nullptr){
        *x=0;
        *y=0;
        *width=GetSystemMetrics(0);
        *height=GetSystemMetrics(1);
        return;
    }
    IDXGIDevice1 *dxgiDevice=nullptr;
    IDXGIAdapter1 *adapter=nullptr;
    IDXGIOutput *output=nullptr;
    T6_COM_CALL(DX(device),0,HRESULT(WINAPI *)(ID3D11Device *,const IID *,void **),&IID_IDXGIDevice1,reinterpret_cast<void **>(&dxgiDevice));
    T6_COM_CALL(dxgiDevice,6,HRESULT(WINAPI *)(IDXGIDevice1 *,const IID *,void **),&IID_IDXGIAdapter1,reinterpret_cast<void **>(&adapter));
    unsigned int outIdx=(monitorIdx-1>=0)?static_cast<unsigned int>(monitorIdx-1):0u;
    T6_COM_CALL(adapter,7,HRESULT(WINAPI *)(IDXGIAdapter1 *,unsigned int,IDXGIOutput **),outIdx,&output);
    if(output!=nullptr){
        DXGI_OUTPUT_DESC desc{};
        T6_COM_CALL(output,7,HRESULT(WINAPI *)(IDXGIOutput *,DXGI_OUTPUT_DESC *),&desc);
        IUnknown_Release(output);
        MONITORINFO mi{};
        mi.cbSize=sizeof(MONITORINFO);
        GetMonitorInfoA(desc.Monitor,&mi);
        *x=mi.rcMonitor.left;
        *y=mi.rcMonitor.top;
        *width=mi.rcMonitor.right-mi.rcMonitor.left;
        *height=mi.rcMonitor.bottom-mi.rcMonitor.top;
    }else{
        Dvar_SetIntFromSource(r_currentMonitor,0,DVAR_SOURCE_INTERNAL);
        *x=0;
        *y=0;
        *width=DX(adapterFullscreenWidth);
        *height=DX(adapterFullscreenHeight);
    }
    IUnknown_Release(adapter);
    IUnknown_Release(dxgiDevice);
}

// 14071F330  gfx_d3d/r_init.cpp (not in the server under this name; file inferred: device and window set-up)
void R_SetModeDvar(int width,int height,bool external)
{
    char modeStr[64];
    Com_sprintf(modeStr,sizeof(modeStr),"%ix%i",width,height);
    for(int i=0;DX(resolutionNameTable)[i]!=nullptr;++i){
        if(strcmp(modeStr,DX(resolutionNameTable)[i])==0){
            Dvar_SetIntFromSource(r_mode,i,external?DVAR_SOURCE_EXTERNAL:DVAR_SOURCE_INTERNAL);
            return;
        }
    }
}

// 14071F3E0  gfx_d3d/r_init.cpp (not in the server under this name; file inferred: device and window set-up)
void R_SetDefaultModeDvar()
{
    int x=0,y=0,w=0,h=0;
    R_GetMonitorDimensions(&x,&y,&w,&h);
    char modeStr[64];
    Com_sprintf(modeStr,sizeof(modeStr),"%ix%i",w,h);
    for(int i=0;DX(resolutionNameTable)[i]!=nullptr;++i){
        if(strcmp(modeStr,DX(resolutionNameTable)[i])==0){
            Dvar_SetIntFromSource(r_mode,i,DVAR_SOURCE_INTERNAL);
            return;
        }
    }
}

// 14071F490  gfx_d3d/r_init.cpp (not in the server under this name; file inferred: device and window set-up)
void R_ValidateModeDvar(bool external)
{
    const char *defStr="";
    if(r_defaultMode!=nullptr){
        if(r_defaultMode->type==DVAR_TYPE_ENUM){
            if(r_defaultMode->domain.enumeration.stringCount!=0){
                defStr=r_defaultMode->domain.enumeration.strings[r_defaultMode->current.integer];
            }
        }else{
            defStr=r_defaultMode->current.string;
        }
    }
    for(int i=0;DX(resolutionNameTable)[i]!=nullptr;++i){
        if(strcmp(defStr,DX(resolutionNameTable)[i])==0){
            Dvar_SetIntFromSource(r_mode,i,external?DVAR_SOURCE_EXTERNAL:DVAR_SOURCE_INTERNAL);
            return;
        }
    }
    R_SetModeDvar(DX(adapterFullscreenWidth),DX(adapterFullscreenHeight),external);
}

// 140720E00  gfx_d3d/r_init.cpp (not in the server under this name; file inferred: device and window set-up)
void R_SetFullscreenOutput()
{
    int monitorIdx=Dvar_GetInt(r_monitor);
    IDXGIDevice1 *dxgiDevice=nullptr;
    IDXGIAdapter1 *adapter=nullptr;
    IDXGIOutput *output=nullptr;
    T6_COM_CALL(DX(device),0,HRESULT(WINAPI *)(ID3D11Device *,const IID *,void **),&IID_IDXGIDevice1,reinterpret_cast<void **>(&dxgiDevice));
    T6_COM_CALL(dxgiDevice,6,HRESULT(WINAPI *)(IDXGIDevice1 *,const IID *,void **),&IID_IDXGIAdapter1,reinterpret_cast<void **>(&adapter));
    if(monitorIdx!=0){
        T6_COM_CALL(adapter,7,HRESULT(WINAPI *)(IDXGIAdapter1 *,unsigned int,IDXGIOutput **),static_cast<unsigned int>(monitorIdx-1),&output);
    }
    T6_COM_CALL(DX(swapChain),10,HRESULT(WINAPI *)(IDXGISwapChain *,BOOL,IDXGIOutput *),1,output);
    if(output==nullptr){
        IDXGIOutput *containingOutput=nullptr;
        T6_COM_CALL(DX(swapChain),15,HRESULT(WINAPI *)(IDXGISwapChain *,IDXGIOutput **),&containingOutput);
        monitorIdx=0;
        HRESULT hr=T6_COM_CALL(adapter,7,HRESULT(WINAPI *)(IDXGIAdapter1 *,unsigned int,IDXGIOutput **),0u,&output);
        while(hr!=static_cast<HRESULT>(0x887A0002u)){
            ++monitorIdx;
            if(output==containingOutput){
                break;
            }
            IUnknown_Release(output);
            hr=T6_COM_CALL(adapter,7,HRESULT(WINAPI *)(IDXGIAdapter1 *,unsigned int,IDXGIOutput **),static_cast<unsigned int>(monitorIdx),&output);
        }
        IUnknown_Release(containingOutput);
    }
    Dvar_SetIntFromSource(r_currentMonitor,monitorIdx,DVAR_SOURCE_INTERNAL);
    if(output!=nullptr){
        IUnknown_Release(output);
    }
    IUnknown_Release(adapter);
    IUnknown_Release(dxgiDevice);
    RB_SetGammaRamp();
}

// 1407777C0  gfx_d3d/r_init.cpp (not in the server under this name; file inferred: device and window set-up)
unsigned int R_GetDirectDrawAvailableVidMem(GUID *guid)
{
    void *dd=nullptr;
    if(DirectDrawCreateEx(guid,&dd,&IID_IDirectDraw7,nullptr)<0){
        return 0;
    }
    unsigned int caps[4]={0x10000000u,0u,0u,0u};
    unsigned int totalMem=0;
    unsigned int freeMem=0;
    HRESULT hr=T6_COM_CALL(dd,23,HRESULT(WINAPI *)(void *,const unsigned int *,unsigned int *,unsigned int *),caps,&totalMem,&freeMem);
    IUnknown_Release(dd);
    return (hr<0)?0u:totalMem;
}

// 140777870  gfx_d3d/r_init.cpp (not in the server under this name; file inferred: device and window set-up)
unsigned int R_GetDirectDrawTotalVidMem(GUID *guid)
{
    void *dd=nullptr;
    if(DirectDrawCreateEx(guid,&dd,&IID_IDirectDraw7,nullptr)<0){
        return 0;
    }
    HWND desktop=GetDesktopWindow();
    HWND hwnd=CreateWindowExA(0,"static","dummy",0,0,0,1,1,desktop,nullptr,nullptr,nullptr);
    if(hwnd==nullptr){
        IUnknown_Release(dd);
        return 0;
    }
    if(T6_COM_CALL(dd,20,HRESULT(WINAPI *)(void *,HWND,unsigned int),hwnd,0x11u)<0){
        DestroyWindow(hwnd);
        IUnknown_Release(dd);
        return 0;
    }
    unsigned int caps[4]={0x4000u,0u,0u,0u};
    unsigned int totalMem=0;
    unsigned int freeMem=0;
    HRESULT hr=T6_COM_CALL(dd,23,HRESULT(WINAPI *)(void *,const unsigned int *,unsigned int *,unsigned int *),caps,&totalMem,&freeMem);
    DestroyWindow(hwnd);
    IUnknown_Release(dd);
    return (hr<0)?0u:totalMem;
}

void R_SyncRenderThread();                         // 14071B7F0
void R_UnregisterCmds();                           // 14076BCD0
void store_140216140();                            // (name made up) called before the device's resources go
void store_140727FA0(int,bool);                    // (names made up) the stream threads' shutdown: 1443C552D and
void store_140728410(bool);                        // the critical sections at 1441FBAB0 / 1441FBB00
int NvAPI_Stereo_DestroyHandle(void *stereoHandle);  // 14007C3B0
void TxaaCloseDX(TxaaCtxDX *ctx);                  // 140002210
extern HANDLE store_144070008;
extern const dvar_t *r_txaaSupported;
extern bool store_rendererInitialized;             // 1427E7511 (name made up): set at the end of R_Init's device set-up
extern int store_shutdownDestroyWindow;            // 1443C97DC (name made up): R_Shutdown's argument (1401AEDA0)
extern int store_rendererRegistered;               // 1443E5E90 (name made up)
extern int store_142C3EA08;                        // (names made up) two objects released here, the first while
extern void *store_142C3EA18;                     // 142C3EA08 is non-zero
extern int store_142C3EA20;
extern void *store_142C3EA30;
extern void *store_142C402E0;
extern void *store_142C3E760;
extern bool store_streamThreadsStarted;            // 1443C552D (name made up)
extern int store_14283DFC0;
extern void *store_14283DFD8;
extern CinematicTextureSet store_cinematicTextures;  // 142C64738 (name made up)
extern void *store_1427E6A50[7];                   // (names made up) VirtualAlloc'd in the device set-up (14071E6E0)
extern void *store_1427E6A88;
extern void *store_1427E6A90;
extern void *store_14266ADE0[];                    // two per client view (gfxCfg.maxClientViews)
extern void *store_1427E6A98[];

// 140721860  gfx_d3d/r_init.cpp (Xbox 360 client MAP: R_ShutdownInternal 82C59998)
// The renderer's shutdown, run on the render thread when R_Shutdown (1401AEDA0) sets its event. The streams' sources
// cleared, the model lighting reset, the world forgotten; with destroyWindow (R_Shutdown's argument) also the stream
// threads, the device's resources, the windows, the state objects, NVIDIA's stereo and TXAA contexts, the device and
// the renderer's VirtualAlloc'd buffers. R_UnregisterCmds last, as on the Xbox 360.
void R_ShutdownInternal()
{
    if(!store_rendererInitialized){
        return;
    }
    R_SyncRenderThread();
    EnterCriticalSection(&s_criticalSectionDxDevice);
    store_rendererInitialized=false;
    ResetEvent(store_144070008);
    r_glob.startedRenderThread=false;
    if(DX(device)!=nullptr){
        R_ClearAllStreamSources(&gfxCmdBufState.prim);
    }
    store_rendererRegistered=0;
    if(store_world!=nullptr){
        R_ResetModelLighting();
    }
    if(store_142C3EA08!=0){  // no null check on the object: bugs.tsv B0082
        do{
            IUnknown_Release(store_142C3EA18);
            bool retry=alwaysfails!=0;
            store_142C3EA18=nullptr;
            if(!retry)break;
        }while(true);
    }
    if(store_142C3EA30!=nullptr){
        do{
            IUnknown_Release(store_142C3EA30);
            bool retry=alwaysfails!=0;
            store_142C3EA30=nullptr;
            if(!retry)break;
        }while(true);
    }
    store_world=nullptr;
    __builtin_memset(gfxDrawConsts.outdoorLookupMatrix,0,sizeof(gfxDrawConsts.outdoorLookupMatrix));
    g_worldDraw=nullptr;
    store_142C3EA08=0;
    store_142C3EA20=0;
    store_142C402E0=nullptr;
    R_ResetModelLighting();
    store_world=nullptr;
    store_142C3E760=nullptr;
    if(store_shutdownDestroyWindow!=0){  // (the freed buffers keep their pointers: bugs.tsv B0083)
        if(store_streamThreadsStarted){
            store_streamThreadsStarted=false;
            store_140727FA0(0,true);
            store_14283DFC0=0;
            store_140728410(true);
            BinkMoviePlayer::R_Cinematic_ReleaseImages(&store_cinematicTextures);
            free(store_14283DFD8);
            store_14283DFD8=nullptr;
        }
        store_140216140();
        R_ReleaseDxResources();
        while(DX(windowCount)!=0){
            --DX(windowCount);
            if(IsWindow(DX(windows)[DX(windowCount)].hwnd)){
                DestroyWindow(DX(windows)[DX(windowCount)].hwnd);
            }
            DX(windows)[DX(windowCount)].hwnd=nullptr;
        }
        Store_ReleaseStateObjects();
        if(DX(device)!=nullptr){
            NvAPI_Stereo_DestroyHandle(DX(nvStereoHandle));
            DX(nvStereoHandle)=nullptr;
            if(r_txaaSupported!=nullptr&&Dvar_GetBool(r_txaaSupported)){
                TxaaCloseDX(&DX(txaaCtx));
            }
            IUnknown_Release(DX(device));
            DX(device)=nullptr;
        }
        for(int i=0;i<4;++i){
            VirtualFree(modelLightGlob.pixelFreeBits[i],0,0x8000u);
        }
        VirtualFree(modelLightGlob.lightingOrigins,0,0x8000u);
        VirtualFree(modelLightGlob.lightingInfo,0,0x8000u);
        for(int i=0;i<2;++i){
            if(s_backEndData[i].commands!=nullptr){
                VirtualFree(*reinterpret_cast<void **>(s_backEndData[i].commands),0,0x8000u);  // its first field
            }
        }
        for(int i=0;i<7;++i){
            VirtualFree(store_1427E6A50[i],0,0x8000u);
        }
        VirtualFree(store_1427E6A88,0,0x8000u);
        VirtualFree(store_1427E6A90,0,0x8000u);
        for(unsigned int i=0;i<gfxCfg.maxClientViews;++i){
            VirtualFree(store_14266ADE0[i],0,0x8000u);
            VirtualFree(store_1427E6A98[i],0,0x8000u);
        }
    }
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    R_UnregisterCmds();
}
#endif
