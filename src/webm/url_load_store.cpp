// WebM/url_load.cpp, Store build (t6mp_msstore). The server's PDB lists the file but compiles nothing from it; the
// Xbox 360 client's MAP has its functions (url_load.obj: Url_Load_Init, Url_Load_Destroy, Url_Load_Jpeg,
// Url_Load_IsDone, Url_Load_MeasureDownloadBandwidth, Url_Load_Work).
//
// Downloads a JPEG from a URL into a material's image for the Lua UI (Url_Load_Jpeg in the LUI bindings): requests
// are queued here and a worker thread (Url_Load_Work) fetches, decodes and uploads them.
#define T6_SOURCE "WebM/url_load.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"
#include <string.h>
#undef Com_sprintf  // r_store_local.h maps it to _snprintf for the renderer files; this one calls Com_sprintf 140471EC0

// One queued download (the console's is 0x408 bytes with 32-bit pointers; the names here are made up)
struct UrlLoadRequest {
    int id;
    unsigned int pad;
    GfxImage *image;   // the material's image the picture goes into
    char url[0x400];
};
static_assert(offsetof(UrlLoadRequest,image)==0x8 && sizeof(UrlLoadRequest)==0x410,"Store UrlLoadRequest");

// The loader's state, made by Url_Load_Init (the console's at 843E0BA0). Names made up; laid out as far as this file
// uses it, the rest padded.
struct UrlLoadGlob {
    FastCriticalSection lock;
    unsigned char unknown8[0x500000];
    int nextId;                            // 500008
    int doneId;                            // 50000C: Url_Load_IsDone compares against it
    UrlLoadRequest requests[20];           // 500010
    UrlLoadRequest *pending[20];           // 505150: waiting for the worker, in the first free slots
    UrlLoadRequest *freeRequests[20];      // 5051F0: unused requests, packed at the front
};
static_assert(offsetof(UrlLoadGlob,nextId)==0x500008 && offsetof(UrlLoadGlob,requests)==0x500010
    && offsetof(UrlLoadGlob,pending)==0x505150 && offsetof(UrlLoadGlob,freeRequests)==0x5051f0,"Store UrlLoadGlob");

// D3D11_TEXTURE2D_DESC, D3D11_SUBRESOURCE_DATA and D3D11_SHADER_RESOURCE_VIEW_DESC (a Texture2D view), as far as they
// are used here
struct UrlLoadTexture2DDesc {
    unsigned int width;
    unsigned int height;
    unsigned int mipLevels;
    unsigned int arraySize;
    unsigned int format;
    unsigned int sampleCount;
    unsigned int sampleQuality;
    unsigned int usage;
    unsigned int bindFlags;
    unsigned int cpuAccessFlags;
    unsigned int miscFlags;
};
static_assert(sizeof(UrlLoadTexture2DDesc)==0x2c,"D3D11_TEXTURE2D_DESC");
struct UrlLoadSubresourceData {
    const void *sysMem;
    unsigned int sysMemPitch;
    unsigned int sysMemSlicePitch;
};
struct UrlLoadShaderResourceViewDesc {
    unsigned int format;
    unsigned int viewDimension;
    unsigned int mostDetailedMip;
    unsigned int mipLevels;
    unsigned long long unused;
    unsigned char rest[0x10];
};
static_assert(sizeof(UrlLoadShaderResourceViewDesc)==0x28,"D3D11_SHADER_RESOURCE_VIEW_DESC");

extern UrlLoadGlob *url_loadGlob;  // 1441FBFA8 (name made up)
Material *Material_RegisterHandle(const char *name,int imageTrack,bool errorIfMissing,int waitTime);
int Com_sprintf(char *dest,int size,const char *fmt,...);

