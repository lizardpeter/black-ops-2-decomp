// enhanced/webm/url_load.cpp: WebM/url_load.cpp's downloaded pictures (the faithful file is
// src/webm/url_load_store.cpp), for both renderers.
// - Both: a download is read at most to the loader's 1 MB buffer, and a picture larger than it is refused (P0039,
//   B0106: the original read the server's content length into it, unbounded).
// - Direct3D: the texture's Map result is checked (B0105).
// - Vulkan: each texture the renderer's CPU-writable one (vk_texture.h) and its Map and Unmap the renderer's; so
//   Url_Load_Jpeg is here too (Direct3D's is the faithful one).
#define T6_SOURCE "WebM/url_load.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"
#ifdef T6_EXPLICIT
#include "gfx_d3d/r_pipeline_state_store.h"  // GfxImage, for engine_objects.h
#include "enhanced/gfx_vk/vk_renderer.h"
#include "enhanced/gfx_vk/engine_objects.h"
#endif
#include "t6_static.h"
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
    unsigned char buffer[0x100000];        // 8: what a download is read into
    unsigned char decodeMemory[0x400000];  // 100008: stb_image's memory pool while a JPEG is decoded
    int nextId;                            // 500008
    int doneId;                            // 50000C: Url_Load_IsDone compares against it
    UrlLoadRequest requests[20];           // 500010
    UrlLoadRequest *pending[20];           // 505150: waiting for the worker, in the first free slots
    UrlLoadRequest *freeRequests[20];      // 5051F0: unused requests, packed at the front
    char bandwidthUrl[0x200];              // 505290: Url_Load_MeasureDownloadBandwidth's URL; empty when none
    int bandwidth;                         // 505490: bytes read in the last measurement's second (0: failed)
    unsigned int pad505494;
    long long bandwidthTime;               // 505498: _time64 when it was measured
};
static_assert(offsetof(UrlLoadGlob,decodeMemory)==0x100008 && offsetof(UrlLoadGlob,nextId)==0x500008
    && offsetof(UrlLoadGlob,requests)==0x500010 && offsetof(UrlLoadGlob,pending)==0x505150
    && offsetof(UrlLoadGlob,freeRequests)==0x5051f0 && offsetof(UrlLoadGlob,bandwidthUrl)==0x505290
    && offsetof(UrlLoadGlob,bandwidth)==0x505490 && offsetof(UrlLoadGlob,bandwidthTime)==0x505498,"Store UrlLoadGlob");

// WebM_Url (WebM/webm_io.cpp): a URL read through a table of functions. The names are made up, from the console's
// WebM_Url::Open / Read / Close.
struct WebM_UrlFuncs {
    void *unknown[9];
    void (*close)(void *impl);                                   // 48
    int (*read)(void *impl,void *buffer,int size,bool wait);     // 50: bytes read, 0x7FFFFFFF: none yet, <0: failed
};
struct WebM_Url {
    int length;                    // the content length once open, -1 before
    const WebM_UrlFuncs *funcs;
    void *impl;
    bool Open(const char *url,bool something);  // 140492160
};
static_assert(offsetof(WebM_Url,funcs)==0x8 && offsetof(WebM_Url,impl)==0x10 && sizeof(WebM_Url)==0x18,"WebM_Url");

// WebM_Url::Read and WebM_Url::Close, inlined
static inline int WebM_Url_Read(WebM_Url *url,void *buffer,int size,bool wait)
{
    if(url->impl==nullptr)
        return -1;
    return url->funcs->read(url->impl,buffer,size,wait);
}
static inline void WebM_Url_Close(WebM_Url *url)
{
    if(url->funcs!=nullptr)
        url->funcs->close(url->impl);
    url->length=-1;
    url->funcs=nullptr;
    url->impl=nullptr;
}

