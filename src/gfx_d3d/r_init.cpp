// gfx_d3d/r_init.cpp (CoDMPServer_PC: r_init.obj)
//
// Renderer start-up: the swap chain's description and the device's creation, which only the Store build has (the
// server's renderer has no device code), so the names are this reconstruction's (after Black Ops' R_CreateDevice and
// R_CreateDeviceInternal).
#define T6_SOURCE "gfx_d3d/r_init.cpp"

#include "gfx_d3d/r_dx.h"
#include "universal/dvar.h"
#include "win32/win_local.h"
#include "t6_static.h"

#include <string.h>

#ifdef T6_STORE
extern const dvar_t *r_aaSamples;
extern const dvar_t *r_aaSamplesMax;
extern const dvar_t *r_shaderWarming;
extern const dvar_t *r_txaaSupported;
extern "C" const IID IID_IDXGIFactory1;   // dxguid
extern "C" const IID IID_IDXGIDevice1;
extern "C" const IID IID_IDXGIAdapter1;
// NVIDIA's NVAPI and TXAA libraries, linked in
extern "C" int __cdecl NvAPI_Initialize();
extern "C" int __cdecl NvAPI_D3D11_CreateDeviceAndSwapChain(
	IDXGIAdapter1 *adapter, D3D_DRIVER_TYPE driverType, void *software, UINT flags,
	const D3D_FEATURE_LEVEL *featureLevels, UINT featureLevelCount, UINT sdkVersion,
	const DXGI_SWAP_CHAIN_DESC *swapChainDesc, IDXGISwapChain **swapChain, ID3D11Device **device,
	D3D_FEATURE_LEVEL *featureLevel, ID3D11DeviceContext **immediateContext, int *supportedLevel);
extern "C" int __cdecl NvAPI_Stereo_CreateHandleFromIUnknown(void *device, void **stereoHandle);
extern "C" int __cdecl NvAPI_Stereo_IsActivated(void *stereoHandle, unsigned char *isStereoOn);
extern "C" int __cdecl TxaaOpenDX(TxaaCtxDX *ctx, ID3D11Device *device, ID3D11DeviceContext *context);
void R_SetFullscreenOutput();  // 140720E00 (name made up): fullscreen on r_monitor's output

// 14071E360 (Store only; name made up)
// The multisampling the renderer uses for its own targets, from r_aaSamples (16 asks for 4 samples at quality 16),
// and the swap chain to create: the window's size, R8G8B8A8, one sample, two buffers, windowed (exclusive
// fullscreen is entered afterwards), DXGI_SWAP_EFFECT_DISCARD (the blt model), allowing mode switches.
void R_SetupSwapChainDesc(DXGI_SWAP_CHAIN_DESC *swapChainDesc, const GfxWindowParms *wndParms)
{
	DX(multiSampleType) = Dvar_GetInt(r_aaSamples);
	DX(multiSampleQuality) = 0;
	if (DX(multiSampleType) == 16)
	{
		DX(multiSampleType) = 4;
		DX(multiSampleQuality) = 16;
	}
	memset(swapChainDesc, 0, sizeof(*swapChainDesc));
	swapChainDesc->BufferDesc.Width = wndParms->displayWidth;
	swapChainDesc->BufferDesc.Height = wndParms->displayHeight;
	swapChainDesc->BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	swapChainDesc->SampleDesc.Count = 1;
	swapChainDesc->BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	swapChainDesc->BufferCount = 2;
	swapChainDesc->OutputWindow = wndParms->hwnd;
	swapChainDesc->Windowed = TRUE;
	swapChainDesc->Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
}

T6_STATIC const D3D_FEATURE_LEVEL s_featureLevels[3] T6_AT("", "s_featureLevels")
	T6_INIT(= {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0});
// The four constant buffers bound to both the vertex and the pixel stage (bytes)
T6_STATIC const UINT s_constBufferSizes[4] T6_AT("", "s_constBufferSizes") T6_INIT(= {2448, 1040, 512, 192});

