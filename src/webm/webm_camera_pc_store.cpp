// WebM/WebM_camera_pc.cpp, Store build (t6mp_msstore). The server's PDB lists the file but compiles nothing from it;
// the Xbox 360 client's MAP has the console side (WebM_camera_xbox: WebM_camera_Init, WebM_camera_Enable,
// WebM_camera_Frame, ...). On PC the camera is a DirectShow graph (VideoCapture, webm/video_capture_store.h): the
// first capture device through a sample grabber into a null renderer.
#define T6_SOURCE "WebM/WebM_camera_pc.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"
#include "webm/video_capture_store.h"
#include <stddef.h>
#include <string.h>

// AM_MEDIA_TYPE, as far as it is read here
struct WebM_MediaType {
    unsigned char majorType[0x10];
    unsigned char subType[0x10];
    int fixedSizeSamples;
    int temporalCompression;
    unsigned int sampleSize;
    unsigned char formatType[0x10];    // 2C: a GUID
    unsigned int pad3C;
    void *unknown;
    unsigned int formatSize;
    unsigned int pad4C;
    unsigned char *format;             // 50: a VIDEOINFOHEADER for FORMAT_VideoInfo
};
static_assert(offsetof(WebM_MediaType,formatType)==0x2c && offsetof(WebM_MediaType,format)==0x50
    && sizeof(WebM_MediaType)==0x58,"AM_MEDIA_TYPE");