// stb_image's JPEG decoder (stb_image.c, a modified 1.x), as far as the inlined stbi_jpeg_load_from_memory_yuv sets
// it up: the stbi source state embedded at its start, and the bit reader's fields.
struct stbi_jpeg {
    unsigned char unknown0[0x10];
    void *img_file;                // 10
    unsigned char unknown18[0x84];
    int unknown9C;                 // 9C: cleared with the buffer pointers
    unsigned char *img_buffer;     // A0
    unsigned char *img_buffer_end; // A8
    unsigned char unknownB0[0x3768-0xb0];
    unsigned int code_buffer;      // 3768
    int code_bits;                 // 376C
    unsigned char marker;          // 3770
    unsigned char pad3771[3];
    int nomore;                    // 3774
    unsigned char unknown3778[0x20];
};
static_assert(offsetof(stbi_jpeg,img_buffer)==0xa0 && offsetof(stbi_jpeg,marker)==0x3770
    && offsetof(stbi_jpeg,nomore)==0x3774 && sizeof(stbi_jpeg)==0x3798,"Store stbi_jpeg");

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

extern UrlLoadGlob *url_loadGlob;          // 1441FBFA8 (names made up)
extern FastCriticalSection url_loadLock;   // 1441FC3B0: read-locked while the loader is used, written to free it
extern bool url_loadDestroying;            // 14413FEEE: set by Url_Load_Destroy; the worker stops taking requests
extern stbi_jpeg stbi_jpegYuv;             // 14438BD10 (name made up): stbi_jpeg_load_from_memory_yuv's decoder
T6_GLOBAL T6_THREAD void *stbi_allocFunc;  // TLS +0x58, +0x50 (names made up): stbi_set_allocator's two functions
T6_GLOBAL T6_THREAD void *stbi_freeFunc;
T6_GLOBAL T6_THREAD void *stbi_memglob;     // TLS +0x98 (names made up): stbi_set_memglob's pool, used, size
T6_GLOBAL T6_THREAD int stbi_memglobUsed;   // TLS +0xA0
T6_GLOBAL T6_THREAD int stbi_memglobSize;   // TLS +0xA4
unsigned char *load_jpeg_image_yuv(stbi_jpeg *j,int *width,int *height,int *uvWidth,int *uvHeight);  // 1405FC0C0
long long Sys_PerformanceCounter();         // 14078B830 (name made up)
extern "C" long long _time64(long long *timer);
extern float store_ticksPerMsec;            // 140A4A5C0 (name made up)
extern CRITICAL_SECTION s_criticalSectionDxDevice;

// D3D11_MAPPED_SUBRESOURCE
struct UrlLoadMappedSubresource {
    unsigned char *data;
    int rowPitch;
    int depthPitch;
};

// stb_image's stbi_set_allocator, stbi_set_memglob and stbi_jpeg_load_from_memory_yuv, inlined
static inline void stbi_set_allocator(void *allocFunc,void *freeFunc)
{
    stbi_allocFunc=allocFunc;
    stbi_freeFunc=freeFunc;
}
static inline void stbi_set_memglob(void *memory,int size)
{
    stbi_memglob=memory;
    stbi_memglobUsed=0;
    stbi_allocFunc=nullptr;
    stbi_freeFunc=nullptr;
    stbi_memglobSize=size;
}
static inline unsigned char *stbi_jpeg_load_from_memory_yuv(unsigned char *buffer,int length,int *width,int *height,
    int *uvWidth,int *uvHeight)
{
    memset(&stbi_jpegYuv,0,sizeof(stbi_jpegYuv));
    stbi_jpegYuv.marker=0xff;
    stbi_jpegYuv.code_buffer=0;
    stbi_jpegYuv.code_bits=0;
    stbi_jpegYuv.img_buffer_end=buffer+length;
    stbi_jpegYuv.nomore=0;
    stbi_jpegYuv.img_file=nullptr;
    stbi_jpegYuv.unknown9C=0;
    stbi_jpegYuv.img_buffer=buffer;
    return load_jpeg_image_yuv(&stbi_jpegYuv,width,height,uvWidth,uvHeight);
}
Material *Material_RegisterHandle(const char *name,int imageTrack,bool errorIfMissing,int waitTime);
int Com_sprintf(char *dest,int size,const char *fmt,...);

