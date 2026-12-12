// gfx_d3d/r_rendertarget.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_rendertarget.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"
#include "gfx_d3d/r_extra_cam_targets.h"

// 140752780  gfx_d3d/r_rendertarget.cpp:781 (CoDMPServer_PC 00A87780)
void R_InitSizedRenderTargetImage(int imageProgType,int fullscreen,int picmip,unsigned int format,int usage,StoreRenderTarget *target,bool allocateDepth)
{
    (void)fullscreen;
    (void)usage;
    int sceneW=static_cast<int>(vidConfig.sceneWidth);
    int sceneH=static_cast<int>(vidConfig.sceneHeight);
    int shiftedW=sceneW>>picmip;
    int shiftedH=sceneH>>picmip;
    unsigned short w=static_cast<unsigned short>(shiftedW<=1?1:shiftedW);
    unsigned short h=static_cast<unsigned short>(shiftedH<=1?1:shiftedH);
    Store_ImageSetupRenderTarget(imageProgType,w,h,format,1,target);
    if(allocateDepth){
        unsigned int msType=DX(multiSampleType);
        bool useMsaa=(imageProgType==9&&msType>1u);
        unsigned int depthFmt=store_depthTextureFormat;
        unsigned int texFmt=depthFmt;
        if(depthFmt==0x28u){
            texFmt=0x27u;
        }else if(depthFmt==0x2Du){
            texFmt=0x2Cu;
        }else if(depthFmt==0x14u){
            texFmt=0x13u;
        }
        unsigned int texDesc[11]={
            w,
            h,
            1u,
            1u,
            texFmt,
            useMsaa?msType:1u,
            useMsaa?DX(multiSampleQuality):0u,
            0u,
            0x48u,
            0u,
            0u
        };
        ID3D11Resource *depthTex=nullptr;
        T6_COM_CALL(DX(device),5,HRESULT(WINAPI *)(ID3D11Device *,const unsigned int *,const void *,ID3D11Resource **),texDesc,nullptr,&depthTex);
        unsigned int dsvDesc[6]={store_depthTextureFormat,useMsaa?5u:3u,0u,0u,0u,0u};
        T6_COM_CALL(DX(device),10,HRESULT(WINAPI *)(ID3D11Device *,ID3D11Resource *,const unsigned int *,void **),depthTex,dsvDesc,&target->depthView);
        IUnknown_Release(depthTex);
    }
    for(int platform=0;platform<2;++platform){
        unsigned int baseW=(platform==1)?640u:static_cast<unsigned int>(sceneW);
        unsigned int baseH=(platform==1)?480u:static_cast<unsigned int>(sceneH);
        unsigned int pw=baseW>>picmip;
        unsigned int ph=baseH>>picmip;
        unsigned short mw=static_cast<unsigned short>(pw<=1u?1u:pw);
        unsigned short mh=static_cast<unsigned short>(ph<=1u?1u:ph);
        target->image->cardMemory.platform[platform]=static_cast<int>(Store_ImageMipBytes(format,mw,mh,1u));
    }
}

// 140753A00  gfx_d3d/r_rendertarget.cpp:6472 (CoDMPServer_PC 00A87D90)
void R_InitUI3DRenderTarget(int width,int height,int location,bool allocatePingPongBuffer)
{
    (void)location;
    if(DX(nvStereoHandle)!=nullptr){
        NvAPI_Stereo_SetSurfaceCreationMode(DX(nvStereoHandle),2);
    }
    Store_InitSizedTargetWithDepth(27,width,height,0,28,0,&store_renderTargets[17]);
    if(allocatePingPongBuffer){
        Store_InitSizedTargetWithDepth(28,width,height,0,28,0,&store_renderTargets[18]);
    }
    if(DX(nvStereoHandle)!=nullptr){
        NvAPI_Stereo_SetSurfaceCreationMode(DX(nvStereoHandle),0);
    }
}

// 140752200  gfx_d3d/r_rendertarget.cpp (not in the server under this name; file inferred: render targets)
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
    if(image->texture.basemap!=nullptr){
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
    return image;
}

// 140752360  gfx_d3d/r_rendertarget.cpp (not in the server under this name; file inferred: render targets)
void R_ShareRenderTargetMip(int imageProgType,StoreRenderTarget *target,GfxImage *sourceImage,unsigned int format,unsigned int mipLevel)
{
    unsigned short w=static_cast<unsigned short>(sourceImage->width>>mipLevel);
    unsigned short h=static_cast<unsigned short>(sourceImage->height>>mipLevel);
    target->image=Image_AllocProg(imageProgType,5,0);
    target->width=w;
    target->height=h;
    ID3D11Resource *res=nullptr;
    T6_COM_CALL(sourceImage->texture.basemap,7,void(WINAPI *)(void *,ID3D11Resource **),&res);
    unsigned int rtvDesc[6]={format,4u,mipLevel,0u,0u,0u};
    T6_COM_CALL(DX(device),9,HRESULT(WINAPI *)(ID3D11Device *,ID3D11Resource *,const unsigned int *,void **),res,rtvDesc,&target->colorView);
    unsigned int srvDesc[6]={format,4u,mipLevel,1u,0u,0u};
    do{
        T6_COM_CALL(DX(device),7,HRESULT(WINAPI *)(ID3D11Device *,ID3D11Resource *,const unsigned int *,ID3D11ShaderResourceView **),res,srvDesc,&target->image->texture.basemap);
    }while(alwaysfails!=0);
    IUnknown_Release(res);
}

