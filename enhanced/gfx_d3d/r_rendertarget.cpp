// Enhanced gfx_d3d/r_rendertarget.cpp (Direct3D; the Vulkan renderer's is enhanced/gfx_vk/r_rendertarget.cpp):
// R_InitRenderTargets stops at a device call that fails, with what failed and its HRESULT, where the original went on
// with a null or stale pointer and faulted later somewhere else (P0047, B0073). The frame can't be drawn without
// these targets, so the stop is the renderer's fatal start-up error (R_FatalInitError).
// It also makes a target of its own for the bloom (P0124, B0205; include/enhanced/render_targets.h).
#define T6_SOURCE "gfx_d3d/r_rendertarget.cpp"
#if defined(T6_STORE) && !defined(T6_EXPLICIT)
#include "gfx_d3d/r_store_local.h"
#include "gfx_d3d/r_extra_cam_targets.h"
#include "gfx_d3d/r_image_create.h"
#include "enhanced/render_targets.h"
#include "enhanced/hdr.h"

[[noreturn]] void R_FatalInitError();  // 14071E350
void Com_Printf(int channel, const char *fmt, ...);

// A device call's result: failed, or succeeded with no object, stops the renderer with the step named. The
// HRESULT is taken before the call's object is read: as arguments of one call, the x64 ABI's right-to-left order
// would read the object first.
static void R_TargetCheck(HRESULT hr, const void *made, const char *what)
{
    if(hr>=0 && made!=nullptr)
        return;
    Com_Printf(8, "^1Couldn't create %s (HRESULT %08X)\n", what, static_cast<unsigned int>(hr>=0 ? 0x80004002u : hr));
    R_FatalInitError();
}

// src: Store MP 140752200, ZM 14074FD40 R_AllocateTempRenderTarget. Enhanced (P0137, B0231): a scratch image's texture is
// released only when this made it. The images (streaming_temp_image_0 to 31) are in no zone, so each starts as a copy
// of the default image, texture pointer included and without a reference of its own. The original released that
// texture for the first thumbnail loaded, which freed it under the default image and everything else that shows it.
static ID3D11ShaderResourceView *s_tempTargetTextures[32];  // what each slot's image was given here

GfxImage *R_AllocateTempRenderTarget(unsigned short width,unsigned short height,const void *initialData)
{
    int slot=-1;
    for(int i=0;i<32;++i){
        if(s_tempRenderTargets[i].inUse==0){
            slot=i;
            break;
        }
    }
    if(slot<0){
        return nullptr;
    }
    s_tempRenderTargets[slot].inUse=2;
    GfxImage *image=s_tempRenderTargets[slot].image;
    image->width=width;
    image->height=height;
    if(image->texture.basemap!=nullptr && image->texture.basemap==s_tempTargetTextures[slot]){
        IUnknown_Release(image->texture.basemap);
    }
    unsigned int texDesc[11]={
        static_cast<unsigned int>(image->width),
        static_cast<unsigned int>(image->height),
        1u,
        1u,
        28u,
        1u,
        0u,
        0u,
        8u,
        0u,
        0u
    };
    struct SubresourceData {
        const void *pSysMem;
        unsigned int SysMemPitch;
        unsigned int SysMemSlicePitch;
    };
    SubresourceData subData{initialData,static_cast<unsigned int>(width)*4u,0u};
    ID3D11Resource *tex=nullptr;
    do{
        T6_COM_CALL(DX(device),5,HRESULT(WINAPI *)(ID3D11Device *,const unsigned int *,const SubresourceData *,ID3D11Resource **),texDesc,&subData,&tex);
    }while(alwaysfails!=0);
    unsigned int srvDesc[6]={texDesc[4],4u,0u,0xFFFFFFFFu,0u,0u};
    do{
        T6_COM_CALL(DX(device),7,HRESULT(WINAPI *)(ID3D11Device *,ID3D11Resource *,const unsigned int *,ID3D11ShaderResourceView **),tex,srvDesc,&image->texture.basemap);
    }while(alwaysfails!=0);
    IUnknown_Release(tex);
    s_tempTargetTextures[slot]=image->texture.basemap;
    return image;
}

