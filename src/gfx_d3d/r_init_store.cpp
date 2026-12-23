// gfx_d3d/r_init.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_init.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"
#include "t6_static.h"
#include <stdio.h>
#include <stdlib.h>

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
    // the windows' swap chains: the only release of dx.swapChain, which R_InitRenderTargets stores in the first
    for(int i=0;i<DX(windowCount);++i){
        do{
            IUnknown_Release(DX(windows)[i].swapChain);
            bool retry=alwaysfails!=0;
            DX(windows)[i].swapChain=nullptr;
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
    R_SetModeDvar(DX(adapterFullscreenWidth),DX(adapterFullscreenHeight),external);  // does nothing when not listed (B0130)
}

// 14071F580  gfx_d3d/r_init.cpp (not in the server; name made up): qsort's order for display modes, by width, then
// height, then the refresh rate's numerator (differences of the unsigned fields, as int)
int R_CompareModes(const void *a, const void *b)
{
    const DXGI_MODE_DESC *modeA=static_cast<const DXGI_MODE_DESC *>(a);
    const DXGI_MODE_DESC *modeB=static_cast<const DXGI_MODE_DESC *>(b);
    if(modeA->Width!=modeB->Width)
        return static_cast<int>(modeA->Width-modeB->Width);
    if(modeA->Height!=modeB->Height)
        return static_cast<int>(modeA->Height-modeB->Height);
    return static_cast<int>(modeA->RefreshRate.Numerator-modeB->RefreshRate.Numerator);
}

extern "C" const IID IID_IDXGIFactory1;
extern "C" int __cdecl NvAPI_Initialize();
extern "C" int __cdecl NvAPI_D3D11_CreateDevice(IDXGIAdapter1 *adapter,D3D_DRIVER_TYPE driverType,void *software,
                                                UINT flags,const D3D_FEATURE_LEVEL *featureLevels,UINT featureLevelCount,
                                                UINT sdkVersion,ID3D11Device **device,D3D_FEATURE_LEVEL *featureLevel,
                                                ID3D11DeviceContext **immediateContext,int *supportedLevel);
extern "C" const dvar_t *store_r_monitorCount;                     // 1427E7008
T6_STATIC const D3D_FEATURE_LEVEL s_featureLevels[3] T6_AT("","s_featureLevels")
    T6_INIT(={D3D_FEATURE_LEVEL_11_0,D3D_FEATURE_LEVEL_10_1,D3D_FEATURE_LEVEL_10_0});
const dvar_t *_Dvar_RegisterEnum(const char *dvarName,const char **valueList,int defaultIndex,unsigned int flags);
// 14071E350 (Xbox 360 client: R_FatalInitError(const char *), r_init.obj). The Store's shows a fixed, localized error
// box (14049B350) and never reads the message, so link-time code generation dropped the parameter: callers still
// format it with va, and pass nothing.
[[noreturn]] void R_FatalInitError();

[[noreturn]] static void R_NoValidResolutions()
{
    va("No valid resolutions of %i x %i or above found",800,600);  // the message R_FatalInitError no longer takes
    R_FatalInitError();
}

// The r_mode strings of a list of unique modes: "%ix%i" each, at *text (moved past them), a null after the last.
// Returns the default: the first mode, moved on while it is smaller than 640 x 480 (every listed mode is 800 x 600
// or more, so it stays).
static int R_BuildModeNames(const int (*modes)[2],int modeCount,const char **names,char **text)
{
    int defaultMode=0;
    int i=0;
    for(;i<modeCount;++i){
        names[i]=*text;
        *text+=sprintf(*text,"%ix%i",modes[i][0],modes[i][1])+1;
        if(modes[defaultMode][0]<640||modes[defaultMode][1]<480)
            defaultMode=i;
    }
    names[i]=nullptr;
    return defaultMode;
}

// The unique sizes of 800 x 600 or more among an output's modes, added to the list (B0126: unbounded)
static void R_AddUniqueModes(unsigned int monitor,int (*modes)[2],int *modeCount)
{
    for(unsigned int i=0;i<DX(displayModeCount)[monitor];++i){
        const int width=static_cast<int>(DX(displayModes)[monitor][i].Width);
        const int height=static_cast<int>(DX(displayModes)[monitor][i].Height);
        int j=0;
        while(j<*modeCount&&!(modes[j][0]==width&&modes[j][1]==height))
            ++j;
        if(j==*modeCount&&width>=800&&height>=600){
            modes[*modeCount][0]=width;
            modes[*modeCount][1]=height;
            ++*modeCount;
        }
    }
}

// 14071F5A0  gfx_d3d/r_init.cpp (Xbox 360 client MAP: R_PreCreateWindow 8325C998, there returning bool)
// Before the window exists: the desktop size, then the first DXGI adapter that makes a Direct3D 11 device (through NVAPI on
// NVIDIA's) at feature level 10_0 or above and has an output; the device and its context are kept in dx for
// R_CreateDeviceInternal (which releases them and makes its own). Each output's display modes (R8G8B8A8, scaling
// included, at most 512) go to dx.displayModes, sorted; the unique sizes of 800 x 600 or more across all outputs
// become r_mode's values, and each output's own become r_mode1, r_mode2, ... (flag 0x4000); r_monitorCount is set
// to the number of outputs. In a remote session, where DXGI has no modes, the desktop's current mode stands in.
// No such mode at all is a fatal error.
// B0126: the unique sizes go into a 512-entry list on the stack and r_mode's 513-entry table, unchecked.
// B0127: each output's mode buffer is never freed, nor the device and context of an NVIDIA adapter NVAPI turns down.
// B0128: without a DXGI factory it returns at once, with r_mode never registered.
// B0129: only the first 512 modes DXGI lists are kept, before sorting: a monitor with many sizes and rates loses its
// largest sizes, the native one included.
// B0130: r_mode's default is the first, smallest size (800 x 600 on most monitors), and R_ValidateModeDvar moves it to
// the desktop's size only when that size is listed.
void R_PreCreateWindow()
{
    DX(adapterFullscreenWidth)=GetSystemMetrics(SM_CXSCREEN);
    DX(adapterFullscreenHeight)=GetSystemMetrics(SM_CYSCREEN);
    IDXGIFactory1 *factory;
    if(CreateDXGIFactory1(&IID_IDXGIFactory1,reinterpret_cast<void **>(&factory))<0)
        return;
    // The adapter's description, then the unique modes (the same stack)
    union {
        DXGI_ADAPTER_DESC adapterDesc;
        int modes[512][2];
    } local;
    IDXGIAdapter1 *adapter;
    for(int adapterIndex=0;IDXGIFactory1_EnumAdapters1(factory,adapterIndex,&adapter)>=0;++adapterIndex){
        IDXGIAdapter_GetDesc(adapter,&local.adapterDesc);
        ID3D11Device *device;
        ID3D11DeviceContext *context;
        D3D_FEATURE_LEVEL featureLevel;
        if(local.adapterDesc.VendorId==0x10DE){
            if(!DX(nvInitialized))
                DX(nvInitialized)=NvAPI_Initialize()==0;
            int supportedLevel;
            if(NvAPI_D3D11_CreateDevice(adapter,D3D_DRIVER_TYPE_UNKNOWN,nullptr,0,s_featureLevels,3,D3D11_SDK_VERSION,
                                        &device,&featureLevel,&context,&supportedLevel)!=0||supportedLevel<1){
                IUnknown_Release(adapter);
                continue;
            }
        }else if(D3D11CreateDevice(adapter,D3D_DRIVER_TYPE_UNKNOWN,nullptr,0,s_featureLevels,3,D3D11_SDK_VERSION,
                                   &device,&featureLevel,&context)<0){
            IUnknown_Release(adapter);
            continue;
        }
        if(featureLevel<D3D_FEATURE_LEVEL_10_0){
            IUnknown_Release(device);
            IUnknown_Release(context);
            IUnknown_Release(adapter);
            continue;
        }
        for(DX(monitorCount)=0;DX(monitorCount)<8;++DX(monitorCount)){
            IDXGIOutput *output=nullptr;
            if(IDXGIAdapter_EnumOutputs(adapter,DX(monitorCount),&output)<0)
                break;
            DXGI_OUTPUT_DESC outputDesc;
            IDXGIOutput_GetDesc(output,&outputDesc);
            UINT modeCount=512;
            DXGI_MODE_DESC *modes=new DXGI_MODE_DESC[512];
            HRESULT hr=IDXGIOutput_GetDisplayModeList(output,DXGI_FORMAT_R8G8B8A8_UNORM,DXGI_ENUM_MODES_SCALING,&modeCount,modes);
            if(hr==DXGI_ERROR_NOT_FOUND){
                modeCount=0;
                DX(displayModeCount)[DX(monitorCount)]=0;
            }else{
                if(hr==DXGI_ERROR_NOT_CURRENTLY_AVAILABLE){
                    DEVMODEA devMode;
                    if(GetSystemMetrics(SM_REMOTESESSION)){
                        devMode.dmSize=sizeof(devMode);
                        if(EnumDisplaySettingsA(nullptr,ENUM_CURRENT_SETTINGS,&devMode)){
                            hr=0;  // S_OK
                            modeCount=1;
                            modes[0].Width=devMode.dmPelsWidth;
                            modes[0].Height=devMode.dmPelsHeight;
                            modes[0].Format=DXGI_FORMAT_R8G8B8A8_UNORM;
                            modes[0].RefreshRate.Numerator=60;
                            modes[0].RefreshRate.Denominator=1;
                            modes[0].ScanlineOrdering=1;  // progressive
                            modes[0].Scaling=1;           // centered
                        }
                    }
                }else if(hr==DXGI_ERROR_MORE_DATA){
                    if(IDXGIOutput_GetDisplayModeList(output,DXGI_FORMAT_R8G8B8A8_UNORM,DXGI_ENUM_MODES_SCALING,&modeCount,nullptr)<0)
                        goto noModes;
                    delete[] modes;
                    modes=new DXGI_MODE_DESC[modeCount];
                    hr=IDXGIOutput_GetDisplayModeList(output,DXGI_FORMAT_R8G8B8A8_UNORM,DXGI_ENUM_MODES_SCALING,&modeCount,modes);
                    if(hr<0){
                    noModes:
                        modeCount=0;
                        DX(displayModeCount)[DX(monitorCount)]=0;
                        goto release;
                    }
                }
                DX(displayModeCount)[DX(monitorCount)]=0;
                if(hr>=0){
                    // B0129: the first 512 of DXGI's list (smallest sizes first, each rate and scaling), before the sort
                    for(UINT i=0;i<modeCount;++i){
                        if(DX(displayModeCount)[DX(monitorCount)]>=512)
                            break;
                        DX(displayModes)[DX(monitorCount)][DX(displayModeCount)[DX(monitorCount)]]=modes[i];
                        ++DX(displayModeCount)[DX(monitorCount)];
                    }
                }
            }
        release:
            IUnknown_Release(output);
        }
        IUnknown_Release(adapter);
        if(DX(monitorCount)!=0){
            DX(vendorId)=local.adapterDesc.VendorId;
            DX(device)=device;
            DX(context)=context;
            DX(adapterIndex)=adapterIndex;
            break;
        }
        IUnknown_Release(device);
        IUnknown_Release(context);
    }
    if(factory)
        IUnknown_Release(factory);

    // r_mode: the unique sizes of every output
    int modeCount=0;
    for(unsigned int monitor=0;monitor<DX(monitorCount);++monitor){
        qsort(DX(displayModes)[monitor],DX(displayModeCount)[monitor],sizeof(DXGI_MODE_DESC),R_CompareModes);
        R_AddUniqueModes(monitor,local.modes,&modeCount);
    }
    if(modeCount==0)
        R_NoValidResolutions();
    char *text=DX(modeText);
    const int defaultMode=R_BuildModeNames(local.modes,modeCount,DX(resolutionNameTable),&text);
    const dvar_t *existing=Dvar_FindMalleableVar("r_mode");
    r_mode=_Dvar_RegisterEnum("r_mode",DX(resolutionNameTable),defaultMode,0x21);
    if(existing==nullptr)
        R_ValidateModeDvar(false);

    // r_mode1 ...: each output's own
    text=DX(monitorModeText);
    for(unsigned int monitor=0;monitor<DX(monitorCount);){
        if(DX(displayModeCount)[monitor]==0)
            R_NoValidResolutions();
        int monitorModes=0;
        R_AddUniqueModes(monitor,local.modes,&monitorModes);
        if(monitorModes==0)
            R_NoValidResolutions();
        const int defaultIndex=R_BuildModeNames(local.modes,monitorModes,DX(monitorResolutionNameTable)[monitor],&text);
        ++monitor;
        char dvarName[32];
        sprintf(dvarName,"r_mode%i",monitor);
        _Dvar_RegisterEnum(dvarName,DX(monitorResolutionNameTable)[monitor-1],defaultIndex,0x4000);
    }
    Dvar_SetIntFromSource(store_r_monitorCount,DX(monitorCount),DVAR_SOURCE_INTERNAL);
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
// (names made up) the loaded world's vertex buffers and their sizes: the one GfxWorld's draw.vd0 and vd1, in the
// asset pool, addressed directly. A null buffer with a size faults here: bugs.tsv B0082
extern int store_worldVertexDataSize0;
extern void *store_worldVb0;
extern int store_worldVertexDataSize1;
extern void *store_worldVb1;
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
    if(store_worldVertexDataSize0!=0){  // no null check on the object: bugs.tsv B0082
        do{
            IUnknown_Release(store_worldVb0);
            bool retry=alwaysfails!=0;
            store_worldVb0=nullptr;
            if(!retry)break;
        }while(true);
    }
    if(store_worldVb1!=nullptr){
        do{
            IUnknown_Release(store_worldVb1);
            bool retry=alwaysfails!=0;
            store_worldVb1=nullptr;
            if(!retry)break;
        }while(true);
    }
    store_world=nullptr;
    __builtin_memset(gfxDrawConsts.outdoorLookupMatrix,0,sizeof(gfxDrawConsts.outdoorLookupMatrix));
    g_worldDraw=nullptr;
    store_worldVertexDataSize0=0;
    store_worldVertexDataSize1=0;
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
