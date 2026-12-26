// gfx_d3d/r_cinematic_bink.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_cinematic_bink.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_worker_batch_store.h"

// 14076D0B0  gfx_d3d/r_cinematic_bink.cpp:823 (CoDMPServer_PC 00A99560)
void BinkMoviePlayer::R_Cinematic_ReleaseImages(CinematicTextureSet *textureSet)
{
    Image_Release(&textureSet->drawImageY);
    Image_Release(&textureSet->drawImageCr);
    Image_Release(&textureSet->drawImageCb);
    Image_Release(&textureSet->drawImageA);
    for(int i=0;i<cinematicBinkGlob.binkTextureSet.bink_buffers.TotalFrames;++i){
        BINKFRAMETEXTURES *tex=&cinematicBinkGlob.binkTextureSet.textures[i];
        if(tex->Ytexture!=nullptr){
            IUnknown_Release(tex->Ytexture);
        }
        if(tex->cRtexture!=nullptr){
            IUnknown_Release(tex->cRtexture);
        }
        if(tex->cBtexture!=nullptr){
            IUnknown_Release(tex->cBtexture);
        }
        if(tex->Atexture!=nullptr){
            IUnknown_Release(tex->Atexture);
        }
    }
}

// 14076D150  gfx_d3d/r_cinematic_bink.cpp:846 (CoDMPServer_PC 00A995F0)
int BinkMoviePlayer::MakeBinkTexturePC(unsigned int width,unsigned int height,int sysMem,DXGI_FORMAT format,unsigned int bytesPerPixel,ID3D11Texture2D **texture,void **ptr,unsigned int *pitch,unsigned int *outSize)
{
    // The server's (00A995F0) creates the texture in `format` and reports width*height*bytesPerPixel. The Store's was
    // specialised to what every caller passes, DXGI_FORMAT_R8_UNORM and 1: it still takes both, and reads neither.
    (void)format;
    (void)bytesPerPixel;
    unsigned int texDesc[11]={
        width,
        height,
        1u,
        1u,
        0x3Du,
        1u,
        0u,
        (sysMem!=0)?3u:2u,
        (sysMem!=0)?0u:8u,
        (sysMem!=0)?0x30000u:0x10000u,
        0u
    };
    ID3D11Texture2D *tex=nullptr;
    HRESULT hr=T6_COM_CALL(DX(device),5,HRESULT(WINAPI *)(ID3D11Device *,const unsigned int *,const void *,ID3D11Texture2D **),texDesc,nullptr,&tex);
    if(hr<0){
        if(tex!=nullptr){
            IUnknown_Release(tex);
        }
        return 0;
    }
    *texture=tex;
    *outSize=width*height;
    if(ptr!=nullptr&&pitch!=nullptr){
        EnterCriticalSection(&s_criticalSectionDxDevice);
        D3D11_MAPPED_SUBRESOURCE mapped{};
        T6_COM_CALL(DX(context),14,HRESULT(WINAPI *)(ID3D11DeviceContext *,ID3D11Texture2D *,unsigned int,unsigned int,unsigned int,D3D11_MAPPED_SUBRESOURCE *),tex,0u,1u,0u,&mapped);
        *pitch=mapped.RowPitch;
        *ptr=mapped.pData;
        T6_COM_CALL(DX(context),15,void(WINAPI *)(ID3D11DeviceContext *,ID3D11Texture2D *,unsigned int),tex,0u);
        LeaveCriticalSection(&s_criticalSectionDxDevice);
    }
    return 1;
}