// P0124: the bloom's source, `width` by 720. The bloom does without it (RB_BloomLDR), so a failure here stops nothing.
static void MakeBloomSource(unsigned short width)
{
    static GfxImage image;  // the game's own program images are all in use
    StoreRenderTarget &target=store_renderTargets[BLOOM_SOURCE_TARGET];
    memset(&target,0,sizeof(target));
    if(vidConfig.sceneHeight<=BLOOM_SOURCE_LINES||width==0){
        return;
    }
    memset(&image,0,sizeof(image));
    image.name="$bloom_mip0";
    image.category=5;  // as Image_AllocProg gives the other targets
    Store_ImageSetup(&image,width,BLOOM_SOURCE_LINES,1,0x20003,0xa,nullptr);
    if(image.texture.basemap==nullptr){
        return;
    }
    ID3D11Resource *resource;
    ID3D11View_GetResource(static_cast<ID3D11View *>(static_cast<void *>(image.texture.basemap)),&resource);
    const unsigned int rtvDesc[5]={0xau,4u,0u,0u,0u};  // D3D11_RENDER_TARGET_VIEW_DESC: R16G16B16A16_FLOAT, TEXTURE2D
    const HRESULT hr=T6_COM_CALL(DX(device),9,HRESULT(WINAPI *)(ID3D11Device *,ID3D11Resource *,const unsigned int *,void **),
        resource,rtvDesc,&target.colorView);
    IUnknown_Release(resource);
    if(hr<0||target.colorView==nullptr){
        target.colorView=nullptr;
        Image_Release(&image);
        return;
    }
    target.image=&image;
    target.width=width;
    target.height=BLOOM_SOURCE_LINES;
}

// src: Store MP 140752AA0, ZM 1407505E0 R_InitRenderTargets: the faithful function with its device calls checked
// Every render target the frame uses, in the order the device needs them: the back buffer's view and its depth
// buffer (target 2), the scene and its depth (4, 7, 8 and the entries that share them), the shadow maps (15, 16),
// the post-process chains (9 to 14, 26 to 56) and the UI3D and extra camera targets when they are wanted. With
// g_allocateMinimalResources only the back buffer and the scene target exist.
extern const dvar_t *store_sm_sunQuality;
extern const dvar_t *store_sm_spotQuality;
extern StoreExtraCamSettings store_extraCamSettings;

static void Store_AddRef(void *object)
{
    if(object!=nullptr){
        T6_COM_CALL(object,1,unsigned long(WINAPI *)(void *));
    }
}