// 14071FEA0 (Store only; name made up)
// Creates the device, its immediate context and the swap chain from swapChainDesc for hwnd: through NVAPI on an
// NVIDIA adapter (which also opens stereo and TXAA), else D3D11CreateDeviceAndSwapChain, on the default adapter with
// feature level 11_0 down to 10_0. Then: DXGI may not handle Alt+Enter or the window's changes, the native resolution
// is read from the swap chain's output, exclusive fullscreen is entered when wndParms asks (the window minimized if
// it did not take), and the four constant buffers are created and bound. Returns the HRESULT of getting the DXGI
// factory back from the device (whether the device was created is not checked).
//
// behaviorFlags (Black Ops' D3D9 parameter) is not used; the caller leaves it unset. Its slot doubles as
// NvAPI_Stereo_IsActivated's output, which is read back whether the call succeeded or not.
HRESULT R_CreateDeviceInternal(HWND hwnd, int behaviorFlags, DXGI_SWAP_CHAIN_DESC *swapChainDesc,
                               const GfxWindowParms *wndParms)
{
	swapChainDesc->OutputWindow = hwnd;
	if (DX(vendorId) == 0x1002)  // AMD; dead: overwritten from r_shaderWarming just below
		DX(needsShaderWarming) = true;
	r_shaderWarming = _Dvar_RegisterBool("r_shaderWarming", DX(vendorId) == 0x1002, 0, "");
	DX(needsShaderWarming) = Dvar_GetBool(r_shaderWarming);
	DX(adapterFullscreenWidth) = GetSystemMetrics(SM_CXSCREEN);
	DX(adapterFullscreenHeight) = GetSystemMetrics(SM_CYSCREEN);
	IUnknown_Release(DX(device));
	IUnknown_Release(DX(context));

	IDXGIFactory1 *factory;
	HRESULT hr = CreateDXGIFactory1(&IID_IDXGIFactory1, (void **)&factory);
	if (hr < 0)
		return hr;
	IDXGIAdapter1 *adapter;
	hr = IDXGIFactory1_EnumAdapters1(factory, DX(adapterIndex), &adapter);
	if (hr < 0)
		return hr;
	IUnknown_Release(factory);

	D3D_FEATURE_LEVEL featureLevel;
	if (DX(vendorId) == 0x10DE)  // NVIDIA
	{
		if (!DX(nvInitialized))
			DX(nvInitialized) = NvAPI_Initialize() == 0;
		int supportedLevel;
		if (NvAPI_D3D11_CreateDeviceAndSwapChain(0, D3D_DRIVER_TYPE_HARDWARE, 0, 0, s_featureLevels, 3,
		                                         D3D11_SDK_VERSION, swapChainDesc, &DX(swapChain), &DX(device),
		                                         &featureLevel, &DX(context), &supportedLevel) != 0
		    || supportedLevel < 1)
			return -1;
		if (NvAPI_Stereo_CreateHandleFromIUnknown(DX(device), &DX(nvStereoHandle)) == 0)
		{
			NvAPI_Stereo_IsActivated(DX(nvStereoHandle), (unsigned char *)&behaviorFlags);
			DX(nvStereoActivated) = *(unsigned char *)&behaviorFlags != 0;
		}
		else
		{
			DX(nvStereoActivated) = false;
		}
		UINT qualityLevels;
		ID3D11Device_CheckMultisampleQualityLevels(DX(device), swapChainDesc->BufferDesc.Format, 4, &qualityLevels);
		if (qualityLevels > 16)
			Dvar_SetInt(r_aaSamplesMax, 16);
		if (TxaaOpenDX(&DX(txaaCtx), DX(device), DX(context)) == 0)
			Dvar_SetBool(r_txaaSupported, true);
	}
	else
	{
		D3D11CreateDeviceAndSwapChain(0, D3D_DRIVER_TYPE_HARDWARE, 0, 0, s_featureLevels, 3, D3D11_SDK_VERSION,
		                              swapChainDesc, &DX(swapChain), &DX(device), &featureLevel, &DX(context));
	}

	IDXGIDevice1 *dxgiDevice;
	IUnknown_QueryInterface(DX(device), &IID_IDXGIDevice1, (void **)&dxgiDevice);
	IDXGIObject_GetParent(dxgiDevice, &IID_IDXGIAdapter1, (void **)&adapter);
	hr = IDXGIObject_GetParent(adapter, &IID_IDXGIFactory1, (void **)&factory);
	IDXGIFactory1_MakeWindowAssociation(factory, hwnd,
	                                    DXGI_MWA_NO_WINDOW_CHANGES | DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_PRINT_SCREEN);
	IUnknown_Release(factory);
	IUnknown_Release(adapter);
	IUnknown_Release(dxgiDevice);

	bool nativeIsValid = false;
	bool haveMonitor = false;
	if (DX(swapChain))
	{
		IDXGIOutput *output;
		IDXGISwapChain_GetContainingOutput(DX(swapChain), &output);
		DXGI_OUTPUT_DESC outputDesc;
		IDXGIOutput_GetDesc(output, &outputDesc);
		IUnknown_Release(output);
		MONITORINFO monitorInfo;
		monitorInfo.cbSize = sizeof(monitorInfo);
		if (GetMonitorInfoA(outputDesc.Monitor, &monitorInfo))
		{
			DX(adapterNativeWidth) = monitorInfo.rcMonitor.right - monitorInfo.rcMonitor.left;
			DX(adapterNativeHeight) = monitorInfo.rcMonitor.bottom - monitorInfo.rcMonitor.top;
			nativeIsValid = true;
			haveMonitor = true;
		}
	}
	if (!haveMonitor)
	{
		DX(adapterNativeWidth) = GetSystemMetrics(SM_CXSCREEN);
		DX(adapterNativeHeight) = GetSystemMetrics(SM_CYSCREEN);
		nativeIsValid = DX(adapterNativeWidth) > 0 && DX(adapterNativeHeight) > 0;
	}
	DX(adapterNativeIsValid) = nativeIsValid;

	if (wndParms->fullscreen)
		R_SetFullscreenOutput();
	BOOL fullscreen;
	IDXGISwapChain_GetFullscreenState(DX(swapChain), &fullscreen, 0);
	if (!fullscreen && wndParms->fullscreen)
		ShowWindow(wndParms->hwnd, SW_MINIMIZE);

	D3D11_BUFFER_DESC bufferDesc;
	bufferDesc.Usage = D3D11_USAGE_DYNAMIC;
	bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	bufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	bufferDesc.MiscFlags = 0;
	bufferDesc.StructureByteStride = 0;
	for (int i = 0; i < 4; i++)
	{
		bufferDesc.ByteWidth = s_constBufferSizes[i];
		ID3D11Device_CreateBuffer(DX(device), &bufferDesc, 0, &DX(constBuffer)[i]);
	}
	ID3D11DeviceContext_VSSetConstantBuffers(DX(context), 0, 4, DX(constBuffer));
	ID3D11DeviceContext_PSSetConstantBuffers(DX(context), 0, 4, DX(constBuffer));
	return hr;
}