// 1404828B0: queues a download of url into the material's first image and returns the request's id, or 0 when the
// loader isn't made, the material or its image is missing, the image is a 1-pixel placeholder, or no request is free.
// The console clears the image at once; the Store build only makes it a CPU-writable A8 texture (initially black)
// when it isn't one yet, so an image already used for a download keeps its old picture until the new one arrives
// (bugs.tsv B0095). With every pending slot taken the request is neither queued nor returned to the free list, but
// its id is still returned (B0096; the console does the same).
int Url_Load_Jpeg(const char *url,const char *materialName)
{
    if(url_loadGlob==nullptr)
        return 0;
    Material *material=*materialName?Material_RegisterHandle(materialName,3,true,-1):rgp.defaultMaterial;
    if(material==nullptr)
        return 0;
    GfxImage *image=material->textureTable->image;
    if(image==nullptr || image->width==1)
        return 0;
    for(;;){  // Sys_LockWrite(&url_loadGlob->lock)
        if(url_loadGlob->lock.readCount==0){
            if(__sync_add_and_fetch(&url_loadGlob->lock.writeCount,1)==1 && url_loadGlob->lock.readCount==0)
                break;
            __sync_sub_and_fetch(&url_loadGlob->lock.writeCount,1);
        }
        Sleep(0);
    }
    UrlLoadGlob *glob=url_loadGlob;
    UrlLoadRequest *request=glob->freeRequests[0];
    if(request==nullptr){
        __sync_sub_and_fetch(&glob->lock.writeCount,1);
        return 0;
    }
    for(int i=0;i<19;++i)
        glob->freeRequests[i]=glob->freeRequests[i+1];
    glob->freeRequests[19]=nullptr;
    request->id=glob->nextId++;
    request->image=image;
    Com_sprintf(request->url,0x400,"%s",url);
    void *resource;
    UrlLoadTexture2DDesc desc;
    T6_COM_CALL(image->texture.basemap,7,void(WINAPI *)(void *,void **),&resource);  // GetResource
    T6_COM_CALL(resource,10,void(WINAPI *)(void *,UrlLoadTexture2DDesc *),&desc);     // GetDesc
    T6_COM_CALL(resource,2,unsigned long(WINAPI *)(void *));                           // Release
    if(desc.cpuAccessFlags!=0x10000){
        if(image->texture.basemap!=nullptr)
            T6_COM_CALL(image->texture.basemap,2,unsigned long(WINAPI *)(void *));
        desc.width=image->width;
        desc.height=image->height;
        desc.mipLevels=1;
        desc.arraySize=1;
        desc.format=0x41;             // DXGI_FORMAT_A8_UNORM
        desc.sampleCount=1;
        desc.sampleQuality=0;
        desc.usage=2;                 // D3D11_USAGE_DYNAMIC
        desc.bindFlags=8;             // D3D11_BIND_SHADER_RESOURCE
        desc.cpuAccessFlags=0x10000;  // D3D11_CPU_ACCESS_WRITE
        desc.miscFlags=0;
        const int size=image->height*image->width;
        unsigned char *pixels=static_cast<unsigned char *>(operator new[](size));
        memset(pixels,0,image->height*image->width);
        UrlLoadSubresourceData initial;
        initial.sysMem=pixels;
        initial.sysMemPitch=image->width;
        initial.sysMemSlicePitch=0;
        void *texture;
        do {
            T6_COM_CALL(DX(device),5,long(WINAPI *)(void *,const UrlLoadTexture2DDesc *,const UrlLoadSubresourceData *,
                void **),&desc,&initial,&texture);  // CreateTexture2D
        } while(alwaysfails);
        UrlLoadShaderResourceViewDesc viewDesc;
        viewDesc.format=desc.format;
        viewDesc.viewDimension=4;     // D3D11_SRV_DIMENSION_TEXTURE2D
        viewDesc.mostDetailedMip=0;
        viewDesc.unused=0;
        viewDesc.mipLevels=0xffffffff;
        do {
            T6_COM_CALL(DX(device),7,long(WINAPI *)(void *,void *,const UrlLoadShaderResourceViewDesc *,void *),
                texture,&viewDesc,image);  // CreateShaderResourceView, into image->texture
        } while(alwaysfails);
#if defined(__GNUC__) && !defined(__clang__)  // the host replay build's GCC warns about B0097, kept here on purpose
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmismatched-new-delete"
#endif
        operator delete(pixels,static_cast<size_t>(size));  // B0097: new[] freed with delete
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif
        T6_COM_CALL(texture,2,unsigned long(WINAPI *)(void *));
    }
    glob=url_loadGlob;
    for(int i=0;i<20;++i){
        if(glob->pending[i]==nullptr){
            glob->pending[i]=request;
            break;
        }
    }
    const int id=request->id;
    __sync_sub_and_fetch(&glob->lock.writeCount,1);
    return id;
}
#endif