// 14076D2B0  gfx_d3d/r_cinematic_bink.cpp:888 (CoDMPServer_PC 00A99750)
void BinkMoviePlayer::R_Cinematic_MakeBinkDrawTextures()
{
    BINKFRAMEBUFFERS &bb=cinematicBinkGlob.binkTextureSet.bink_buffers;
    BINKFRAMETEXTURES &td=cinematicBinkGlob.binkTextureSet.tex_draw;
    CinematicTextureSet &ts=cinematicBinkGlob.textureSet;
    td.Atexture=nullptr;
    td.cRtexture=nullptr;
    td.cBtexture=nullptr;
    td.Ytexture=nullptr;
    ts.drawImageY.texture.basemap=nullptr;
    ts.drawImageCr.texture.basemap=nullptr;
    ts.drawImageCb.texture.basemap=nullptr;
    ts.drawImageA.texture.basemap=nullptr;
    unsigned int srvDesc[6]={0x3Du,4u,0u,1u,0u,0u};
    auto createDrawPlane=[&](int allocate,unsigned int w,unsigned int h,ID3D11Texture2D **outTex,unsigned int *outSize,GfxImage *img){
        if(allocate==0){
            return;
        }
        unsigned int texDesc[11]={w,h,1u,1u,0x3Du,1u,0u,2u,8u,0x10000u,0u};
        ID3D11Texture2D *tex=nullptr;
        HRESULT hr=T6_COM_CALL(DX(device),5,HRESULT(WINAPI *)(ID3D11Device *,const unsigned int *,const void *,ID3D11Texture2D **),texDesc,nullptr,&tex);
        if(hr>=0){
            *outTex=tex;
            *outSize=w*h;
        }else if(tex!=nullptr){
            IUnknown_Release(tex);
        }
        img->width=static_cast<unsigned short>(w);
        img->height=static_cast<unsigned short>(h);
        img->depth=1;
        img->mapType=3;
        T6_COM_CALL(DX(device),7,HRESULT(WINAPI *)(ID3D11Device *,ID3D11Texture2D *,const unsigned int *,ID3D11ShaderResourceView **),*outTex,srvDesc,&img->texture.basemap);
    };
    createDrawPlane(bb.Frames[0].YPlane.Allocate,bb.YABufferWidth,bb.YABufferHeight,&td.Ytexture,&td.Ysize,&ts.drawImageY);
    createDrawPlane(bb.Frames[0].cRPlane.Allocate,bb.cRcBBufferWidth,bb.cRcBBufferHeight,&td.cRtexture,&td.cRsize,&ts.drawImageCr);
    createDrawPlane(bb.Frames[0].cBPlane.Allocate,bb.cRcBBufferWidth,bb.cRcBBufferHeight,&td.cBtexture,&td.cBsize,&ts.drawImageCb);
    createDrawPlane(bb.Frames[0].APlane.Allocate,bb.YABufferWidth,bb.YABufferHeight,&td.Atexture,&td.Asize,&ts.drawImageA);
}

// 14076D890  gfx_d3d/r_cinematic_bink.cpp:998 (CoDMPServer_PC 00A99B80)
void BinkMoviePlayer::R_Cinematic_Unlock_textures()
{
    EnterCriticalSection(&s_criticalSectionDxDevice);
    for(int i=0;i<cinematicBinkGlob.binkTextureSet.bink_buffers.TotalFrames;++i){
        BINKFRAMETEXTURES *tex=&cinematicBinkGlob.binkTextureSet.textures[i];
        BINKFRAMEPLANESET *planes=&cinematicBinkGlob.binkTextureSet.bink_buffers.Frames[i];
        T6_COM_CALL(DX(context),15,void(WINAPI *)(ID3D11DeviceContext *,void *,unsigned int),tex->Ytexture,0u);
        planes->YPlane.Buffer=nullptr;
        T6_COM_CALL(DX(context),15,void(WINAPI *)(ID3D11DeviceContext *,void *,unsigned int),tex->cRtexture,0u);
        planes->cRPlane.Buffer=nullptr;
        T6_COM_CALL(DX(context),15,void(WINAPI *)(ID3D11DeviceContext *,void *,unsigned int),tex->cBtexture,0u);
        planes->cBPlane.Buffer=nullptr;
        if(tex->Atexture!=nullptr){
            T6_COM_CALL(DX(context),15,void(WINAPI *)(ID3D11DeviceContext *,void *,unsigned int),tex->Atexture,0u);
            planes->APlane.Buffer=nullptr;
        }
    }
    unsigned int frameNum=cinematicBinkGlob.binkTextureSet.bink_buffers.FrameNum;
    if(BinkGetRects(cinematicBinkGlob.current.bink,0u)>0){
        BINKFRAMETEXTURES *src=&cinematicBinkGlob.binkTextureSet.textures[frameNum];
        BINKFRAMETEXTURES *dst=&cinematicBinkGlob.binkTextureSet.tex_draw;
        T6_COM_CALL(DX(context),47,void(WINAPI *)(ID3D11DeviceContext *,void *,void *),dst->Ytexture,src->Ytexture);
        T6_COM_CALL(DX(context),47,void(WINAPI *)(ID3D11DeviceContext *,void *,void *),dst->cRtexture,src->cRtexture);
        T6_COM_CALL(DX(context),47,void(WINAPI *)(ID3D11DeviceContext *,void *,void *),dst->cBtexture,src->cBtexture);
        if(src->Atexture!=nullptr){
            T6_COM_CALL(DX(context),47,void(WINAPI *)(ID3D11DeviceContext *,void *,void *),dst->Atexture,src->Atexture);
        }
    }
    LeaveCriticalSection(&s_criticalSectionDxDevice);
}