// The rest of the Store's device set-up reads the renderer's shared state (gfx_d3d/r_store_local.h); it is here, not
// in r_init_store.cpp, because it needs the swap chain's description type.
#include "gfx_d3d/r_store_local.h"
// r_store_local.h maps Com_sprintf to the CRT's _snprintf for the functions whose Store code calls that; the ones
// below call the game's own (140471EC0).
#undef Com_sprintf

// 14071EA30  gfx_d3d/r_init.cpp (Xbox 360 client MAP: R_CreateForInitOrReset 82C5A138, with RB_StreamInit / R_StreamInit,
// R_InitModelLightingImage, R_CreateDynamicBuffers, RB_AllocOcclusionQueries and RB_AllocSunSpriteQueries inlined)
// Everything created once a device exists: the render targets, the streaming scratch images, the model-lighting
// image and its staging textures, the dynamic vertex and index buffers, the fences, and the occlusion queries.
GfxImage *Image_AllocProg(int index,unsigned char category,unsigned char semantic);
extern "C" void Store_ImageSetup(GfxImage *image,int width,int height,int depth,unsigned flags,unsigned format,void *data);
void R_InitDynamicVertexBufferState(GfxVertexBufferState *state,int bytes);
void R_InitRenderTargets();
void RB_InitOcclusionQueries();
void R_CreateParticleCloudBuffer();
unsigned short RB_AllocOcclusionQuery(int localClientNum,const float *position,bool isWorldPos,float depthBias);
void RB_ResetCoronas();
extern GfxIndexBufferState store_dynamicIndexBufferPool[2];
extern const dvar_t *store_r_loadForRenderer;

