// gfx_d3d/r_rendertarget.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_rendertarget.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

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
    }while(store_142155DFC!=0);
    unsigned int srvDesc[6]={texDesc[4],4u,0u,0xFFFFFFFFu,0u,0u};
    do{
        T6_COM_CALL(DX(device),7,HRESULT(WINAPI *)(ID3D11Device *,ID3D11Resource *,const unsigned int *,ID3D11ShaderResourceView **),tex,srvDesc,&image->texture.basemap);
    }while(store_142155DFC!=0);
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
    }while(store_142155DFC!=0);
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
    }while(store_142155DFC!=0);
    IUnknown_Release(res);
    image->width=target->width;
    image->height=target->height;
    image->depth=1;
    return image;
}
#endif