// 14076DDC0  gfx_d3d/r_cinematic_bink.cpp:1371 (CoDMPServer_PC 00A9A4D0)
void BinkMoviePlayer::R_Cinematic_Lock_textures()
{
    EnterCriticalSection(&s_criticalSectionDxDevice);
    for(int i=0;i<cinematicBinkGlob.binkTextureSet.bink_buffers.TotalFrames;++i){
        BINKFRAMETEXTURES *tex=&cinematicBinkGlob.binkTextureSet.textures[i];
        BINKFRAMEPLANESET *planes=&cinematicBinkGlob.binkTextureSet.bink_buffers.Frames[i];
        unsigned int mapType=(static_cast<unsigned int>(i)==cinematicBinkGlob.binkTextureSet.bink_buffers.FrameNum)?2u:1u;
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if(T6_COM_CALL(DX(context),14,HRESULT(WINAPI *)(ID3D11DeviceContext *,void *,unsigned int,unsigned int,unsigned int,D3D11_MAPPED_SUBRESOURCE *),tex->Ytexture,0u,mapType,0u,&mapped)>=0){
            planes->YPlane.Buffer=mapped.pData;
            planes->YPlane.BufferPitch=mapped.RowPitch;
        }
        if(T6_COM_CALL(DX(context),14,HRESULT(WINAPI *)(ID3D11DeviceContext *,void *,unsigned int,unsigned int,unsigned int,D3D11_MAPPED_SUBRESOURCE *),tex->cRtexture,0u,mapType,0u,&mapped)>=0){
            planes->cRPlane.Buffer=mapped.pData;
            planes->cRPlane.BufferPitch=mapped.RowPitch;
        }
        if(T6_COM_CALL(DX(context),14,HRESULT(WINAPI *)(ID3D11DeviceContext *,void *,unsigned int,unsigned int,unsigned int,D3D11_MAPPED_SUBRESOURCE *),tex->cBtexture,0u,mapType,0u,&mapped)>=0){
            planes->cBPlane.Buffer=mapped.pData;
            planes->cBPlane.BufferPitch=mapped.RowPitch;
        }
        if(tex->Atexture!=nullptr){
            if(T6_COM_CALL(DX(context),14,HRESULT(WINAPI *)(ID3D11DeviceContext *,void *,unsigned int,unsigned int,unsigned int,D3D11_MAPPED_SUBRESOURCE *),tex->Atexture,0u,mapType,0u,&mapped)>=0){
                planes->APlane.Buffer=mapped.pData;
                planes->APlane.BufferPitch=mapped.RowPitch;
            }
        }
    }
    LeaveCriticalSection(&s_criticalSectionDxDevice);
}

extern "C" T6_DLLIMPORT int WINAPI BinkDoFrameAsync(void *bink, unsigned int startThread, unsigned int endThread);

// 14076E950  CoDMPServer_PC 00A9B390
int launch_async_bink_drawCallback(jqBatch *batch)
{
    if (cinematicBinkGlob.current.started) {
        BinkMoviePlayer::R_Cinematic_Lock_textures();
        unsigned int thread = cinematicBinkGlob.asyncThreadIndex;
        BinkDoFrameAsync(cinematicBinkGlob.current.bink, thread, thread);
    }
    return R_FinishWorkerBatch(batch, 0);
}
#endif