bool R_CreateForInitOrReset()
{
    R_InitRenderTargets();
    RB_InitOcclusionQueries();
    // RB_StreamInit: an image that doesn't register is dereferenced (bugs.tsv B0057)
    for(int i=0;i<32;++i){
        char name[64];
        Com_sprintf(name,sizeof(name),"%s%d","streaming_temp_image_",i);
        GfxImage *const image=Image_Register(name,0);
        s_tempRenderTargets[i].image=image;
        image->streaming=3;
        s_tempRenderTargets[i].pad=-1;
        s_tempRenderTargets[i].inUse=0;
    }
    if(!g_allocateMinimalResources){
        R_InitRenderBuffers();
        // R_InitModelLightingImage: the image, and two staging copies the lighting is written into
        modelLightGlob.image=Image_AllocProg(0x19,4,1);
        Store_ImageSetup(modelLightGlob.image,0x200,static_cast<int>(modelLightGlob.imageHeight),4,10,0x1c,nullptr);
        D3D11_TEXTURE3D_DESC desc;
        desc.Width=0x200;
        desc.Height=modelLightGlob.imageHeight;
        desc.Depth=4;
        desc.MipLevels=1;
        desc.Format=0x1c;  // DXGI_FORMAT_R8G8B8A8_UNORM
        desc.Usage=3;      // D3D11_USAGE_STAGING
        desc.BindFlags=0;
        desc.CPUAccessFlags=0x10000;  // D3D11_CPU_ACCESS_WRITE
        desc.MiscFlags=0;
        for(int i=0;i<2;++i){
            do{  // ID3D11Device::CreateTexture3D (slot 6); the result is not checked (bugs.tsv B0058)
                T6_COM_CALL(DX(device),6,HRESULT(WINAPI *)(ID3D11Device *,const D3D11_TEXTURE3D_DESC *,const void *,void **),
                            &desc,nullptr,&modelLightGlob.stagingImages[i]);
            }while(alwaysfails);
        }
        modelLightGlob.currentImage=0;
    }
    // R_CreateDynamicBuffers
    for(int i=0;i<2;++i){
        R_InitDynamicVertexBufferState(&store_dynamicVertexBufferPool[i],0x1400000);
    }
    for(int i=0;i<2;++i){
        store_dynamicIndexBufferPool[i].used=0;
        store_dynamicIndexBufferPool[i].total=0xC000;
        if(store_r_loadForRenderer!=nullptr&&Dvar_GetBool(store_r_loadForRenderer)){
            D3D11_BUFFER_DESC bufferDesc;
            bufferDesc.ByteWidth=0x18000;
            bufferDesc.Usage=2;           // D3D11_USAGE_DYNAMIC
            bufferDesc.BindFlags=2;       // D3D11_BIND_INDEX_BUFFER
            bufferDesc.CPUAccessFlags=0x10000;
            bufferDesc.MiscFlags=0;
            bufferDesc.StructureByteStride=0;
            do{  // result not checked (bugs.tsv B0058)
                ID3D11Device_CreateBuffer(DX(device),&bufferDesc,nullptr,&store_dynamicIndexBufferPool[i].buffer);
            }while(alwaysfails);
        }
    }
    if(!g_allocateMinimalResources){
        R_CreateParticleCloudBuffer();
    }
    // the fences: event queries (ID3D11Device::CreateQuery, slot 24)
    typedef HRESULT(WINAPI *CreateQueryFn)(ID3D11Device *,const D3D11_QUERY_DESC *,ID3D11Query **);
    DX(nextFence)=0;
    {
        D3D11_QUERY_DESC queryDesc={0,0};
        if(T6_COM_CALL(DX(device),24,CreateQueryFn,&queryDesc,&DX(flushGpuQuery))<0){
            return false;
        }
    }
    for(unsigned i=0;i<8;++i){
        D3D11_QUERY_DESC queryDesc={0,0};
        if(T6_COM_CALL(DX(device),24,CreateQueryFn,&queryDesc,&DX(fencePool)[i])<0){
            return false;
        }
    }
    // RB_AllocOcclusionQueries: a query that can't be created is left null
    EnterCriticalSection(&s_criticalSectionOcclusionQuery);
    for(int i=0;i<40;++i){
        for(int j=0;j<2;++j){
            D3D11_QUERY_DESC queryDesc={1,0};
            ID3D11Query *query;
            const HRESULT hr=T6_COM_CALL(DX(device),24,CreateQueryFn,&queryDesc,&query);
            s_occlusionQueries[i].query[j]=hr<0?nullptr:query;
            s_occlusionQueries[i].issued[j]=false;
        }
    }
    LeaveCriticalSection(&s_criticalSectionOcclusionQuery);
    if(!g_allocateMinimalResources){
        // RB_AllocSunSpriteQueries; the position argument is dead in the Store build (the register is not set)
        for(unsigned view=0;view<gfxCfg.maxClientViews;++view){
            sunFlareArray[view].occlusionQueryHandle=RB_AllocOcclusionQuery(static_cast<int>(view),nullptr,false,0.0f);
        }
        for(unsigned view=0;view<gfxCfg.maxClientViews;++view){
            for(int i=0;i<16;++i){
                RB_AllocSunFlareQueries(&coronaState[view].active[i]);
            }
            for(int i=0;i<16;++i){
                RB_AllocSunFlareQueries(&coronaState[view].pending[i]);
            }
        }
        RB_ResetCoronas();
        for(int i=0;i<4;++i){
            D3D11_QUERY_DESC queryDesc={1,0};
            ID3D11Query *query;
            const HRESULT hr=T6_COM_CALL(DX(device),24,CreateQueryFn,&queryDesc,&query);
            store_pixelCountQueries[i]=hr<0?nullptr:query;
        }
    }
    return true;
}

