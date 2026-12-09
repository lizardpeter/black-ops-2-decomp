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
void R_ReleaseDxResources()
{
    if(DX(backBuffer)!=nullptr){
        IUnknown_Release(DX(backBuffer));
        DX(backBuffer)=nullptr;
    }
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
        if(s_constantBuffers[i]!=nullptr){
            do{
                IUnknown_Release(s_constantBuffers[i]);
                bool retry=alwaysfails!=0;
                s_constantBuffers[i]=nullptr;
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
// 1407203B0  gfx_d3d/r_init.cpp (Xbox 360 client MAP: R_InitHardware 82C5A4B8; the Store inlines R_CreateDevice
// 82C5A260 ahead of it, and RB_InitSceneViewport, RB_SetInitialState and R_FinishAttachingToWindow into it)
// Creates the device for the game's window and everything that needs one: the deferred contexts the worker threads
// record into, the render targets and buffers (R_CreateForInitOrReset), the main command-buffer state.
HRESULT R_CreateDeviceInternal(HWND hwnd,int behaviorFlags,DXGI_SWAP_CHAIN_DESC *swapChainDesc,const GfxWindowParms *wndParms);
void R_SetupSwapChainDesc(DXGI_SWAP_CHAIN_DESC *swapChainDesc,const GfxWindowParms *wndParms);
void R_SetDefaultModeDvar();
void R_InitCmdBufState(GfxCmdBufState *state,const GfxBackEndData *data);
bool R_CreateForInitOrReset();
void store_1407206E0(const GfxWindowParms *wndParms);
void store_140215300();
void store_140217160();
void store_14070C5A0();
void store_14071E6E0();
extern GfxWindowParms store_wndParms;
extern float store_gammaBrightness;
extern const dvar_t *store_r_resolution;
extern const dvar_t *store_r_fontResolution;
extern const dvar_t *store_r_multiGpu;

bool R_InitHardware(const GfxWindowParms *wndParms)
{
    store_wndParms=*wndParms;
    const HWND hwnd=wndParms->hwnd;
    store_depthTextureFormat=0x14;  // DXGI_FORMAT_D32_FLOAT_S8X24_UINT
    DXGI_SWAP_CHAIN_DESC swapChainDesc;
    R_SetupSwapChainDesc(&swapChainDesc,wndParms);
    // behaviorFlags is dead in the Store build: the register is left as R_SetupSwapChainDesc returned it
    if(R_CreateDeviceInternal(hwnd,0,&swapChainDesc,wndParms)<0){
        return false;
    }
    for(int type=0;type<4;++type){
        for(int i=0;i<33;++i){
            do{  // ID3D11Device::CreateDeferredContext (slot 27)
                T6_COM_CALL(DX(device),27,HRESULT(WINAPI *)(ID3D11Device *,unsigned,ID3D11DeviceContext **),0u,&DX(cmdBuf)[type].context[i]);
            }while(alwaysfails);
        }
    }
    if(r_fullscreen!=nullptr&&Dvar_GetInt(r_fullscreen)==2){
        R_SetDefaultModeDvar();
        store_1407206E0(wndParms);
    }
    Dvar_SetIntFromSource(store_r_resolution,wndParms->displayHeight,DVAR_SOURCE_INTERNAL);
    Dvar_SetIntFromSource(store_r_fontResolution,720,DVAR_SOURCE_INTERNAL);
    store_140215300();
    store_140217160();
    DX(gpuCount)=1;
    // r_multiGpu is read and the value dropped: what is left of the multi-GPU set-up (bugs.tsv B0050)
    if(store_r_multiGpu!=nullptr){
        Dvar_GetBool(store_r_multiGpu);
    }
    R_StoreWindowSettings(wndParms);
    // RB_InitSceneViewport
    gfxCmdBufSourceState.sceneViewport.width=vidConfig.displayWidth;
    gfxCmdBufSourceState.sceneViewport.height=vidConfig.displayHeight;
    gfxCmdBufSourceState.sceneViewport.x=0;
    gfxCmdBufSourceState.sceneViewport.y=0;
    if(!R_CreateForInitOrReset()){
        return false;
    }
    // RB_SetInitialState
    EnterCriticalSection(&s_criticalSectionDxDevice);
    memset(&gfxCmdBufInput,0,sizeof(gfxCmdBufInput));
    R_InitCmdBufSourceState(&gfxCmdBufSourceState,&gfxCmdBufInput,0);
    gfxCmdBufState.prim.device=DX(context);
    // ID3D11DeviceContext::IASetPrimitiveTopology (slot 24), D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST
    T6_COM_CALL(DX(context),24,void(WINAPI *)(ID3D11DeviceContext *,unsigned),4u);
    R_InitCmdBufState(&gfxCmdBufState,backEndData);
    gfxCmdBufSourceState.sceneViewport.width=vidConfig.displayWidth;
    gfxCmdBufSourceState.sceneViewport.height=vidConfig.displayHeight;
    gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[2].width;
    gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[2].height;
    gfxCmdBufSourceState.sceneViewport.x=0;
    gfxCmdBufSourceState.sceneViewport.y=0;
    gfxCmdBufSourceState.viewportBehavior=1;
    StoreCmdBufContext context=gfxCmdBufContext;
    R_SetRenderTarget(&context,2);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    if(store_gammaBrightness!=0.9f){
        Dvar_SetFloatFromSource(r_brightness,0.9f,DVAR_SOURCE_INTERNAL);
        store_gammaBrightness=0.9f;
        s_gammaNeedUpdate=true;
    }
    store_14070C5A0();
    store_14071E6E0();
    // R_FinishAttachingToWindow
    DX(windows)[DX(windowCount)].hwnd=wndParms->hwnd;
    DX(windows)[DX(windowCount)].width=wndParms->displayWidth;
    DX(windows)[DX(windowCount)].height=wndParms->displayHeight;
    ++DX(windowCount);
    return true;
}
#endif