#ifdef T6_EXPLICIT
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
    // Vulkan: GetDesc's test (CPU-writable at all), and the texture made again as the renderer's CPU-writable
    // A8_UNORM one at the image's size, all zeroes (the old one released first, as the faithful code releases its view)
    if(!Vk_IsCpuWritable(image)){
        const int size=image->height*image->width;
        unsigned char *pixels=static_cast<unsigned char *>(operator new[](size));
        memset(pixels,0,image->height*image->width);
        Vk_MakeCpuWritable(image,image->width,image->height,0x41,pixels,image->width);
#if defined(__GNUC__) && !defined(__clang__)  // the host replay build's GCC warns about B0097, kept here on purpose
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmismatched-new-delete"
#endif
        operator delete(pixels,static_cast<size_t>(size));  // B0097: new[] freed with delete
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif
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
// 140482C20: the loader's worker, run by its thread in a loop. With a bandwidth URL set it reads from it for half a
// second, then counts the bytes read in the next second as the bandwidth (0 if a read failed). Then it takes the
// pending requests in order until none is left or the loader is being destroyed: each is downloaded whole into the
// 1 MB buffer, with nothing bounding the length at the buffer's size (bugs.tsv B0106), decoded to Y, U and V planes
// and, if they fit, copied into the request's image (Y on the left, U top right, V below it) through a CPU-writable
// A8 texture whose Map result isn't checked (B0105); the request is then done and back on the free list.
void Url_Load_Work()
{
    __sync_add_and_fetch(&url_loadLock.readCount,1);  // Sys_LockRead
    while(url_loadLock.writeCount!=0)
        Sleep(0);
    UrlLoadGlob *glob=url_loadGlob;
    if(glob==nullptr){
        __sync_sub_and_fetch(&url_loadLock.readCount,1);
        return;
    }
    if(glob->bandwidthUrl[0]!='\0'){
        WebM_Url url;
        url.length=-1;
        url.funcs=nullptr;
        url.impl=nullptr;
        if(!url.Open(glob->bandwidthUrl,false)){
            url_loadGlob->bandwidthUrl[0]='\0';
            url_loadGlob->bandwidthTime=_time64(nullptr);
            glob=url_loadGlob;
            if(url.impl!=nullptr)
                WebM_Url_Close(&url);
        }else{
            bool ok=true;
            long long start=Sys_PerformanceCounter();
            for(;;){  // half a second to get going
                const int read=WebM_Url_Read(&url,url_loadGlob->buffer,0x100000,true);
                if(read<0){
                    ok=false;
                    break;
                }
                if(static_cast<unsigned long long>(Sys_PerformanceCounter()-start)
                    >static_cast<unsigned long long>(store_ticksPerMsec*500.0f))
                    break;
                if(read==0x7fffffff)
                    Sleep(1);
            }
            start=Sys_PerformanceCounter();
            int total=0;
            for(;;){  // then a second counted
                const int read=WebM_Url_Read(&url,url_loadGlob->buffer,0x100000,true);
                if(read<0){
                    url_loadGlob->bandwidth=0;
                    break;
                }
                total=read==0x7fffffff?total:read+total;
                if(static_cast<unsigned long long>(Sys_PerformanceCounter()-start)
                    >static_cast<unsigned long long>(store_ticksPerMsec*1000.0f)){
                    url_loadGlob->bandwidth=ok?total:0;
                    break;
                }
                if(read==0x7fffffff)
                    Sleep(1);
            }
            url_loadGlob->bandwidthTime=_time64(nullptr);
            glob=url_loadGlob;
            glob->bandwidthUrl[0]='\0';
            WebM_Url_Close(&url);
            glob=url_loadGlob;
        }
    }
    for(;;){  // Sys_LockWrite(&glob->lock)
        if(glob->lock.readCount==0){
            if(__sync_add_and_fetch(&glob->lock.writeCount,1)==1 && glob->lock.readCount==0)
                break;
            __sync_sub_and_fetch(&glob->lock.writeCount,1);
        }
        Sleep(0);
    }
    glob=url_loadGlob;
    while(glob->pending[0]!=nullptr && !url_loadDestroying){
        UrlLoadRequest *request=glob->pending[0];
        for(int i=0;i<19;++i)
            glob->pending[i]=glob->pending[i+1];
        glob->pending[19]=nullptr;
        __sync_sub_and_fetch(&glob->lock.writeCount,1);  // Sys_UnlockWrite
        WebM_Url url;
        url.length=-1;
        url.funcs=nullptr;
        url.impl=nullptr;
        if(url.Open(request->url,false)){
            // P0039 (B0106): WebM_Url's read (140492420) reads until the server stops sending, up to the size it is
            // given (the content length when that is -1): the original gave it the server's content length, so a
            // picture over 1 MB ran past the buffer into the decoder's pool and the loader's state. A picture that
            // says it is larger is refused unread; one of unknown length (negative) is read to the buffer's size,
            // and refused if it fills it (there may be more)
            const int bufferSize=static_cast<int>(sizeof(url_loadGlob->buffer));
            int length=-2;
            if(url.length<=bufferSize){
                length=WebM_Url_Read(&url,url_loadGlob->buffer,url.length>=0?url.length:bufferSize,false);
                if(url.length<0 && length>=bufferSize)
                    length=-2;
            }
            WebM_Url_Close(&url);
            if(length>0){
                glob=url_loadGlob;
                stbi_set_allocator(nullptr,nullptr);
                stbi_set_memglob(glob->decodeMemory,0x400000);
                int width;
                int height;
                int uvWidth;
                int uvHeight;
                unsigned char *yuv=stbi_jpeg_load_from_memory_yuv(glob->buffer,length,&width,&height,&uvWidth,
                    &uvHeight);
                GfxImage *image=request->image;
                if(yuv!=nullptr && width+uvWidth<=image->width && height<=image->height
                    && uvHeight*2<=image->height){
                    image->width=static_cast<unsigned short>(width+uvWidth);
                    image->height=static_cast<unsigned short>(height);
#ifdef T6_EXPLICIT
                    // Vulkan: GetDesc's test, and the texture made again as the renderer's CPU-writable A8_UNORM one
                    // at the image's size
                    if(!Vk_IsCpuWritable(image,image->width,image->height))
                        Vk_MakeCpuWritable(image,image->width,image->height,0x41);
                    EnterCriticalSection(&s_criticalSectionDxDevice);
                    // Vulkan: Map(WRITE_DISCARD) of the renderer's CPU-writable texture; the faithful Map is not
                    // checked (B0105), the renderer's can fail (no copy free) and then the picture is not written
                    UrlLoadMappedSubresource mapped={};
                    if(Vk_MapImage(image,&mapped.data,&mapped.rowPitch)){
#else
                    void *resource;
                    UrlLoadTexture2DDesc desc;
                    T6_COM_CALL(image->texture.basemap,7,void(WINAPI *)(void *,void **),&resource);  // GetResource
                    T6_COM_CALL(resource,10,void(WINAPI *)(void *,UrlLoadTexture2DDesc *),&desc);    // GetDesc
                    T6_COM_CALL(resource,2,unsigned long(WINAPI *)(void *));                          // Release
                    if(desc.cpuAccessFlags!=0x10000 || desc.width!=image->width || desc.height!=image->height){
                        if(image->texture.basemap!=nullptr)
                            T6_COM_CALL(image->texture.basemap,2,unsigned long(WINAPI *)(void *));
                        desc.miscFlags=0;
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
                        void *texture;
                        do {
                            T6_COM_CALL(DX(device),5,long(WINAPI *)(void *,const UrlLoadTexture2DDesc *,const void *,
                                void **),&desc,nullptr,&texture);  // CreateTexture2D
                        } while(alwaysfails);
                        UrlLoadShaderResourceViewDesc viewDesc;
                        viewDesc.format=desc.format;
                        viewDesc.viewDimension=4;     // D3D11_SRV_DIMENSION_TEXTURE2D
                        viewDesc.mostDetailedMip=0;
                        viewDesc.unused=0;
                        viewDesc.mipLevels=0xffffffff;
                        do {
                            T6_COM_CALL(DX(device),7,long(WINAPI *)(void *,void *,const UrlLoadShaderResourceViewDesc *,
                                void *),texture,&viewDesc,image);  // CreateShaderResourceView, into image->texture
                        } while(alwaysfails);
                        T6_COM_CALL(texture,2,unsigned long(WINAPI *)(void *));
                    }
                    EnterCriticalSection(&s_criticalSectionDxDevice);
                    T6_COM_CALL(image->texture.basemap,7,void(WINAPI *)(void *,void **),&resource);
                    UrlLoadMappedSubresource mapped;
                    // B0105: the picture is written only when Map succeeds (D3D11_MAP_WRITE_DISCARD)
                    if(T6_COM_CALL(DX(context),14,long(WINAPI *)(void *,void *,unsigned int,unsigned int,unsigned int,
                        void *),resource,0,4,0,&mapped)>=0){
#endif
                    const int pitch=mapped.rowPitch;
                    unsigned char *to=mapped.data;
                    const unsigned char *from=yuv;
                    for(int row=0;row<height;++row){
                        memcpy(to,from,width);
                        from+=width;
                        to+=pitch;
                    }
                    yuv+=width*height;
                    unsigned char *chroma=mapped.data+width;
                    to=chroma;
                    from=yuv;
                    for(int row=0;row<uvHeight;++row){
                        memcpy(to,from,uvWidth);
                        from+=uvWidth;
                        to+=pitch;
                    }
                    yuv+=uvWidth*uvHeight;
                    to=chroma+pitch*uvHeight;
                    from=yuv;
                    for(int row=0;row<uvHeight;++row){
                        memcpy(to,from,uvWidth);
                        from+=uvWidth;
                        to+=pitch;
                    }
#ifdef T6_EXPLICIT
                    Vk_UnmapImage(image);
                    }
#else
                    T6_COM_CALL(DX(context),15,void(WINAPI *)(void *,void *,unsigned int),resource,0);  // Unmap
                    }
                    T6_COM_CALL(resource,2,unsigned long(WINAPI *)(void *));
#endif
                    LeaveCriticalSection(&s_criticalSectionDxDevice);
                }
            }
        }
        for(;;){  // Sys_LockWrite(&url_loadGlob->lock)
            glob=url_loadGlob;
            if(glob->lock.readCount==0){
                if(__sync_add_and_fetch(&glob->lock.writeCount,1)==1 && glob->lock.readCount==0)
                    break;
                __sync_sub_and_fetch(&glob->lock.writeCount,1);
            }
            Sleep(0);
        }
        glob=url_loadGlob;
        glob->doneId=request->id;
        for(int i=0;i<20;++i){
            if(glob->freeRequests[i]==nullptr){
                glob->freeRequests[i]=request;
                break;
            }
        }
        if(url.impl!=nullptr){
            WebM_Url_Close(&url);
            glob=url_loadGlob;
        }
    }
    __sync_sub_and_fetch(&glob->lock.writeCount,1);  // Sys_UnlockWrite
    __sync_sub_and_fetch(&url_loadLock.readCount,1);  // Sys_UnlockRead
}
#endif
