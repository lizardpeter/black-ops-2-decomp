// WebM/WebM_capture_pc.cpp, Store build (t6mp_msstore). The file name is made up: no PC build has symbols for
// this code. The server's PDB lists WebM/WebM_camera_pc.cpp but compiles nothing from it; the Xbox 360 client's
// MAP has the same feature's console side (vp8enc_webm.obj: WebM_add_frame, the WebMRTEnc_* streamer threads;
// threads.obj: Sys_InitWebMStreamingEvent, Sys_WaitForWebMStreamingEvent, Sys_SetWebMStreamingEvent).
//
// The livestream's frame grab: the render thread draws the resolved scene into a capture target at the stream's
// size and copies it to one of two staging textures; a capture thread waits for that, maps the staging texture,
// converts BGRA to planar YUV 4:2:0 and hands the planes to the encoder.
#define T6_SOURCE "WebM/WebM_capture_pc.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"
#include "gfx_d3d/r_pipeline_state_store.h"
#include "webm/webm_capture_store.h"
#include <string.h>

extern int store_webmCaptureWidth;              // 144261AF0 (names made up): the stream's frame size
extern int store_webmCaptureHeight;             // 144261B64
extern void *store_webmCaptureVertexShader;     // 144261B00
extern void *store_webmCapturePixelShader;      // 144261B08
extern void *store_webmCaptureVertexBuffer;     // 144261B10
extern void *store_webmCaptureInputLayout;      // 144261B18
extern void *store_webmCaptureBlendState;       // 144261B20
extern void *store_webmCaptureDepthState;       // 144261B28
extern void *store_webmCaptureRasterState;      // 144261B30
extern void *store_webmCaptureTexture;          // 144261B38: the capture target's texture
extern void *store_webmCaptureStaging[2];       // 144261B40: CPU-readable copies, by frame parity
extern void *store_webmCaptureView;             // 144261B50: the capture target's render target view
extern int store_webmCaptureFrameCount;         // 144261B58
extern HANDLE store_webmStreamingEvent;         // 1421ED5E8: Sys_*WebMStreamingEvent's event
extern const unsigned char store_webmCaptureVertexShaderCode[0x234];  // 140906140
extern const unsigned char store_webmCapturePixelShaderCode[0x40c];   // 140906380