// 1407203B0  gfx_d3d/r_init.cpp (Xbox 360 client MAP: R_InitHardware 82C5A4B8; the Store inlines R_CreateDevice
// 82C5A260 ahead of it, and RB_InitSceneViewport, RB_SetInitialState and R_FinishAttachingToWindow into it)
// Creates the device for the game's window and everything that needs one: the deferred contexts the worker threads
// record into, the render targets and buffers (R_CreateForInitOrReset), the main command-buffer state.
void R_SetDefaultModeDvar();
void R_InitCmdBufState(GfxCmdBufState *state,const GfxBackEndData *data);
void R_UpdateWindowStyle(const GfxWindowParms *wndParms);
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
        R_UpdateWindowStyle(wndParms);
    }
    Dvar_SetIntFromSource(store_r_resolution,wndParms->displayHeight,DVAR_SOURCE_INTERNAL);
    Dvar_SetIntFromSource(store_r_fontResolution,720,DVAR_SOURCE_INTERNAL);
    store_140215300();
    store_140217160();
    DX(gpuCount)=1;
    // r_multiGpu is read and the value dropped: what is left of the multi-GPU set-up (bugs.tsv B0054)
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

// 1407206E0  gfx_d3d/r_init.cpp (name made up; Store only)
// The window's frame and place for the mode r_fullscreen asks for: a caption and system menu around a client area of
// the display size when windowed, no frame otherwise, at the corner of the screen for exclusive fullscreen (1) and at
// the parms' position for a borderless window (2).
void R_UpdateWindowStyle(const GfxWindowParms *wndParms)
{
    const int mode=r_fullscreen!=nullptr?Dvar_GetInt(r_fullscreen):0;
    const UINT flags=0x64;  // SWP_NOZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW
    if(mode==0){
        const DWORD style=0xC80000;  // WS_CAPTION | WS_SYSMENU
        RECT rect;
        rect.right=wndParms->displayWidth;
        rect.bottom=wndParms->displayHeight;
        rect.left=0;
        rect.top=0;
        AdjustWindowRectEx(&rect,style,FALSE,0);
        SetWindowLongA(wndParms->hwnd,-16,static_cast<LONG>(style));  // GWL_STYLE
        SetWindowPos(wndParms->hwnd,nullptr,wndParms->x,wndParms->y,rect.right-rect.left,rect.bottom-rect.top,flags);
        return;
    }
    SetWindowLongA(wndParms->hwnd,-16,0);
    if(mode==1){
        SetWindowPos(wndParms->hwnd,nullptr,0,0,wndParms->displayWidth,wndParms->displayHeight,flags);
    }else{
        SetWindowPos(wndParms->hwnd,nullptr,wndParms->x,wndParms->y,wndParms->displayWidth,wndParms->displayHeight,flags);
    }
}

