// gfx_d3d/r_init.cpp, enhanced, Direct3D (P0113; Store MP and ZM): the device's objects made, checked and given back.
//
// The faithful functions (src/gfx_d3d/r_init.cpp, r_init_store.cpp) with:
// - B0123: the model lighting's staging volumes and the dynamic index buffers released (the meshes' index buffers are
//   in r_rendercmds_store.cpp);
// - B0055, B0057, B0058: a deferred context, streaming image, staging volume or index buffer that can't be made stops
//   the renderer's start, as the objects next to them do, instead of leaving a null for a later frame;
// - B0056: a restart of the renderer keeps the brightness;
// - B0082, B0083: the shutdown checks what it releases, and forgets what it frees.
// The Vulkan renderer's are in enhanced/gfx_vk/r_init.cpp.
#if defined(T6_STORE) && !defined(T6_EXPLICIT)
#define T6_SOURCE "gfx_d3d/r_init.cpp"

#include "enhanced/hdr.h"
#include "gfx_d3d/r_dx.h"
#include "qcommon/qcommon.h"
#include "universal/dvar.h"
#include "win32/win_local.h"
#include "t6_static.h"

#include <stdlib.h>
#include <string.h>

#include "gfx_d3d/r_store_local.h"
#undef Com_sprintf  // the game's own (140471EC0)

[[noreturn]] void R_FatalInitError();
void R_SetupSwapChainDesc(DXGI_SWAP_CHAIN_DESC *swapChainDesc, const GfxWindowParms *wndParms);
HRESULT R_CreateDeviceInternal(HWND hwnd, int behaviorFlags, DXGI_SWAP_CHAIN_DESC *swapChainDesc, const GfxWindowParms *wndParms);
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

// src: Store MP 14071EA30, ZM 14071C5E0
bool R_CreateForInitOrReset()
{
    R_InitRenderTargets();
    RB_InitOcclusionQueries();
    // RB_StreamInit
    for(int i=0;i<32;++i){
        char name[64];
        Com_sprintf(name,sizeof(name),"%s%d","streaming_temp_image_",i);
        GfxImage *const image=Image_Register(name,0);
        if(image==nullptr){  // B0057
            Com_Printf(8,"^1The image %s is missing\n",name);
            R_FatalInitError();
        }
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
            // ID3D11Device::CreateTexture3D (slot 6); B0058: a failure fails the device's creation, as a fence's does
            if(T6_COM_CALL(DX(device),6,HRESULT(WINAPI *)(ID3D11Device *,const D3D11_TEXTURE3D_DESC *,const void *,void **),
                           &desc,nullptr,&modelLightGlob.stagingImages[i])<0){
                modelLightGlob.stagingImages[i]=nullptr;
                return false;
            }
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
            if(ID3D11Device_CreateBuffer(DX(device),&bufferDesc,nullptr,&store_dynamicIndexBufferPool[i].buffer)<0){  // B0058
                store_dynamicIndexBufferPool[i].buffer=nullptr;
                return false;
            }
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

void R_SetDefaultModeDvar();
void R_InitCmdBufState(GfxCmdBufState *state,const GfxBackEndData *data);
void R_UpdateWindowStyle(const GfxWindowParms *wndParms);
void store_140215300();
void store_140217160();
void R_InitScene();
void store_14071E6E0();
extern GfxWindowParms store_wndParms;
extern float store_gammaBrightness;
extern const dvar_t *store_r_resolution;
extern const dvar_t *store_r_fontResolution;
extern const dvar_t *store_r_multiGpu;

// src: Store MP 1407203B0, ZM 14071DF60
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
            // ID3D11Device::CreateDeferredContext (slot 27); B0055: without one of them there is no renderer
            if(T6_COM_CALL(DX(device),27,HRESULT(WINAPI *)(ID3D11Device *,unsigned,ID3D11DeviceContext **),0u,&DX(cmdBuf)[type].context[i])<0){
                DX(cmdBuf)[type].context[i]=nullptr;
                return false;
            }
        }
    }
    if(r_fullscreen!=nullptr&&Dvar_GetInt(r_fullscreen)==2){
        R_SetDefaultModeDvar();
        R_UpdateWindowStyle(wndParms);
    }else if(r_fullscreen==nullptr||Dvar_GetInt(r_fullscreen)==0){
        R_UpdateWindowStyle(wndParms);  // P0119: the window's minimise button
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
    // B0056: 0.9 only when no brightness was set yet; a restart keeps the player's
    if(store_gammaBrightness==0.0f){
        store_gammaBrightness=0.9f;
    }
    Dvar_SetFloatFromSource(r_brightness,store_gammaBrightness,DVAR_SOURCE_INTERNAL);
    s_gammaNeedUpdate=true;
    R_InitScene();
    store_14071E6E0();
    // R_FinishAttachingToWindow
    DX(windows)[DX(windowCount)].hwnd=wndParms->hwnd;
    DX(windows)[DX(windowCount)].width=wndParms->displayWidth;
    DX(windows)[DX(windowCount)].height=wndParms->displayHeight;
    ++DX(windowCount);
    return true;
}

void R_FreeRenderBuffers();

// src: Store MP 14071EE90, ZM 14071CA40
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
    if(g_hdr){  // P0194
        Hdr_ReleaseFrame();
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
    // B0123: the model lighting's staging volumes and the dynamic index buffers, which the original left
    for(int i=0;i<2;++i){
        if(modelLightGlob.stagingImages[i]!=nullptr){
            IUnknown_Release(modelLightGlob.stagingImages[i]);
            modelLightGlob.stagingImages[i]=nullptr;
        }
        if(store_dynamicIndexBufferPool[i].buffer!=nullptr){
            IUnknown_Release(store_dynamicIndexBufferPool[i].buffer);
            store_dynamicIndexBufferPool[i].buffer=nullptr;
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
// asset pool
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

// src: Store MP 140721860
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
    if(store_worldVertexDataSize0!=0&&store_worldVb0!=nullptr){  // B0082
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
    if(store_shutdownDestroyWindow!=0){  // B0083: what is freed is forgotten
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
            modelLightGlob.pixelFreeBits[i]=nullptr;
        }
        VirtualFree(modelLightGlob.lightingOrigins,0,0x8000u);
        modelLightGlob.lightingOrigins=nullptr;
        VirtualFree(modelLightGlob.lightingInfo,0,0x8000u);
        modelLightGlob.lightingInfo=nullptr;
        for(int i=0;i<2;++i){
            if(s_backEndData[i].commands!=nullptr){
                VirtualFree(*reinterpret_cast<void **>(s_backEndData[i].commands),0,0x8000u);  // its first field
                *reinterpret_cast<void **>(s_backEndData[i].commands)=nullptr;
            }
        }
        for(int i=0;i<7;++i){
            VirtualFree(store_1427E6A50[i],0,0x8000u);
            store_1427E6A50[i]=nullptr;
        }
        VirtualFree(store_1427E6A88,0,0x8000u);
        store_1427E6A88=nullptr;
        VirtualFree(store_1427E6A90,0,0x8000u);
        store_1427E6A90=nullptr;
        for(unsigned int i=0;i<gfxCfg.maxClientViews;++i){
            VirtualFree(store_14266ADE0[i],0,0x8000u);
            store_14266ADE0[i]=nullptr;
            VirtualFree(store_1427E6A98[i],0,0x8000u);
            store_1427E6A98[i]=nullptr;
        }
    }
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    R_UnregisterCmds();
}
#endif