// 1407529A0  gfx_d3d/r_rendertarget.cpp (not in the server under this name; file inferred: render targets)
GfxImage *R_CreateDepthReadImage(int imageProgType,StoreRenderTarget *target)
{
    GfxImage *image=Image_AllocProg(imageProgType,5,0);
    ID3D11Resource *res=nullptr;
    T6_COM_CALL(target->depthView,7,void(WINAPI *)(void *,ID3D11Resource **),&res);
    unsigned int dsvDesc[6]={};
    T6_COM_CALL(target->depthView,8,void(WINAPI *)(void *,unsigned int *),dsvDesc);
    unsigned int srvFmt=dsvDesc[0];
    if(srvFmt==0x28u){
        srvFmt=0x29u;
    }else if(srvFmt==0x2Du){
        srvFmt=0x2Eu;
    }else if(srvFmt==0x14u){
        srvFmt=0x15u;
    }
    unsigned int srvDim=0u;
    if(dsvDesc[1]==3u){
        srvDim=4u;
    }else if(dsvDesc[1]==5u){
        srvDim=6u;
    }
    unsigned int srvDesc[6]={srvFmt,srvDim,0u,0xFFFFFFFFu,0u,0u};
    do{
        T6_COM_CALL(DX(device),7,HRESULT(WINAPI *)(ID3D11Device *,ID3D11Resource *,const unsigned int *,ID3D11ShaderResourceView **),res,srvDesc,&image->texture.basemap);
    }while(alwaysfails!=0);
    IUnknown_Release(res);
    image->width=target->width;
    image->height=target->height;
    image->depth=1;
    return image;
}

// 140752AA0  gfx_d3d/r_rendertarget.cpp (Xbox 360 client MAP: R_InitRenderTargets; the D3D11 body is the PC's own)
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
    // none of the device calls below has its result looked at (bugs.tsv B0073)
    do{  // IDXGISwapChain::GetBuffer (slot 9)
        T6_COM_CALL(DX(swapChain),9,HRESULT(WINAPI *)(IDXGISwapChain *,unsigned int,const IID *,void **),0u,&IID_ID3D11Texture2D,reinterpret_cast<void **>(&DX(backBuffer)));
    }while(alwaysfails!=0);
    DX(windows)[0].swapChain=DX(swapChain);
    do{  // ID3D11Device::CreateRenderTargetView (slot 9)
        T6_COM_CALL(DX(device),9,HRESULT(WINAPI *)(ID3D11Device *,void *,const void *,void **),DX(backBuffer),nullptr,&store_renderTargets[2].colorView);
    }while(alwaysfails!=0);
    // no reference of its own: R_ReleaseDxResources releases it once more than it is referenced (bugs.tsv B0122)
    DX(windows)[0].view=static_cast<ID3D11View *>(store_renderTargets[2].colorView);
    if(g_allocateMinimalResources){
        store_renderTargets[2].depthView=nullptr;
    }else{
        // D3D11_TEXTURE2D_DESC: R24G8_TYPELESS, one sample, a depth-stencil target
        unsigned int texDesc[11]={vidConfig.displayWidth,vidConfig.displayHeight,1u,1u,0x2Cu,1u,0u,0u,0x40u,0u,0u};
        ID3D11Resource *texture;
        do{  // ID3D11Device::CreateTexture2D (slot 5)
            T6_COM_CALL(DX(device),5,HRESULT(WINAPI *)(ID3D11Device *,const unsigned int *,const void *,ID3D11Resource **),texDesc,nullptr,&texture);
        }while(alwaysfails!=0);
        // D3D11_DEPTH_STENCIL_VIEW_DESC: D24_UNORM_S8_UINT, TEXTURE2D, mip 0
        unsigned int dsvDesc[6]={0x2Du,3u,0u,0u,0u,0u};
        do{  // ID3D11Device::CreateDepthStencilView (slot 10)
            T6_COM_CALL(DX(device),10,HRESULT(WINAPI *)(ID3D11Device *,ID3D11Resource *,const unsigned int *,void **),texture,dsvDesc,&store_renderTargets[2].depthView);
        }while(alwaysfails!=0);
        IUnknown_Release(texture);
    }
    R_InitSizedRenderTargetImage(9,0,0,0x1b,0,&store_renderTargets[4],true);
    if(g_allocateMinimalResources){
        return;
    }
    R_InitSizedRenderTargetImage(8,0,0,0x1c,0,&store_renderTargets[7],false);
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
    R_InitSizedRenderTargetImage(10,0,0,0x1c,0,&store_renderTargets[1],false);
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
        unsigned int srvDesc[6]={0x1Du,dimension,0u,0xFFFFFFFFu,0u,0u};
        do{  // ID3D11Device::CreateShaderResourceView (slot 7)
            T6_COM_CALL(DX(device),7,HRESULT(WINAPI *)(ID3D11Device *,ID3D11Resource *,const unsigned int *,ID3D11ShaderResourceView **),resource,srvDesc,&image->texture.basemap);
        }while(alwaysfails!=0);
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
