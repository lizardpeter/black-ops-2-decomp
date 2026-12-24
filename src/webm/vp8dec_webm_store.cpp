// WebM/vp8dec_webm.cpp, Store build (t6mp_msstore). The Xbox 360 client's MAP names the object (vp8dec_webm.obj)
// and its functions; the directory is made up. No PC build has symbols for it: the server has no video decoder.
//
// The movie player that replaced Bink in the Store build: a decode thread fills each playback's queue with VP8
// frames as planar YUV 4:2:0, and the render thread's WebM_FrameAllAutoFrames shows the ones that are due by
// uploading them into the playback's image. The image is one 8-bit texture 1.5 times the frame's width: Y on the
// left, U top right, V bottom right (the material's shader converts). On the console WebM_Frame hands the planes to
// Load_Texture; on PC it maps a dynamic texture and copies them.
#define T6_SOURCE "WebM/vp8dec_webm.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"
#include "t6_static.h"
#include "webm/video_capture_store.h"
#include <string.h>

// A decoded frame in a playback's queues (Dec_data on the console; the names here are made up)
struct webmFrame {
    webmFrame *next;
    long long time;          // milliseconds into the movie
    unsigned char *pixels;   // the Y plane; null for a frame that only advances the clock
    int uOffset;             // the U and V planes, from pixels
    int vOffset;
    int stride;              // of all three planes
    int width;
    int height;
    int clip;                // which file of a playlist the frame came from
};
static_assert(offsetof(webmFrame,time)==0x8 && offsetof(webmFrame,pixels)==0x10 && offsetof(webmFrame,uOffset)==0x18
    && offsetof(webmFrame,stride)==0x20 && offsetof(webmFrame,height)==0x28 && offsetof(webmFrame,clip)==0x2c,
    "Store webmFrame");

// The playback (webmPlayback on the console, 0xE9F8 bytes from WebM_OpenEx 140486B20). Only the fields this file
// uses are named; the names are made up, after the console's use of the same fields.
struct webmPlayback {
    webmPlayback *next;                    // in the list of open playbacks
    char name[0x2800];
    unsigned char unknown2808[0x3d];
    bool stopped;                          // 2845: at the end, or failed
    bool playing;                          // 2846: WebM_Play's !paused
    unsigned char unknown2847;
    int lastFrame;                         // 2848: shows frames up to this one; negative: follow the clock
    unsigned char unknown284C;
    bool manualFrames;                     // 284D: not advanced by WebM_FrameAllAutoFrames
#ifdef T6_STORE_SP
    unsigned char unknown284E[0x62];       // the campaign's has 0x18 bytes fewer here
#else
    unsigned char unknown284E[0x7a];
#endif
    GfxImage *image;                       // 28C8: where the frames are shown
    unsigned char unknown28D0[0x8];
    long long fixedTime;                   // 28D8: when not 0, the movie time to show instead of the clock's
    unsigned char unknown28E0[0xc];
    int clip;                              // 28EC: the clip of the last frame shown
    long long startTime;                   // 28F0: clock milliseconds at movie time 0; 0 until the first frame
    long long time;                        // 28F8: the movie time last used
    webmFrame *decoded;                    // 2900: decoded frames, oldest first
    webmFrame *freeFrames;                 // 2908
    webmFrame *shownFrames;                // 2910: the frame shown and the one before it
    int decodedCount;                      // 2918
    float frameTime;                       // 291C: the shown frame's time, seconds
    unsigned char unknown2920[0x4];
    int frameNum;                          // 2924: frames shown
    long long desiredTime;                 // 2928: WebM_SetDesiredTime's time, ms (0: none)
    long long desiredTolerance;            // 2930: how far the movie may drift from it, ms
    long long (*timeCallback)(webmPlayback *playback);         // 2938: when set, gives the movie time
    void (*clipCallback)(webmPlayback *playback,int clip);     // 2940: told when a new clip starts showing
    unsigned char unknown2948[0xe9ec-0x2948];
    FastCriticalSection lock;              // E9EC: the queues' lock (writers only, here)
    unsigned char unknownE9F4[0x4];
};
#ifdef T6_STORE_SP
static_assert(offsetof(webmPlayback,stopped)==0x2845 && offsetof(webmPlayback,lastFrame)==0x2848
    && offsetof(webmPlayback,manualFrames)==0x284d && offsetof(webmPlayback,image)==0x28b0
    && offsetof(webmPlayback,fixedTime)==0x28c0 && offsetof(webmPlayback,clip)==0x28d4
    && offsetof(webmPlayback,startTime)==0x28d8 && offsetof(webmPlayback,decoded)==0x28e8
    && offsetof(webmPlayback,decodedCount)==0x2900 && offsetof(webmPlayback,frameNum)==0x290c
    && offsetof(webmPlayback,desiredTime)==0x2910 && offsetof(webmPlayback,timeCallback)==0x2920
    && offsetof(webmPlayback,clipCallback)==0x2928 && offsetof(webmPlayback,lock)==0xe9d4
    && sizeof(webmPlayback)==0xe9e0,"webmPlayback (campaign)");