// 140721060  gfx_d3d/r_init.cpp (name made up; the render thread's frame 140736950 ends with it)
// Applies the video settings a vid_restart left latched (r_fullscreen, r_aaSamples, r_mode, r_monitor), on the
// thread that owns the swap chain: leaves or enters fullscreen, moves to another monitor, resizes the target, and
// flags the back buffers for resizing. dx.resolutionCallback is told when it is done.
void R_SetWndParms(GfxWindowParms *wndParms);
extern const dvar_t *store_r_previousFullscreen;

// r_fullscreen's value, 0 without the dvar (the getter is inlined with its null check everywhere here)
static int R_FullscreenMode()
{
    return r_fullscreen!=nullptr?Dvar_GetInt(r_fullscreen):0;
}

// Out of exclusive fullscreen, and the window's frame put back for the mode the dvars now ask for. The window's own
// size messages are ignored meanwhile.
static void R_LeaveFullscreen()
{
    GfxWindowParms wndParms;
    DX(ignoreResize)=true;
    R_SetWndParms(&wndParms);
    wndParms.hwnd=DX(windows)[0].hwnd;
    // IDXGISwapChain::SetFullscreenState (slot 10); the result is not looked at (bugs.tsv B0060)
    T6_COM_CALL(DX(swapChain),10,HRESULT(WINAPI *)(IDXGISwapChain *,BOOL,IDXGIOutput *),FALSE,static_cast<IDXGIOutput *>(nullptr));
    R_UpdateWindowStyle(&wndParms);
    DX(ignoreResize)=false;
}