void R_InitRenderTargets()
{
    store_renderTargets[2].width=static_cast<unsigned short>(vidConfig.displayWidth);
    store_renderTargets[2].height=static_cast<unsigned short>(vidConfig.displayHeight);
    // P0047 (B0073): each device call's result is checked; a failure stops at that step with its HRESULT
    {
        DX(backBuffer)=nullptr;  // so a call that succeeds without an object is seen
        const HRESULT hr=T6_COM_CALL(DX(swapChain),9,HRESULT(WINAPI *)(IDXGISwapChain *,unsigned int,const IID *,void **),
            0u,&IID_ID3D11Texture2D,reinterpret_cast<void **>(&DX(backBuffer)));
        R_TargetCheck(hr,DX(backBuffer),"the swap chain's back buffer");
    }
    DX(windows)[0].swapChain=DX(swapChain);
    {
        store_renderTargets[2].colorView=nullptr;  // so a call that succeeds without an object is seen
        const HRESULT hr=T6_COM_CALL(DX(device),9,HRESULT(WINAPI *)(ID3D11Device *,void *,const void *,void **),
            DX(backBuffer),nullptr,&store_renderTargets[2].colorView);
        R_TargetCheck(hr,store_renderTargets[2].colorView,"the back buffer's render target view");
    }
    if(g_hdr){  // P0194
        Hdr_MakeFrame();
    }
    // no reference of its own: nothing releases it here
    DX(windows)[0].view=static_cast<ID3D11View *>(store_renderTargets[2].colorView);
    if(g_allocateMinimalResources){
        store_renderTargets[2].depthView=nullptr;
    }else{
        // D3D11_TEXTURE2D_DESC: R24G8_TYPELESS, one sample, a depth-stencil target
        unsigned int texDesc[11]={vidConfig.displayWidth,vidConfig.displayHeight,1u,1u,0x2Cu,1u,0u,0u,0x40u,0u,0u};
        ID3D11Resource *texture=nullptr;
        {
            const HRESULT hr=T6_COM_CALL(DX(device),5,HRESULT(WINAPI *)(ID3D11Device *,const unsigned int *,const void *,
                ID3D11Resource **),texDesc,nullptr,&texture);
            R_TargetCheck(hr,texture,"the depth buffer");
        }
        // D3D11_DEPTH_STENCIL_VIEW_DESC: D24_UNORM_S8_UINT, TEXTURE2D, mip 0
        unsigned int dsvDesc[6]={0x2Du,3u,0u,0u,0u,0u};
        {
            store_renderTargets[2].depthView=nullptr;  // so a call that succeeds without an object is seen
            const HRESULT hr=T6_COM_CALL(DX(device),10,HRESULT(WINAPI *)(ID3D11Device *,ID3D11Resource *,const unsigned int *,
                void **),texture,dsvDesc,&store_renderTargets[2].depthView);
            R_TargetCheck(hr,store_renderTargets[2].depthView,"the depth buffer's view");
        }
        IUnknown_Release(texture);
    }
    R_InitSizedRenderTargetImage(9,0,0,Hdr_SceneFormat(0x1b),0,&store_renderTargets[4],true);
    if(g_allocateMinimalResources){
        return;
    }
    R_InitSizedRenderTargetImage(8,0,0,Hdr_SceneFormat(0x1c),0,&store_renderTargets[7],false);
    if(g_allocateMinimalResources){
        return;
    }
    R_CreateDepthReadImage(11,&store_renderTargets[4]);
    R_InitSizedRenderTargetImage(2,0,0,0x29,0,&store_renderTargets[8],false);
    // entries that are another target under a second number hold their own references to its views
    store_renderTargets[3]=store_renderTargets[2];
    Store_AddRef(store_renderTargets[2].colorView);
    Store_AddRef(store_renderTargets[3].depthView);
    store_renderTargets[6]=store_renderTargets[7];
    Store_AddRef(store_renderTargets[7].colorView);
    Store_AddRef(store_renderTargets[6].depthView);
    if(g_hdr){
        Hdr_SetFrameCopy(store_renderTargets[HDR_FRAME_COPY_TARGET].image);
    }
    R_InitSizedRenderTargetImage(10,0,0,g_hdr?static_cast<unsigned int>(HDR_FRAME_FORMAT):0x1cu,0,&store_renderTargets[1],false);
    store_renderTargets[5]=store_renderTargets[4];
    store_renderTargets[5].colorView=nullptr;
    Store_AddRef(store_renderTargets[4].depthView);
    // the shadow maps: two sun partitions one above the other, and the spot atlas
    const int sunQuality=store_sm_sunQuality!=nullptr?Dvar_GetInt(store_sm_sunQuality):0;
    DX(sunShadowPartition)=static_cast<unsigned short>(0x400u<<(sunQuality&31));
    const int spotQuality=store_sm_spotQuality!=nullptr?Dvar_GetInt(store_sm_spotQuality):0;
    DX(spotShadowPartition)=static_cast<unsigned short>(0x200u<<(spotQuality&31));
    const unsigned short sunSize=DX(sunShadowPartition);
    const unsigned short sunHeight=static_cast<unsigned short>(sunSize+sunSize);
    Store_ImageSetupRenderTarget(0,sunSize,sunHeight,0x28,0,&store_renderTargets[15]);
    Store_ImageTrackMemory(store_renderTargets[15].image,3,0x28,sunSize,sunHeight,1);
    const unsigned short spotSize=static_cast<unsigned short>(DX(spotShadowPartition)+DX(spotShadowPartition));
    Store_ImageSetupRenderTarget(1,spotSize,spotSize,0x28,0,&store_renderTargets[16]);
    Store_ImageTrackMemory(store_renderTargets[16].image,3,0x28,spotSize,spotSize,1);
    if(DX(nvStereoHandle)!=nullptr){
        NvAPI_Stereo_SetSurfaceCreationMode(DX(nvStereoHandle),1);
    }
    R_InitSizedRenderTargetImage(4,0,2,0x1c,0,&store_renderTargets[13],false);
    R_InitSizedRenderTargetImage(5,0,2,0x1c,0,&store_renderTargets[14],false);
    R_InitSizedRenderTargetImage(3,0,2,0x1c,0,&store_renderTargets[11],false);
    R_InitSizedRenderTargetImage(6,0,2,0x1c,0,&store_renderTargets[9],false);
    R_InitSizedRenderTargetImage(7,0,2,0x1c,0,&store_renderTargets[10],false);
    // camera-space depth for the ambient occlusion, each mip a target of its own
    R_InitSizedRenderTargetImage(13,0,0,0x29,0,&store_renderTargets[46],false);
    for(int mip=0;mip<6;++mip){
        R_ShareRenderTargetMip(14+mip,&store_renderTargets[47+mip],store_renderTargets[46].image,0x29,static_cast<unsigned int>(mip));
    }
    R_InitSizedRenderTargetImage(20,0,0,0x1c,0,&store_renderTargets[53],false);
    R_InitSizedRenderTargetImage(21,0,0,0x1c,0,&store_renderTargets[54],false);
    R_InitSizedRenderTargetImage(22,0,0,0x1d,0,&store_renderTargets[55],false);
    R_InitSizedRenderTargetImage(23,0,0,0x1d,0,&store_renderTargets[56],false);
    {
        // the scene target read as sRGB
        GfxImage *const image=Image_AllocProg(24,5,0);
        ID3D11Resource *resource;
        T6_COM_CALL(store_renderTargets[4].colorView,7,void(WINAPI *)(void *,ID3D11Resource **),&resource);
        unsigned int rtvDesc[5];  // D3D11_RENDER_TARGET_VIEW_DESC
        T6_COM_CALL(store_renderTargets[4].colorView,8,void(WINAPI *)(void *,unsigned int *),rtvDesc);
        unsigned int dimension;
        if(rtvDesc[1]==4u){
            dimension=4u;
        }else{
            dimension=rtvDesc[1]==6u?6u:0u;
        }
        // D3D11_SHADER_RESOURCE_VIEW_DESC: R8G8B8A8_UNORM_SRGB, every mip
        unsigned int srvDesc[6]={Hdr_SceneFormat(0x1Du),dimension,0u,0xFFFFFFFFu,0u,0u};
        {
            image->texture.basemap=nullptr;  // so a call that succeeds without an object is seen
            const HRESULT hr=T6_COM_CALL(DX(device),7,HRESULT(WINAPI *)(ID3D11Device *,ID3D11Resource *,const unsigned int *,
                ID3D11ShaderResourceView **),resource,srvDesc,&image->texture.basemap);
            R_TargetCheck(hr,image->texture.basemap,"the scene's sRGB view");
        }
        IUnknown_Release(resource);
        image->width=store_renderTargets[4].width;
        image->height=store_renderTargets[4].height;
        image->depth=1;
    }
    R_InitSizedRenderTargetImage(39,0,1,0x22,0,&store_renderTargets[26],false);
    R_InitSizedRenderTargetImage(40,0,1,0x22,0,&store_renderTargets[27],false);
    // the high quality depth of field's chain
    R_InitSizedRenderTargetImage(41,0,0,0xa,0,&store_renderTargets[28],false);
    for(int mip=0;mip<6;++mip){
        R_ShareRenderTargetMip(42+mip,&store_renderTargets[29+mip],store_renderTargets[28].image,0xa,static_cast<unsigned int>(mip));
    }
    R_InitSizedRenderTargetImage(48,0,0,0x18,0,&store_renderTargets[35],false);
    {
        // the bloom chain: pairs of targets 360, 180, 90 and 45 lines high at the scene's shape
        // (the size's low 16 bits and a fixed height whatever the resolution: bugs.tsv B0074)
        const float aspect=static_cast<float>(static_cast<int>(static_cast<unsigned short>(vidConfig.sceneWidth)))/
                           static_cast<float>(static_cast<int>(static_cast<unsigned short>(vidConfig.sceneHeight)));
        const unsigned short width=static_cast<unsigned short>(Store_FloorToInt(aspect*720.0f));
        unsigned int height=360;
        for(int level=0;level<4;++level){
            const unsigned short levelWidth=static_cast<unsigned short>(width>>(level+1));
            Store_ImageSetupRenderTarget(49+level*2,levelWidth,height,0xa,1,&store_renderTargets[36+level*2]);
            Store_ImageSetupRenderTarget(50+level*2,levelWidth,height,0xa,1,&store_renderTargets[37+level*2]);
            height>>=1;
        }
        MakeBloomSource(width);
    }
    R_InitSizedRenderTargetImage(57,0,3,0x1c,0,&store_renderTargets[44],false);
    if(DX(nvStereoHandle)!=nullptr){
        NvAPI_Stereo_SetSurfaceCreationMode(DX(nvStereoHandle),0);
    }
    Store_ImageSetupRenderTarget(58,0x400,0x20,0x18,1,&store_renderTargets[45]);  // the colour lookup table
    Store_ImageSetupRenderTarget(38,0x100,0x100,0x1c,1,&store_renderTargets[25]);
    if(store_renderTargets[17].width==0&&g_ui3dStatus.initialized){
        R_InitUI3DRenderTarget(g_ui3dStatus.width,g_ui3dStatus.height,0,g_ui3dStatus.hasPingPongBuffer);
    }
    if(store_extraCamSettings.enabled&&store_renderTargets[19].image==nullptr){
        R_InitExtraCamRenderTargets(store_extraCamSettings.width,store_extraCamSettings.height,store_extraCamSettings.multiWidth,store_extraCamSettings.multiHeight,store_extraCamSettings.location);
    }
    R_InitSizedRenderTargetImage(35,0,1,0x1c,0,&store_renderTargets[57],true);
    R_InitSizedRenderTargetImage(36,0,1,0x1c,0,&store_renderTargets[58],false);
    R_CreateDepthReadImage(37,&store_renderTargets[57]);
}
#endif