#else
static_assert(offsetof(webmPlayback,stopped)==0x2845 && offsetof(webmPlayback,lastFrame)==0x2848
    && offsetof(webmPlayback,manualFrames)==0x284d && offsetof(webmPlayback,image)==0x28c8
    && offsetof(webmPlayback,fixedTime)==0x28d8 && offsetof(webmPlayback,clip)==0x28ec
    && offsetof(webmPlayback,startTime)==0x28f0 && offsetof(webmPlayback,decoded)==0x2900
    && offsetof(webmPlayback,decodedCount)==0x2918 && offsetof(webmPlayback,frameNum)==0x2924
    && offsetof(webmPlayback,desiredTime)==0x2928 && offsetof(webmPlayback,timeCallback)==0x2938
    && offsetof(webmPlayback,clipCallback)==0x2940 && offsetof(webmPlayback,lock)==0xe9ec
    && sizeof(webmPlayback)==0xe9f8,"Store webmPlayback");
#endif

// D3D11_TEXTURE2D_DESC and D3D11_SHADER_RESOURCE_VIEW_DESC (a Texture2D view), as far as they are used here
struct WebM_Texture2DDesc {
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
static_assert(sizeof(WebM_Texture2DDesc)==0x2c,"D3D11_TEXTURE2D_DESC");
struct WebM_ShaderResourceViewDesc {
    unsigned int format;
    unsigned int viewDimension;
    unsigned int mostDetailedMip;
    unsigned int mipLevels;
    unsigned long long unused;
    unsigned char rest[0x10];
};
static_assert(sizeof(WebM_ShaderResourceViewDesc)==0x28,"D3D11_SHADER_RESOURCE_VIEW_DESC");
struct WebM_MappedSubresource {
    unsigned char *data;
    int rowPitch;
    int depthPitch;
};

extern CRITICAL_SECTION s_criticalSectionDxDevice;
long long Sys_PerformanceCounter();             // 14078B830 (name made up): QueryPerformanceCounter's count
extern float store_ticksPerMsec;                // 140A4A5C0 (name made up): performance counter ticks per millisecond
extern void *vp8HeapDec;                        // 1421E1F28: the decoder's dlmalloc space (WebM/WebM_heap.cpp)
T6_GLOBAL T6_THREAD void *webm_threadHeap;      // TLS +0x40 (name made up): the WebM heap this thread allocates from
extern FastCriticalSection webm_playbacksLock;  // 1441FC3C0 (names made up): the open playbacks' list and its lock
extern webmPlayback *webm_playbacks;            // 1441FC3D0
extern GfxImage *webm_cameraImage;              // 1441FC9F8 (name made up): where the PC camera's frame is shown

// WebM_heapSetDec (WebM/WebM_heap.cpp), inlined: the decoder's heap for this thread's allocations
static inline void WebM_heapSetDec()
{
#ifndef T6_STORE_SP  // the campaign's movies use no heap of their own per thread
    webm_threadHeap=vp8HeapDec;
#endif
}

// Sys_LockWrite / Sys_UnlockWrite (qcommon/threads_interlock.h), inlined
static inline void WebM_LockWrite(FastCriticalSection *section)
{
    for(;;){
        if(section->readCount==0){
            if(__sync_add_and_fetch(&section->writeCount,1)==1 && section->readCount==0)
                return;
            __sync_sub_and_fetch(&section->writeCount,1);
        }
        Sleep(0);
    }
}
static inline void WebM_UnlockWrite(FastCriticalSection *section)
{
    __sync_sub_and_fetch(&section->writeCount,1);
}

// The clock in whole milliseconds, as the Store build reads it here: divided by the ticks per millisecond truncated
// to an integer, zero below 1.0 (bugs.tsv B0094)
static inline long long WebM_Milliseconds()
{
    return static_cast<int>(Sys_PerformanceCounter()/static_cast<long long>(store_ticksPerMsec));
}

// 1404869E0 (name made up; Store only): makes the image's texture one the CPU can write, an 8-bit A8_UNORM dynamic
// texture at the image's size, unless it already is one. The image must have a texture already. The old view is
// released before the new one is made, and neither call's result is checked (bugs.tsv B0091).
void WebM_UpdateImageTexture(GfxImage *image)
{
    if(image==nullptr || image->texture.basemap==nullptr)
        return;
    void *resource;
    WebM_Texture2DDesc desc;
    T6_COM_CALL(image->texture.basemap,7,void(WINAPI *)(void *,void **),&resource);  // GetResource
    T6_COM_CALL(resource,10,void(WINAPI *)(void *,WebM_Texture2DDesc *),&desc);       // GetDesc
    T6_COM_CALL(resource,2,unsigned long(WINAPI *)(void *));                           // Release
    if(desc.cpuAccessFlags==0x10000 && desc.width==image->width && desc.height==image->height)
        return;
    if(image->texture.basemap!=nullptr)
        T6_COM_CALL(image->texture.basemap,2,unsigned long(WINAPI *)(void *));
    desc.width=image->width;
    desc.height=image->height;
    desc.cpuAccessFlags=0x10000;  // D3D11_CPU_ACCESS_WRITE
    desc.miscFlags=0;
    desc.mipLevels=1;
    desc.arraySize=1;
    desc.format=0x41;             // DXGI_FORMAT_A8_UNORM
    desc.sampleCount=1;
    desc.sampleQuality=0;
    desc.usage=2;                 // D3D11_USAGE_DYNAMIC
    desc.bindFlags=8;             // D3D11_BIND_SHADER_RESOURCE
    void *texture;
    do {
        T6_COM_CALL(DX(device),5,long(WINAPI *)(void *,const WebM_Texture2DDesc *,const void *,void **),&desc,nullptr,
            &texture);  // CreateTexture2D
    } while(alwaysfails);
    WebM_ShaderResourceViewDesc viewDesc;
    viewDesc.unused=0;
    viewDesc.format=desc.format;
    viewDesc.viewDimension=4;     // D3D11_SRV_DIMENSION_TEXTURE2D
    viewDesc.mostDetailedMip=0;
    viewDesc.mipLevels=0xffffffff;
    do {
        T6_COM_CALL(DX(device),7,long(WINAPI *)(void *,void *,const WebM_ShaderResourceViewDesc *,void *),texture,
            &viewDesc,image);  // CreateShaderResourceView, into image->texture
    } while(alwaysfails);
    T6_COM_CALL(texture,2,unsigned long(WINAPI *)(void *));
}

// 140486D00: shows the playback's frames that are due. Each frame taken off the queue is uploaded into the image
// (the last one uploaded stays), the movie's clock is kept in step with WebM_SetDesiredTime's time or the time
// callback, and a free-running movie that falls more than four seconds behind moves its start (by four seconds more
// than it is behind: bugs.tsv B0090). Always returns false. The Store build dropped the console's null check and
// reads the playback's flags when it is null (B0088), and doesn't check the texture's Map (B0089).
bool WebM_Frame(webmPlayback *playback)
{
    bool kept=false;  // the shown list's second frame has been dropped for the frames shown in this call
    if(playback!=nullptr){
        while(!playback->stopped){
            if(!playback->playing)
                goto paused;
            if(playback->lastFrame==playback->frameNum || playback->image==nullptr)
                break;
            if(playback->decoded==nullptr)
                return false;
            {
            const int clip=playback->decoded->clip;
            if(playback->clip!=clip){
                playback->clip=clip;
                playback->startTime=0;
                if(playback->clipCallback!=nullptr)
                    playback->clipCallback(playback,clip);
            }
            const long long now=WebM_Milliseconds();
            bool freeRunning=playback->fixedTime==0;
            long long time=freeRunning?now-playback->startTime:playback->fixedTime;
            const long long desired=playback->desiredTime;
            if(desired!=0){
                if(playback->startTime==0){
                    time=desired;
                    playback->startTime=now-desired;
                }
                const long long drift=time-desired;
                if((drift<0?-drift:drift)>=playback->desiredTolerance){
                    time=desired;
                    playback->startTime=now-desired;
                }
                freeRunning=false;
            }
            if(playback->timeCallback!=nullptr){
                time=playback->timeCallback(playback);
                freeRunning=false;
            }
            playback->time=time;
            const long long frameTime=playback->decoded->time;
            if(playback->lastFrame<0 && frameTime>time && playback->startTime!=0)
                return false;
            WebM_heapSetDec();
            WebM_LockWrite(&playback->lock);
            webmFrame *frame=playback->decoded;
            playback->decoded=frame->next;
            WebM_UnlockWrite(&playback->lock);
            if(frame->pixels==nullptr){
                WebM_LockWrite(&playback->lock);
                ++playback->frameNum;
                --playback->decodedCount;
                playback->frameTime=static_cast<float>(frameTime)*0.001f;
                frame->next=playback->freeFrames;
                playback->freeFrames=frame;
            }else{
                const int width=frame->width;
                playback->image->width=static_cast<unsigned short>(width/2+width);
                playback->image->height=static_cast<unsigned short>(frame->height);
                const unsigned char *y=frame->pixels;
                const unsigned char *u=frame->pixels+frame->uOffset;
                const unsigned char *v=frame->pixels+frame->vOffset;
                const int stride=frame->stride;
                EnterCriticalSection(&s_criticalSectionDxDevice);
                WebM_UpdateImageTexture(playback->image);
                void *resource;
                T6_COM_CALL(playback->image->texture.basemap,7,void(WINAPI *)(void *,void **),&resource);
                WebM_MappedSubresource mapped;
                T6_COM_CALL(DX(context),14,long(WINAPI *)(void *,void *,unsigned int,unsigned int,unsigned int,void *),
                    resource,0,4,0,&mapped);  // Map, D3D11_MAP_WRITE_DISCARD
                unsigned char *dest=mapped.data;
                const int pitch=mapped.rowPitch;
                for(int row=0,to=0,from=0;row<frame->height;++row,from+=stride,to+=pitch)
                    memcpy(dest+to,y+from,width);
                dest+=playback->image->width*2/3;
                for(int row=0,to=0,from=0;row<frame->height/2;++row,from+=stride,to+=pitch)
                    memcpy(dest+to,u+from,width/2);
                dest+=static_cast<int>((playback->image->height>>1)*pitch);
                for(int row=0,to=0,from=0;row<frame->height/2;++row,from+=stride,to+=pitch)
                    memcpy(dest+to,v+from,width/2);
                T6_COM_CALL(DX(context),15,void(WINAPI *)(void *,void *,unsigned int),resource,0);  // Unmap
                T6_COM_CALL(resource,2,unsigned long(WINAPI *)(void *));
                LeaveCriticalSection(&s_criticalSectionDxDevice);
                WebM_LockWrite(&playback->lock);
                ++playback->frameNum;
                --playback->decodedCount;
                playback->frameTime=static_cast<float>(frameTime)*0.001f;
                webmFrame *shown=playback->shownFrames;
                if(shown!=nullptr){
                    webmFrame *previous=shown->next;
                    if(kept){
                        if(previous!=nullptr){
                            // the frame shown earlier in this call goes back to the free list
                            shown->next=playback->freeFrames;
                            playback->freeFrames=playback->shownFrames;
                            frame->next=previous;
                            playback->shownFrames=frame;
                            goto unlock;
                        }
                    }else{
                        if(previous!=nullptr){
                            previous->next=playback->freeFrames;
                            playback->freeFrames=playback->shownFrames->next;
                        }
                        playback->shownFrames->next=nullptr;
                        kept=true;
                    }
                }
                frame->next=playback->shownFrames;
                playback->shownFrames=frame;
            }
        unlock:
            WebM_UnlockWrite(&playback->lock);
            if(playback->startTime==0)
                playback->startTime=now;
            else if(time-frameTime>4000 && freeRunning)
                playback->startTime=playback->startTime+4000+(time-frameTime);
            }
        }
    }
    if(playback->playing)  // B0088: also when playback is null
        return false;
paused:
    if(playback->startTime!=0)
        playback->startTime=static_cast<int>(WebM_Milliseconds())-static_cast<int>(playback->frameTime*1000.0f);
    return false;
}

// 140487390: the render thread's per-frame update (RB_SwapBuffers). WebM_camera_Frame (WebM/WebM_camera_pc.cpp)
// first, inlined: when the PC camera has a device and a frame buffer, the frame is copied into its image as BGRA, upright,
// with rows of width * 4 bytes rather than the mapped row pitch (bugs.tsv B0092). Then every open playback not
// advanced by hand shows its due frames.
void WebM_FrameAllAutoFrames()
{
    GfxImage *image=webm_cameraImage;
    if(webm_cameraPixels!=nullptr && image!=nullptr && webm_cameraPC!=nullptr && webm_cameraPC->deviceCount>0){
        EnterCriticalSection(&s_criticalSectionDxDevice);
        void *resource;
        T6_COM_CALL(image->texture.basemap,7,void(WINAPI *)(void *,void **),&resource);  // GetResource
        WebM_MappedSubresource mapped;
        if(T6_COM_CALL(DX(context),14,long(WINAPI *)(void *,void *,unsigned int,unsigned int,unsigned int,void *),
               resource,0,4,0,&mapped)>=0){  // Map, D3D11_MAP_WRITE_DISCARD
            const unsigned char *pixels=webm_cameraPixels;
            for(int row=0;row<image->height;++row){
                const unsigned char *from=pixels+static_cast<int>(image->width*row*3);
                unsigned char *to=mapped.data+static_cast<int>((image->height-row-1)*image->width*4);
                for(int x=0;x<image->width;++x){
                    to[0]=from[2];
                    to[1]=from[1];
                    to[2]=from[0];
                    to[3]=0xff;
                    to+=4;
                    from+=3;
                }
            }
            T6_COM_CALL(DX(context),15,void(WINAPI *)(void *,void *,unsigned int),resource,0);  // Unmap
        }
        T6_COM_CALL(resource,2,unsigned long(WINAPI *)(void *));
        LeaveCriticalSection(&s_criticalSectionDxDevice);
    }
    WebM_heapSetDec();
    __sync_add_and_fetch(&webm_playbacksLock.readCount,1);  // Sys_LockRead
    while(webm_playbacksLock.writeCount!=0)
        Sleep(0);
    for(webmPlayback *playback=webm_playbacks;playback!=nullptr;playback=playback->next){
        if(!playback->manualFrames)
            WebM_Frame(playback);
    }
    __sync_sub_and_fetch(&webm_playbacksLock.readCount,1);  // Sys_UnlockRead
}

// 1404879E0: fills the image with one colour (red, green and blue from 0 to 1) as YUV (BT.601, full range). The
// chroma values are clamped to 0..255 before 128 is added, so a negative U or V comes out as 128 and one above 127
// wraps (bugs.tsv B0093; the console does the same).
void WebM_Clear(GfxImage *image,float red,float green,float blue)
{
    int value=static_cast<int>(red*0x1.30faep+6f+green*0x1.2b5eb8p+7f+blue*0x1.d11eb8p+4f);
    const unsigned char yValue=value<0?0:(value>0xff?0xff:static_cast<unsigned char>(value));
    value=static_cast<int>(blue*127.5f-(red*0x1.5838bp+5f+green*0x1.51e3a8p+6f));
    const unsigned char uValue=static_cast<unsigned char>((value<0?0:(value>0xff?0xff:value))+0x80);
    value=static_cast<int>(red*127.5f-green*0x1.ab0fdp+6f-blue*0x1.4bc0c2p+4f);
    const unsigned char vValue=static_cast<unsigned char>((value<0?0:(value>0xff?0xff:value))+0x80);
    if(image==nullptr || image->texture.basemap==nullptr)
        return;
    WebM_UpdateImageTexture(image);
    EnterCriticalSection(&s_criticalSectionDxDevice);
    void *resource;
    T6_COM_CALL(image->texture.basemap,7,void(WINAPI *)(void *,void **),&resource);  // GetResource
    WebM_MappedSubresource mapped;
    if(T6_COM_CALL(DX(context),14,long(WINAPI *)(void *,void *,unsigned int,unsigned int,unsigned int,void *),
           resource,0,4,0,&mapped)<0){  // Map, D3D11_MAP_WRITE_DISCARD
        T6_COM_CALL(resource,2,unsigned long(WINAPI *)(void *));
        LeaveCriticalSection(&s_criticalSectionDxDevice);
        return;
    }
    unsigned char *dest=mapped.data;
    const int pitch=mapped.rowPitch;
    const int lumaWidth=image->width*2/3;
    for(int row=0,to=0;row<image->height;++row,to+=pitch)
        memset(dest+to,yValue,lumaWidth);
    dest+=lumaWidth;
    for(int row=0,to=0;row<(image->height>>1);++row,to+=pitch)
        memset(dest+to,uValue,lumaWidth/2);
    dest+=image->height*pitch/2;
    for(int row=0,to=0;row<(image->height>>1);++row,to+=pitch)
        memset(dest+to,vValue,lumaWidth/2);
    T6_COM_CALL(DX(context),15,void(WINAPI *)(void *,void *,unsigned int),resource,0);  // Unmap
    T6_COM_CALL(resource,2,unsigned long(WINAPI *)(void *));
    LeaveCriticalSection(&s_criticalSectionDxDevice);
}
#endif