void R_CheckAndApplyVidRestart()
{
    if(!DX(vidRestart)){
        return;
    }
    bool fullscreenChanged=false,modeChanged=false,aaChanged=false,monitorChanged;
    if(!Dvar_ValuesEqual(static_cast<dvarType_t>(r_fullscreen->type),r_fullscreen->current,r_fullscreen->latched)){
        if(R_FullscreenMode()!=0){
            Dvar_SetIntFromSource(store_r_previousFullscreen,R_FullscreenMode(),DVAR_SOURCE_INTERNAL);
        }
        Dvar_SetVariant(const_cast<dvar_t *>(r_fullscreen),r_fullscreen->latched,DVAR_SOURCE_INTERNAL);
        fullscreenChanged=true;
        if(R_FullscreenMode()==2){
            // borderless: out of exclusive fullscreen first, and the mode becomes the monitor's own
            modeChanged=true;
            R_LeaveFullscreen();
            R_SetDefaultModeDvar();
        }
    }
    if(!Dvar_ValuesEqual(static_cast<dvarType_t>(r_aaSamples->type),r_aaSamples->current,r_aaSamples->latched)){
        Dvar_SetVariant(const_cast<dvar_t *>(r_aaSamples),r_aaSamples->latched,DVAR_SOURCE_INTERNAL);
        aaChanged=true;
    }
    if(!Dvar_ValuesEqual(static_cast<dvarType_t>(r_mode->type),r_mode->current,r_mode->latched)){
        Dvar_SetVariant(const_cast<dvar_t *>(r_mode),r_mode->latched,DVAR_SOURCE_INTERNAL);
        modeChanged=true;
    }
    GfxWindowParms wndParms;
    DXGI_SWAP_CHAIN_DESC swapChainDesc;
    if(!Dvar_ValuesEqual(static_cast<dvarType_t>(r_monitor->type),r_monitor->current,r_monitor->latched)){
        Dvar_SetVariant(const_cast<dvar_t *>(r_monitor),r_monitor->latched,DVAR_SOURCE_INTERNAL);
        monitorChanged=true;
        R_SetWndParms(&wndParms);
        wndParms.hwnd=DX(windows)[0].hwnd;
        R_SetupSwapChainDesc(&swapChainDesc,&wndParms);
        if(R_FullscreenMode()==1){
            // exclusive fullscreen moves to the other monitor: out, a second's wait (bugs.tsv B0061), the window
            // moved there, and in again on r_monitor's output. Nothing else that changed is applied this time
            // except the antialiasing flag (bugs.tsv B0062).
            R_LeaveFullscreen();
            Sleep(1000);
            if(aaChanged){
                DX(needResizeBuffers)=true;
            }
            R_UpdateWindowStyle(&wndParms);
            // IDXGISwapChain::ResizeTarget (slot 14)
            T6_COM_CALL(DX(swapChain),14,HRESULT(WINAPI *)(IDXGISwapChain *,const DXGI_MODE_DESC *),&swapChainDesc.BufferDesc);
            R_SetFullscreenOutput();
            T6_COM_CALL(DX(swapChain),14,HRESULT(WINAPI *)(IDXGISwapChain *,const DXGI_MODE_DESC *),&swapChainDesc.BufferDesc);
            if(DX(resolutionCallback)!=nullptr){
                DX(resolutionCallback)(false);
            }
            DX(vidRestart)=false;
            return;
        }
    }else{
        R_SetWndParms(&wndParms);
        wndParms.hwnd=DX(windows)[0].hwnd;
        R_SetupSwapChainDesc(&swapChainDesc,&wndParms);
        monitorChanged=false;
    }
    if(aaChanged){
        DX(needResizeBuffers)=true;
    }
    if(modeChanged){
        T6_COM_CALL(DX(swapChain),14,HRESULT(WINAPI *)(IDXGISwapChain *,const DXGI_MODE_DESC *),&swapChainDesc.BufferDesc);
    }
    if(fullscreenChanged){
        if(R_FullscreenMode()==1){
            R_SetFullscreenOutput();
        }else{
            R_LeaveFullscreen();
            DX(needResizeBuffers)=true;
        }
        R_UpdateWindowStyle(&wndParms);
        if(!modeChanged){
            R_StoreWindowSettings(&wndParms);
            DX(needResizeBuffers)=true;
            if(DX(resolutionCallback)!=nullptr){
                DX(resolutionCallback)(true);
            }
        }
        // again with no refresh rate, as DXGI asks after a fullscreen switch
        swapChainDesc.BufferDesc.RefreshRate.Numerator=0;
        swapChainDesc.BufferDesc.RefreshRate.Denominator=0;
        T6_COM_CALL(DX(swapChain),14,HRESULT(WINAPI *)(IDXGISwapChain *,const DXGI_MODE_DESC *),&swapChainDesc.BufferDesc);
    }else if(monitorChanged){
        R_UpdateWindowStyle(&wndParms);
    }
    if(DX(resolutionCallback)!=nullptr){
        DX(resolutionCallback)(false);
    }
    DX(vidRestart)=false;
}
#endif