// D3D11_TEXTURE2D_DESC and D3D11_SHADER_RESOURCE_VIEW_DESC (a Texture2D view), as far as they are used here
struct WebM_CameraTextureDesc {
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
static_assert(sizeof(WebM_CameraTextureDesc)==0x2c,"D3D11_TEXTURE2D_DESC");
struct WebM_CameraViewDesc {
    unsigned int format;
    unsigned int viewDimension;
    unsigned int mostDetailedMip;
    unsigned int mipLevels;
    unsigned long long unused;
    unsigned char rest[0x10];
};
static_assert(sizeof(WebM_CameraViewDesc)==0x28,"D3D11_SHADER_RESOURCE_VIEW_DESC");

void operator delete[](void *p,size_t size) noexcept;
extern "C" const unsigned long long PIN_CATEGORY_CAPTURE[2];  // 1408DAE10 (strmiids)
extern "C" const unsigned long long MEDIATYPE_Video[2];       // 1408DAD80
extern "C" const unsigned long long FORMAT_VideoInfo[2];      // 1408DAE00
extern const void *const store_videoCaptureCallbackHandlerVftable[];  // 140977480 (name made up)
extern GfxImage *webm_cameraImage;     // 1441FC9F8 (names made up): where the camera's frame is shown
extern int webm_cameraWidth;           // 1441FC9DC: the frame's size, from the connected media type
extern int webm_cameraHeight;          // 1441FCA00
Material *Material_RegisterHandle(const char *name,int imageTrack,bool errorIfMissing,int waitTime);
void VideoCaptureDevice_Free(VideoCaptureDevice *device);  // 140490410 (name made up): frees the two names

// 140490A30: shows the camera in the material's first image. The first device is wired into the graph (the one wired
// before, if any, is taken out and both filters put back first, and a running graph is stopped and restarted), the
// graph is run, and the image takes the connected format's size as a CPU-writable RGBA texture, with a frame buffer
// of 3 bytes a pixel for the capture callback. If the graph won't run the camera is deleted, without releasing any
// of its DirectShow objects (bugs.tsv B0099). The connected media type's format block is never freed (B0100).
// Always returns false, success or not (B0098): the Lua UI's WebM_camera_Enable reports failure either way.
bool WebM_camera_Enable(const char *materialName)
{
    VideoCapture *camera=webm_cameraPC;
    if(camera==nullptr || camera->deviceCount<=0)
        return false;
    Material *material=*materialName?Material_RegisterHandle(materialName,3,true,-1):rgp.defaultMaterial;
    camera=webm_cameraPC;
    if(material==nullptr)
        return false;
    GfxImage *image=material->textureTable->image;
    if(image==nullptr || image->width==1)
        return false;
    VideoCaptureDevice *device=camera->devices;
    const bool wasRunning=camera->running;
    long long start=0x7fffffffffffffffLL;
    long long stop=0x7fffffffffffffffLL;
    if(camera->current!=device && device->filter!=nullptr){
        if(wasRunning && T6_COM_CALL(camera->control,15,long(WINAPI *)(void *))>=0)  // IMediaControl::StopWhenReady
            camera->running=false;
        if(camera->current!=nullptr){
            T6_COM_CALL(camera->graph,4,long(WINAPI *)(void *,void *),camera->current->filter);  // RemoveFilter
            T6_COM_CALL(camera->graph,4,long(WINAPI *)(void *,void *),camera->grabberFilter);
            T6_COM_CALL(camera->graph,3,long(WINAPI *)(void *,void *,const wchar_t *),camera->grabberFilter,
                L"Sample Grabber");  // AddFilter
            T6_COM_CALL(camera->graph,3,long(WINAPI *)(void *,void *,const wchar_t *),camera->current->filter,
                camera->current->friendlyName);
        }
        start=0;
        camera->current=device;
        if(T6_COM_CALL(camera->captureBuilder,7,long(WINAPI *)(void *,const void *,const void *,void *,void *,void *),
               PIN_CATEGORY_CAPTURE,MEDIATYPE_Video,device->filter,camera->grabberFilter,camera->nullRenderer)==0
            && T6_COM_CALL(camera->captureBuilder,8,long(WINAPI *)(void *,const void *,const void *,void *,
                   long long *,long long *,unsigned short,unsigned short),
                   PIN_CATEGORY_CAPTURE,MEDIATYPE_Video,camera->current->filter,&start,&stop,1,2)>=0  // ControlStream
            && wasRunning && T6_COM_CALL(camera->control,7,long(WINAPI *)(void *))>=0)  // Run
            camera->running=true;
        camera=webm_cameraPC;
    }
    if(T6_COM_CALL(camera->control,7,long(WINAPI *)(void *))<0){  // Run
        // the camera's destructor, inlined: only the callback handler and the devices' names are freed
        VideoCapture *dead=webm_cameraPC;
        if(dead!=nullptr){
            if(dead->handler!=nullptr){
                *static_cast<const void *const **>(dead->handler)=store_videoCaptureCallbackHandlerVftable;
                operator delete(dead->handler,0x18);
            }
            if(dead->devices!=nullptr){
                size_t *block=reinterpret_cast<size_t *>(dead->devices)-1;
                VideoCaptureDevice *entry=dead->devices+*block;
                for(size_t left=*block;left!=0;--left)
                    VideoCaptureDevice_Free(--entry);
                operator delete[](block,*block*sizeof(VideoCaptureDevice)+8);
            }
            operator delete(dead,sizeof(VideoCapture));
        }
        unsigned char *pixels=webm_cameraPixels;
        webm_cameraPC=nullptr;
        operator delete(pixels,0);  // the frame buffer, from new[], freed with the sized delete (B0101)
        webm_cameraPixels=nullptr;
        return false;
    }
    camera->running=true;
    WebM_MediaType type;
    if(T6_COM_CALL(webm_cameraPC->grabber,5,long(WINAPI *)(void *,WebM_MediaType *),&type)!=0)  // GetConnectedMediaType
        return false;
    unsigned long long formatType[2];
    memcpy(formatType,type.formatType,sizeof(formatType));
    if(formatType[0]==FORMAT_VideoInfo[0] && formatType[1]==FORMAT_VideoInfo[1]){
        // VIDEOINFOHEADER: bmiHeader.biWidth at 0x34, biHeight at 0x38 (their low 16 bits)
        image->width=*reinterpret_cast<unsigned short *>(type.format+0x34);
        webm_cameraWidth=image->width;
        image->height=*reinterpret_cast<unsigned short *>(type.format+0x38);
        webm_cameraHeight=image->height;
    }
    void *resource;
    WebM_CameraTextureDesc desc;
    T6_COM_CALL(image->texture.basemap,7,void(WINAPI *)(void *,void **),&resource);  // GetResource
    T6_COM_CALL(resource,10,void(WINAPI *)(void *,WebM_CameraTextureDesc *),&desc);   // GetDesc
    T6_COM_CALL(resource,2,unsigned long(WINAPI *)(void *));                           // Release
    if(desc.cpuAccessFlags!=0x10000 || desc.width!=image->width || desc.height!=image->height){
        if(image->texture.basemap!=nullptr)
            T6_COM_CALL(image->texture.basemap,2,unsigned long(WINAPI *)(void *));
        desc.miscFlags=0;
        desc.width=image->width;
        desc.height=image->height;
        desc.mipLevels=1;
        desc.arraySize=1;
        desc.format=0x1c;             // DXGI_FORMAT_R8G8B8A8_UNORM
        desc.sampleCount=1;
        desc.sampleQuality=0;
        desc.usage=2;                 // D3D11_USAGE_DYNAMIC
        desc.bindFlags=8;             // D3D11_BIND_SHADER_RESOURCE
        desc.cpuAccessFlags=0x10000;  // D3D11_CPU_ACCESS_WRITE
        void *texture;
        do {
            T6_COM_CALL(DX(device),5,long(WINAPI *)(void *,const WebM_CameraTextureDesc *,const void *,void **),&desc,
                nullptr,&texture);  // CreateTexture2D
        } while(alwaysfails);
        WebM_CameraViewDesc viewDesc;
        viewDesc.format=desc.format;
        viewDesc.viewDimension=4;     // D3D11_SRV_DIMENSION_TEXTURE2D
        viewDesc.mostDetailedMip=0;
        viewDesc.unused=0;
        viewDesc.mipLevels=0xffffffff;
        do {
            T6_COM_CALL(DX(device),7,long(WINAPI *)(void *,void *,const WebM_CameraViewDesc *,void *),texture,
                &viewDesc,image);  // CreateShaderResourceView, into image->texture
        } while(alwaysfails);
        T6_COM_CALL(texture,2,unsigned long(WINAPI *)(void *));
    }
    operator delete(webm_cameraPixels,0);  // as above (B0101)
    webm_cameraPixels=static_cast<unsigned char *>(operator new[](webm_cameraHeight*webm_cameraWidth*3));
    webm_cameraImage=image;
    return false;
}
#endif