// D3D11_TEXTURE2D_DESC and D3D11_RENDER_TARGET_VIEW_DESC, as far as they are filled here
struct StoreTexture2DDesc {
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
static_assert(sizeof(StoreTexture2DDesc)==0x2c,"D3D11_TEXTURE2D_DESC");
struct StoreRenderTargetViewDesc {
    unsigned int format;
    unsigned int viewDimension;
    unsigned int mipSlice;
    unsigned int pad[2];
};

// 1404B0E60 (name made up): the capture target and its two staging copies at the stream's size, made once; the
// frame count starts again every time
void WebM_Capture_CreateTargets()
{
    if(store_webmCaptureView==nullptr){
        StoreTexture2DDesc desc;
        desc.width=static_cast<unsigned int>(store_webmCaptureWidth);
        desc.height=static_cast<unsigned int>(store_webmCaptureHeight);
        desc.mipLevels=1;
        desc.arraySize=1;
        desc.format=0x1c;  // DXGI_FORMAT_R8G8B8A8_UNORM
        desc.sampleCount=1;
        desc.sampleQuality=0;
        desc.bindFlags=0x20;  // D3D11_BIND_RENDER_TARGET
        desc.cpuAccessFlags=0;
        desc.miscFlags=0;
        desc.usage=0;
        T6_COM_CALL(DX(device),5,long(WINAPI *)(void *,const StoreTexture2DDesc *,const void *,void **),&desc,nullptr,
            &store_webmCaptureTexture);  // CreateTexture2D
        desc.usage=3;  // D3D11_USAGE_STAGING
        desc.bindFlags=0;
        desc.cpuAccessFlags=0x20000;  // D3D11_CPU_ACCESS_READ
        T6_COM_CALL(DX(device),5,long(WINAPI *)(void *,const StoreTexture2DDesc *,const void *,void **),&desc,nullptr,
            &store_webmCaptureStaging[0]);
        T6_COM_CALL(DX(device),5,long(WINAPI *)(void *,const StoreTexture2DDesc *,const void *,void **),&desc,nullptr,
            &store_webmCaptureStaging[1]);
        StoreRenderTargetViewDesc viewDesc;
        viewDesc.pad[0]=0;
        viewDesc.pad[1]=0;
        viewDesc.format=0x1c;
        viewDesc.viewDimension=4;  // D3D11_RTV_DIMENSION_TEXTURE2D
        viewDesc.mipSlice=0;
        T6_COM_CALL(DX(device),9,long(WINAPI *)(void *,void *,const StoreRenderTargetViewDesc *,void **),
            store_webmCaptureTexture,&viewDesc,&store_webmCaptureView);  // CreateRenderTargetView
    }
    store_webmCaptureFrameCount=0;
}

// Inlined in WebMRTEnc_DisableAsync (14048FD20): what WebM_Capture_CreateTargets made. The next capture makes it again.
void WebM_Capture_ReleaseTargets()
{
    if(store_webmCaptureTexture!=nullptr){
        T6_COM_CALL(store_webmCaptureTexture,2,unsigned long(WINAPI *)(void *));  // Release
        store_webmCaptureTexture=nullptr;
    }
    if(store_webmCaptureStaging[0]!=nullptr){
        T6_COM_CALL(store_webmCaptureStaging[0],2,unsigned long(WINAPI *)(void *));  // Release
        store_webmCaptureStaging[0]=nullptr;
    }
    if(store_webmCaptureStaging[1]!=nullptr){
        T6_COM_CALL(store_webmCaptureStaging[1],2,unsigned long(WINAPI *)(void *));  // Release
        store_webmCaptureStaging[1]=nullptr;
    }
    if(store_webmCaptureView!=nullptr){
        T6_COM_CALL(store_webmCaptureView,2,unsigned long(WINAPI *)(void *));  // Release
        store_webmCaptureView=nullptr;
    }
}

// 1404B0F70 (name made up): the capture draw's shaders, full-screen quad, input layout and states, and the event
// the capture thread waits on (Sys_InitWebMStreamingEvent, inlined)
void WebM_Capture_Init()
{
    T6_COM_CALL(DX(device),12,long(WINAPI *)(void *,const void *,size_t,void *,void **),
        store_webmCaptureVertexShaderCode,sizeof(store_webmCaptureVertexShaderCode),nullptr,&store_webmCaptureVertexShader);
    T6_COM_CALL(DX(device),15,long(WINAPI *)(void *,const void *,size_t,void *,void **),
        store_webmCapturePixelShaderCode,sizeof(store_webmCapturePixelShaderCode),nullptr,&store_webmCapturePixelShader);
    // a quad over the target: position, then texture coordinate
    alignas(16) float vertices[20]={
        -1.0f,-1.0f,1.0f,0.0f,1.0f,
        -1.0f,1.0f,1.0f,0.0f,0.0f,
        1.0f,-1.0f,1.0f,1.0f,1.0f,
        1.0f,1.0f,1.0f,1.0f,0.0f,
    };
    struct {
        unsigned int byteWidth;
        unsigned int usage;
        unsigned int bindFlags;
        unsigned int cpuAccessFlags;
        unsigned int miscFlags;
        unsigned int structureByteStride;  // not set by the Store
    } bufferDesc;
    bufferDesc.byteWidth=0x50;
    bufferDesc.usage=0;
    bufferDesc.bindFlags=1;  // D3D11_BIND_VERTEX_BUFFER
    bufferDesc.cpuAccessFlags=0;
    bufferDesc.miscFlags=0;
    struct {
        const void *sysMem;
        unsigned int pitch;
        unsigned int slicePitch;
    } initial;
    initial.sysMem=vertices;
    initial.pitch=0;
    initial.slicePitch=0;
    T6_COM_CALL(DX(device),3,long(WINAPI *)(void *,const void *,const void *,void **),&bufferDesc,&initial,
        &store_webmCaptureVertexBuffer);  // CreateBuffer
    D3D11_INPUT_ELEMENT_DESC elements[2];
    elements[0].SemanticName="POSITION";
    elements[0].SemanticIndex=0;
    elements[0].Format=6;  // DXGI_FORMAT_R32G32B32_FLOAT
    elements[0].InputSlot=0;
    elements[0].AlignedByteOffset=0;
    elements[0].InputSlotClass=0;
    elements[0].InstanceDataStepRate=0;
    elements[1].SemanticName="TEXTURE";
    elements[1].SemanticIndex=0;
    elements[1].Format=0x10;  // DXGI_FORMAT_R32G32_FLOAT
    elements[1].InputSlot=0;
    elements[1].AlignedByteOffset=0xc;
    elements[1].InputSlotClass=0;
    elements[1].InstanceDataStepRate=0;
    T6_COM_CALL(DX(device),11,long(WINAPI *)(void *,const D3D11_INPUT_ELEMENT_DESC *,unsigned int,const void *,size_t,void **),
        elements,2u,store_webmCaptureVertexShaderCode,sizeof(store_webmCaptureVertexShaderCode),
        &store_webmCaptureInputLayout);  // CreateInputLayout
    unsigned char blendDesc[0x108];
    memset(blendDesc,0,sizeof(blendDesc));
    blendDesc[0x24]=0xf;  // RenderTarget[0].RenderTargetWriteMask: all
    T6_COM_CALL(DX(device),20,long(WINAPI *)(void *,const void *,void **),blendDesc,&store_webmCaptureBlendState);
    unsigned int depthDesc[13]={};
    depthDesc[2]=8;  // DepthFunc: D3D11_COMPARISON_ALWAYS; depth and stencil off
    T6_COM_CALL(DX(device),21,long(WINAPI *)(void *,const void *,void **),depthDesc,&store_webmCaptureDepthState);
    struct {
        unsigned int fillMode;
        unsigned int cullMode;
        int frontCounterClockwise;
        int depthBias;
        float depthBiasClamp;
        float slopeScaledDepthBias;
        int depthClipEnable;
        int scissorEnable;
        int multisampleEnable;
        int antialiasedLineEnable;
    } rasterDesc;
    rasterDesc.slopeScaledDepthBias=1.0f;
    rasterDesc.cullMode=1;  // D3D11_CULL_NONE
    rasterDesc.frontCounterClockwise=0;
    rasterDesc.depthBias=0;
    rasterDesc.depthBiasClamp=0.0f;
    rasterDesc.multisampleEnable=0;
    rasterDesc.antialiasedLineEnable=0;
    rasterDesc.fillMode=3;  // D3D11_FILL_SOLID
    rasterDesc.depthClipEnable=0;
    rasterDesc.scissorEnable=0;
    T6_COM_CALL(DX(device),22,long(WINAPI *)(void *,const void *,void **),&rasterDesc,&store_webmCaptureRasterState);
    store_webmStreamingEvent=CreateEventA(nullptr,0,0,nullptr);
}

long long Sys_PerformanceCounter();             // 14078B830 (name made up): QueryPerformanceCounter's count
extern float store_ticksPerMsec;                // 140A4A5C0 (name made up): performance counter ticks per millisecond
extern int store_webmCaptureFps;                // 140A678D8 (name made up): 24, the frame rate the thread paces to
extern bool store_webmCaptureStop;              // 1421E45C4 (names made up): ends the capture thread
extern bool store_webmCaptureUnpaced;           // 14421181C: grab frames as fast as they come
extern bool store_webmCaptureUnpacedSeen;       // 14421181D: set by the thread once it grabbed a frame unpaced
extern bool store_1421E2467;
extern int store_webmCaptureFrame;              // 144261AFC: the frame being captured; its parity picks the staging copy
extern unsigned char *store_webmYPlane;         // 1421ED5D0: the frame's planes, YUV 4:2:0
extern unsigned char *store_webmUPlane;         // 1421ED5D8
extern unsigned char *store_webmVPlane;         // 1421ED5E0
extern void (*store_webmAddFrame)(unsigned char *y,unsigned char *u,unsigned char *v,int width,int chromaWidth,
    int frame);                                 // 1421E45C8: the encoder's frame input (WebM_add_frame on the console)

// 1404B11E0 (name made up): the capture thread. Paced to store_webmCaptureFps unless unpaced, it waits for the
// render thread's copy (Sys_WaitForWebMStreamingEvent, inlined), maps the staging texture and splits it into the
// planes: the capture shader writes Y, U and V into red, green and blue, and each U and V sample is the four
// pixels' sum (the shader has already divided them). The source is read with a pitch of width * 4, not the mapped
// row pitch (bugs.tsv B0086). Two unused parameters (it runs as a job's callback).
int WebM_Capture_Thread(void *unused0,void *unused1)
{
    (void)unused0;
    (void)unused1;
    long long start=Sys_PerformanceCounter();
    while(!store_webmCaptureStop){
        const float frameMsec=1000.0f/static_cast<float>(store_webmCaptureFps);
        const long long now=Sys_PerformanceCounter();
        const float elapsedMsec=static_cast<float>(static_cast<unsigned long long>(now-start))/store_ticksPerMsec;
        if(!store_webmCaptureUnpaced&&elapsedMsec<frameMsec)
            Sleep(static_cast<DWORD>(static_cast<long long>(frameMsec-elapsedMsec)));
        start=Sys_PerformanceCounter();
        WaitForSingleObject(store_webmStreamingEvent,0xffffffffu);
        EnterCriticalSection(&s_criticalSectionDxDevice);
        struct {
            unsigned char *pData;
            unsigned int rowPitch;
            unsigned int depthPitch;
        } mapped;
        T6_COM_CALL(DX(context),14,long(WINAPI *)(void *,void *,unsigned int,unsigned int,unsigned int,void *),
            store_webmCaptureStaging[store_webmCaptureFrame&1],0u,1u,0u,&mapped);  // Map, D3D11_MAP_READ
        unsigned char *const pixels=mapped.pData;
        unsigned char *u=store_webmUPlane;
        unsigned char *v=store_webmVPlane;
        if(store_webmCaptureHeight>0){
            const int width=store_webmCaptureWidth;
            unsigned char *yRow=store_webmYPlane;
            int nextRowIndex=width;      // the second row's first Y sample
            int nextRowOffset=width*4;   // and its first pixel
            for(int y=0;y<store_webmCaptureHeight;y+=2){
                if(static_cast<long long>(width)>0){
                    unsigned char *const yPlane=store_webmYPlane;
                    unsigned char *out=yRow;
                    int src1=nextRowOffset;
                    int dst1=nextRowIndex;
                    for(unsigned long long pairs=(static_cast<unsigned long long>(static_cast<long long>(width)-1)>>1)+1;
                        pairs!=0;--pairs){
                        const int src0=src1-width*4;
                        out[0]=pixels[src0];
                        out[1]=pixels[src0+4];
                        yPlane[dst1]=pixels[src1];
                        yPlane[dst1+1]=pixels[src1+4];
                        *u++=static_cast<unsigned char>(pixels[src1+5]+pixels[src1+1]+pixels[src0+5]+pixels[src0+1]);
                        *v++=static_cast<unsigned char>(pixels[src1+6]+pixels[src1+2]+pixels[src0+6]+pixels[src0+2]);
                        out+=2;
                        src1+=8;
                        dst1+=2;
                    }
                }
                yRow+=static_cast<long long>(width*2);
                nextRowIndex+=width*2;
                nextRowOffset+=width*8;
            }
        }
        T6_COM_CALL(DX(context),15,void(WINAPI *)(void *,void *,unsigned int),
            store_webmCaptureStaging[store_webmCaptureFrame&1],0u);  // Unmap
        LeaveCriticalSection(&s_criticalSectionDxDevice);
        if(store_webmCaptureUnpaced)
            store_webmCaptureUnpacedSeen=true;
        store_webmAddFrame(store_webmYPlane,store_webmUPlane,store_webmVPlane,store_webmCaptureWidth,
            store_webmCaptureWidth/2,store_webmCaptureFrame);
    }
    store_1421E2467=false;
    store_webmCaptureStop=false;
    return 0;
}

// 1404B11A0: the job that runs the capture thread (the module's name, 140979CC0, is yuv420_capture; callbacks are named
// after their module, as in r_workercmds.cpp). It returns only when the capture ends, so it holds one of the job
// queue's workers all that time (bugs.tsv B0235).
int yuv420_captureCallback(jqBatch *batch)
{
    const int result=WebM_Capture_Thread(batch,nullptr);
    if(result==0){
        const jqWorkerCmd *workerCmd=nullptr;
        memcpy(&workerCmd,&batch->ParamData[0],sizeof(workerCmd));
        if(workerCmd->dataSize>0xd0u)
            jqFreeBatchData(batch->Input);
    }
    return result;
}

// 1404B15A0  threads.cpp (Xbox 360 client MAP: Sys_SetWebMStreamingEvent)
void Sys_SetWebMStreamingEvent()
{
    SetEvent(store_webmStreamingEvent);
}

extern int store_webmCaptureSkip;               // 144261AF4 (names made up): frames since the last unpaced grab
extern int store_webmCaptureInterval;           // 144261B60: grab every this many frames while unpaced

static void Store_ReleaseIfSet(void *object)
{
    if(object!=nullptr)
        T6_COM_CALL(object,2,unsigned long(WINAPI *)(void *));  // Release
}

// 1404B15B0 (name made up): the render thread's part, once a frame while the stream runs. The frame buffer is
// copied into the scene image (target 7), drawn with the capture shader into the capture target at the stream's
// size and copied to a staging texture; from the second frame on the capture thread is told which one to map
// (Sys_SetWebMStreamingEvent, inlined). The immediate context's state is read out first and set back after. Unpaced,
// a frame is grabbed every store_webmCaptureInterval frames once the thread has taken the last one; paced, only
// while store_webmCaptureUnpacedSeen is set. The topology goes back to a triangle list, the renderer's standing one
// (R_InitContext and every worker command buffer set it), rather than what was read; the shaders' class instances are
// read but there are none to release or pass back (the game's shaders use no class linkage). bugs.tsv B0087 (kept).
void WebM_Capture_Frame()
{
    if(!store_1421E2467)
        return;
    if(store_webmCaptureUnpaced){
        ++store_webmCaptureSkip;
        if(store_webmCaptureSkip<store_webmCaptureInterval)
            return;
        store_webmCaptureSkip=0;
        if(!store_webmCaptureUnpacedSeen){
            // wait for the capture thread, with the device's lock let go
            bool unpaced=store_webmCaptureUnpaced;
            for(;;){
                if(!unpaced)
                    return;
                LeaveCriticalSection(&s_criticalSectionDxDevice);
                Sleep(1);
                EnterCriticalSection(&s_criticalSectionDxDevice);
                if(store_webmCaptureUnpacedSeen)
                    break;
                unpaced=store_webmCaptureUnpaced;
            }
        }
        store_webmCaptureUnpacedSeen=false;
    }else if(!store_webmCaptureUnpacedSeen){
        return;
    }
    void *const context=DX(context);
    void *savedRenderTarget,*savedDepthStencil,*savedTexture,*savedVertexShader,*savedPixelShader,*savedSampler;
    void *savedRasterState,*savedDepthState,*savedBlendState,*savedInputLayout;
    void *vertexClassInstance,*pixelClassInstance;
    unsigned int vertexClassCount=1;
    unsigned int pixelClassCount=1;
    unsigned int viewportCount=1;
    unsigned int stencilRef,sampleMask;
    float blendFactor[4];
    float savedViewports[6*16];
    T6_COM_CALL(context,89,void(WINAPI *)(void *,unsigned int,void **,void **),1u,&savedRenderTarget,&savedDepthStencil);  // OMGetRenderTargets
    T6_COM_CALL(context,73,void(WINAPI *)(void *,unsigned int,unsigned int,void **),0u,1u,&savedTexture);  // PSGetShaderResources
    T6_COM_CALL(context,76,void(WINAPI *)(void *,void **,void **,unsigned int *),&savedVertexShader,&vertexClassInstance,&vertexClassCount);  // VSGetShader
    T6_COM_CALL(context,74,void(WINAPI *)(void *,void **,void **,unsigned int *),&savedPixelShader,&pixelClassInstance,&pixelClassCount);  // PSGetShader
    T6_COM_CALL(context,75,void(WINAPI *)(void *,unsigned int,unsigned int,void **),0u,1u,&savedSampler);  // PSGetSamplers
    T6_COM_CALL(context,94,void(WINAPI *)(void *,void **),&savedRasterState);  // RSGetState
    T6_COM_CALL(context,92,void(WINAPI *)(void *,void **,unsigned int *),&savedDepthState,&stencilRef);  // OMGetDepthStencilState
    T6_COM_CALL(context,91,void(WINAPI *)(void *,void **,float *,unsigned int *),&savedBlendState,blendFactor,&sampleMask);  // OMGetBlendState
    T6_COM_CALL(context,78,void(WINAPI *)(void *,void **),&savedInputLayout);  // IAGetInputLayout
    T6_COM_CALL(context,95,void(WINAPI *)(void *,unsigned int *,float *),&viewportCount,savedViewports);  // RSGetViewports
    unsigned int offset=0;
    unsigned int stride=0x14;
    // the frame buffer into the scene image
    void *frameBuffer;
    void *sceneTexture;
    T6_COM_CALL(store_renderTargets[2].colorView,7,void(WINAPI *)(void *,void **),&frameBuffer);  // GetResource
    T6_COM_CALL(store_renderTargets[7].image->texture.basemap,7,void(WINAPI *)(void *,void **),&sceneTexture);
    T6_COM_CALL(DX(context),47,void(WINAPI *)(void *,void *,void *),sceneTexture,frameBuffer);  // CopyResource
    T6_COM_CALL(sceneTexture,2,unsigned long(WINAPI *)(void *));
    T6_COM_CALL(frameBuffer,2,unsigned long(WINAPI *)(void *));
    // the scene image through the capture shader into the capture target
    float viewport[6];
    viewport[0]=0.0f;
    viewport[1]=0.0f;
    viewport[2]=static_cast<float>(store_webmCaptureWidth);
    viewport[4]=0.0f;
    viewport[5]=1.0f;
    viewport[3]=static_cast<float>(store_webmCaptureHeight);
    T6_COM_CALL(DX(context),44,void(WINAPI *)(void *,unsigned int,const float *),1u,viewport);  // RSSetViewports
    T6_COM_CALL(DX(context),33,void(WINAPI *)(void *,unsigned int,void *const *,void *),1u,&store_webmCaptureView,nullptr);  // OMSetRenderTargets
    T6_COM_CALL(DX(context),8,void(WINAPI *)(void *,unsigned int,unsigned int,void *const *),0u,1u,
        reinterpret_cast<void *const *>(&store_renderTargets[7].image->texture.basemap));  // PSSetShaderResources
    T6_COM_CALL(DX(context),11,void(WINAPI *)(void *,void *,void *,unsigned int),store_webmCaptureVertexShader,nullptr,0u);  // VSSetShader
    T6_COM_CALL(DX(context),9,void(WINAPI *)(void *,void *,void *,unsigned int),store_webmCapturePixelShader,nullptr,0u);  // PSSetShader
    T6_COM_CALL(DX(context),43,void(WINAPI *)(void *,void *),store_webmCaptureRasterState);  // RSSetState
    T6_COM_CALL(DX(context),36,void(WINAPI *)(void *,void *,unsigned int),store_webmCaptureDepthState,0u);  // OMSetDepthStencilState
    T6_COM_CALL(DX(context),35,void(WINAPI *)(void *,void *,const float *,unsigned int),store_webmCaptureBlendState,nullptr,0xffffffffu);  // OMSetBlendState
    T6_COM_CALL(DX(context),17,void(WINAPI *)(void *,void *),store_webmCaptureInputLayout);  // IASetInputLayout
    T6_COM_CALL(DX(context),24,void(WINAPI *)(void *,unsigned int),5u);  // IASetPrimitiveTopology: triangle strip
    T6_COM_CALL(DX(context),18,void(WINAPI *)(void *,unsigned int,unsigned int,void *const *,const unsigned int *,const unsigned int *),
        0u,1u,&store_webmCaptureVertexBuffer,&stride,&offset);  // IASetVertexBuffers
    T6_COM_CALL(DX(context),13,void(WINAPI *)(void *,unsigned int,unsigned int),4u,0u);  // Draw
    T6_COM_CALL(DX(context),47,void(WINAPI *)(void *,void *,void *),store_webmCaptureStaging[store_webmCaptureFrameCount&1],
        store_webmCaptureTexture);  // CopyResource
    if(store_webmCaptureFrameCount!=0){
        // the copy before this one is complete: Sys_SetWebMStreamingEvent
        store_webmCaptureFrame=store_webmCaptureFrameCount&1;
        if(!store_webmCaptureUnpaced)
            store_webmCaptureUnpacedSeen=false;
        SetEvent(store_webmStreamingEvent);
    }
    ++store_webmCaptureFrameCount;
    // the state put back
    T6_COM_CALL(DX(context),24,void(WINAPI *)(void *,unsigned int),4u);  // triangle list
    T6_COM_CALL(DX(context),33,void(WINAPI *)(void *,unsigned int,void *const *,void *),1u,&savedRenderTarget,savedDepthStencil);
    T6_COM_CALL(DX(context),8,void(WINAPI *)(void *,unsigned int,unsigned int,void *const *),0u,1u,&savedTexture);
    T6_COM_CALL(DX(context),11,void(WINAPI *)(void *,void *,void *,unsigned int),savedVertexShader,nullptr,0u);  // VSSetShader
    T6_COM_CALL(DX(context),9,void(WINAPI *)(void *,void *,void *,unsigned int),savedPixelShader,nullptr,0u);    // PSSetShader
    T6_COM_CALL(DX(context),10,void(WINAPI *)(void *,unsigned int,unsigned int,void *const *),0u,1u,&savedSampler);  // PSSetSamplers
    T6_COM_CALL(DX(context),43,void(WINAPI *)(void *,void *),savedRasterState);
    T6_COM_CALL(DX(context),36,void(WINAPI *)(void *,void *,unsigned int),savedDepthState,stencilRef);
    T6_COM_CALL(DX(context),35,void(WINAPI *)(void *,void *,const float *,unsigned int),savedBlendState,blendFactor,sampleMask);
    T6_COM_CALL(DX(context),17,void(WINAPI *)(void *,void *),savedInputLayout);
    T6_COM_CALL(DX(context),44,void(WINAPI *)(void *,unsigned int,const float *),viewportCount,savedViewports);
    Store_ReleaseIfSet(savedRenderTarget);
    Store_ReleaseIfSet(savedDepthStencil);
    Store_ReleaseIfSet(savedTexture);
    Store_ReleaseIfSet(savedVertexShader);
    Store_ReleaseIfSet(savedPixelShader);
    Store_ReleaseIfSet(savedSampler);
    Store_ReleaseIfSet(savedRasterState);
    Store_ReleaseIfSet(savedDepthState);
    Store_ReleaseIfSet(savedBlendState);
    Store_ReleaseIfSet(savedInputLayout);
    (void)vertexClassInstance;
    (void)pixelClassInstance;
}
#endif
