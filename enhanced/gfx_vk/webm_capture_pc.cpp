// enhanced/gfx_vk/webm_capture_pc.cpp: WebM/WebM_capture_pc.cpp's livestream frame grab for the Vulkan renderer: the
// faithful file (src/webm/webm_capture_pc_store.cpp) with its target, staging copies, shaders, quad, layout and states
// the renderer's, and its draw and copies made on the render thread's pass state.
#define T6_SOURCE "WebM/WebM_capture_pc.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "gfx_d3d/r_store_local.h"
#include "enhanced/gfx_vk/vk_renderer.h"
#include "enhanced/gfx_vk/engine_objects.h"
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
// Vulkan: three staging copies in turn rather than two. The Direct3D build tells the capture thread to map the copy
// it has just asked for, and the thread's Map waits for it; the Vulkan frame is only waited for once submitted, so the
// thread is told about the copy before (a frame later) once its frame has finished. A third copy keeps the next
// frame's copy off the one the thread may still be reading, as two do in the Direct3D build.
static gfxvk::StagingTexture *s_webmCaptureCopies[3];
static uint32_t s_webmCaptureCopiedFrame[3];      // the frame each was last copied in
static gfxvk::StagingTexture *s_webmCaptureSignalled;  // the copy the capture thread was last told to read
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
// Vulkan.
// frame count starts again every time
void WebM_Capture_CreateTargets()
{
    if(store_webmCaptureView==nullptr){
        // Vulkan: the capture target (R8G8B8A8_UNORM, a render target) with its view, and its two CPU-readable
        // staging copies
        gfxvk::Renderer *const renderer=gfxvk::g_renderer;
        const gfxvk::EngineTextureDesc desc={gfxvk::ENGINE_MAP_2D,static_cast<uint32_t>(store_webmCaptureWidth),
            static_cast<uint32_t>(store_webmCaptureHeight),1,1,gfxvk::ENGINE_IMAGE_TARGET,0x1c};
        gfxvk::Image *texture=gfxvk::CreateEngineTexture(&renderer->textures,&desc,nullptr);
        store_webmCaptureTexture=texture;
        for(gfxvk::StagingTexture *&copy:s_webmCaptureCopies)
            copy=gfxvk::CreateReadbackTexture(&renderer->textures,desc.width,desc.height,0x1c);
        store_webmCaptureStaging[0]=s_webmCaptureCopies[0];
        store_webmCaptureStaging[1]=s_webmCaptureCopies[1];
        store_webmCaptureView=texture!=nullptr?gfxvk::CreateTargetView(&renderer->targets,texture,0x1c,0):nullptr;
    }
    store_webmCaptureFrameCount=0;
}

// Vulkan (P0163, B0237): the target, its view and the three copies are the renderer's own and go through it, once the
// frames that use them have finished. The original's end of a capture releases the exe's four pointers as Direct3D
// objects, so a rendered film's end stopped the game.
void WebM_Capture_ReleaseTargets()
{
    gfxvk::Renderer *const renderer=gfxvk::g_renderer;
    const auto frame=gfxvk::ReleaseFrame();
    if(store_webmCaptureView!=nullptr)
        gfxvk::ReleaseTargetView(&renderer->targets,static_cast<gfxvk::TargetView *>(store_webmCaptureView),frame);
    if(store_webmCaptureTexture!=nullptr)
        gfxvk::ReleaseEngineTexture(&renderer->textures,static_cast<gfxvk::Image *>(store_webmCaptureTexture),frame);
    s_webmCaptureSignalled=nullptr;
    for(gfxvk::StagingTexture *&copy:s_webmCaptureCopies){
        if(copy!=nullptr)
            gfxvk::ReleaseStagingTexture(&renderer->textures,copy,frame);
        copy=nullptr;
    }
    store_webmCaptureTexture=nullptr;
    store_webmCaptureStaging[0]=nullptr;
    store_webmCaptureStaging[1]=nullptr;
    store_webmCaptureView=nullptr;
}

// 1404B0F70 (name made up): the capture draw's shaders, full-screen quad, input layout and states, and the event
// Vulkan.
// the capture thread waits on (Sys_InitWebMStreamingEvent, inlined)
void WebM_Capture_Init()
{
    // Vulkan: the shaders compiled from the exe's bytecode, as the zones' are
    gfxvk::Renderer *const renderer=gfxvk::g_renderer;
    store_webmCaptureVertexShader=gfxvk::CreateEngineShader(&renderer->shaders,store_webmCaptureVertexShaderCode,
        sizeof(store_webmCaptureVertexShaderCode),gfxvk::SHADER_STAGE_VERTEX);
    store_webmCapturePixelShader=gfxvk::CreateEngineShader(&renderer->shaders,store_webmCapturePixelShaderCode,
        sizeof(store_webmCapturePixelShaderCode),gfxvk::SHADER_STAGE_PIXEL);
    // a quad over the target: position, then texture coordinate
    alignas(16) float vertices[20]={
        -1.0f,-1.0f,1.0f,0.0f,1.0f,
        -1.0f,1.0f,1.0f,0.0f,0.0f,
        1.0f,-1.0f,1.0f,1.0f,1.0f,
        1.0f,1.0f,1.0f,1.0f,0.0f,
    };
    // Vulkan: the quad as a static vertex buffer (CreateBuffer, D3D11_BIND_VERTEX_BUFFER), its layout matched against
    // the vertex shader's inputs (CreateInputLayout: POSITION as R32G32B32_FLOAT, TEXTURE as R32G32_FLOAT), and the
    // states as the renderer's state objects for the same descriptions: every channel written and no blending; depth
    // and stencil off (D3D11_COMPARISON_ALWAYS); solid, no culling, a slope-scaled bias of 1
    store_webmCaptureVertexBuffer=gfxvk::CreateEngineBuffer(&renderer->buffers,0x50,gfxvk::ENGINE_VERTEX_BUFFER,false,vertices);
    const gfxvk::VertexElement elements[2]={
        {"POSITION",0,6,0,0},
        {"TEXTURE",0,0x10,0,0xc},
    };
    store_webmCaptureInputLayout=store_webmCaptureVertexShader!=nullptr
        ?gfxvk::CreateEngineVertexLayout(&renderer->shaders,elements,2,static_cast<gfxvk::Shader *>(store_webmCaptureVertexShader))
        :nullptr;
    store_webmCaptureBlendState=const_cast<gfxvk::StateObject *>(gfxvk::BlendState(&renderer->states,0x18000000u));
    store_webmCaptureDepthState=const_cast<gfxvk::StateObject *>(gfxvk::DepthStencilState(&renderer->states,0x2u,0u));
    store_webmCaptureRasterState=const_cast<gfxvk::StateObject *>(gfxvk::RasterState(&renderer->states,0u,0u,0.0f,1.0f));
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
// Vulkan.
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
        // Vulkan: the staging copy the render thread named is mapped for its whole life, and its frame was waited for
        // before the event was set, so the Map (D3D11_MAP_READ, which waits for the copy) hands out its memory
        struct {
            unsigned char *pData;
            unsigned int rowPitch;
            unsigned int depthPitch;
        } mapped={};
        if(const gfxvk::StagingTexture *staging=s_webmCaptureSignalled){
            mapped.pData=static_cast<unsigned char *>(staging->buffer.memory.mapped);
            mapped.rowPitch=staging->rowPitch;
            mapped.depthPitch=staging->depthPitch;
        }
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
        // Unmap: nothing to unmap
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

// 1404B15A0: the faithful function
void Sys_SetWebMStreamingEvent();

extern int store_webmCaptureSkip;               // 144261AF4 (names made up): frames since the last unpaced grab
extern int store_webmCaptureInterval;           // 144261B60: grab every this many frames while unpaced

// 1404B15B0 (name made up): the render thread's part, once a frame while the stream runs. The frame buffer is
// copied into the scene image (target 7), drawn with the capture shader into the capture target at the stream's
// size and copied to a staging texture; from the second frame on the capture thread is told which one to map
// (Sys_SetWebMStreamingEvent, inlined). The immediate context's state is read out first and set back after. Unpaced,
// a frame is grabbed every store_webmCaptureInterval frames once the thread has taken the last one; paced, only
// while store_webmCaptureUnpacedSeen is set. The topology goes back to a triangle list, the renderer's standing one
// (bugs.tsv B0087, kept).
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
    // Vulkan: the render thread's pass state, read out first and set back after (as the faithful OM/RS/IA/VS/PS Get
    // and Set calls); the shaders go back as they were bound
    gfxvk::Renderer *const renderer=gfxvk::g_renderer;
    gfxvk::PassState *const pass=gfxvk::RendererPass(renderer,DX(context));
    if(pass==nullptr)
        return;
    gfxvk::PassBindings saved;
    gfxvk::SaveBindings(pass,&saved);
    // the frame buffer into the scene image (CopyResource)
    const gfxvk::TargetView *const frameBuffer=gfxvk::TargetOf(store_renderTargets[2].colorView);
    gfxvk::Image *const sceneTexture=gfxvk::TextureOf(store_renderTargets[7].image);
    if(frameBuffer!=nullptr&&frameBuffer->kind==gfxvk::TARGET_BACK_BUFFER)
        gfxvk::CopyBackBuffer(pass,sceneTexture);
    else if(frameBuffer!=nullptr)
        gfxvk::CopyImage(pass,sceneTexture,frameBuffer->image);
    // the scene image through the capture shader into the capture target
    gfxvk::TargetView *const captureView=static_cast<gfxvk::TargetView *>(store_webmCaptureView);
    gfxvk::SetViewport(pass,0.0f,0.0f,static_cast<float>(store_webmCaptureWidth),static_cast<float>(store_webmCaptureHeight),
        0.0f,1.0f);
    gfxvk::SetTargets(pass,&captureView,1,nullptr);
    gfxvk::SetShaderResource(pass,0,sceneTexture);
    gfxvk::SetShaders(pass,static_cast<const gfxvk::Shader *>(store_webmCaptureVertexShader),
        static_cast<const gfxvk::Shader *>(store_webmCapturePixelShader));
    gfxvk::BindState(pass,static_cast<const gfxvk::StateObject *>(store_webmCaptureRasterState),0);
    gfxvk::BindState(pass,static_cast<const gfxvk::StateObject *>(store_webmCaptureDepthState),0);
    gfxvk::BindState(pass,static_cast<const gfxvk::StateObject *>(store_webmCaptureBlendState),0);
    gfxvk::SetVertexLayout(pass,static_cast<const gfxvk::VertexLayout *>(store_webmCaptureInputLayout));
    gfxvk::SetVertexStream(pass,0,static_cast<gfxvk::EngineBuffer *>(store_webmCaptureVertexBuffer),0,0x14);
    gfxvk::SetScissor(pass,0,0,store_webmCaptureWidth,store_webmCaptureHeight);
    gfxvk::Draw(pass,&renderer->pipelines,VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP,4,0);  // a triangle strip
    const int copy=store_webmCaptureFrameCount%3;
    gfxvk::CopyImageToStaging(pass,s_webmCaptureCopies[copy],static_cast<gfxvk::Image *>(store_webmCaptureTexture));
    s_webmCaptureCopiedFrame[copy]=renderer->device.frameNumber;
    if(store_webmCaptureFrameCount!=0){
        // Sys_SetWebMStreamingEvent for the copy before this one, once its frame has finished; the frame parity the
        // encoder is given is that copy's
        const int previous=(store_webmCaptureFrameCount-1)%3;
        gfxvk::WaitFrame(&renderer->device,s_webmCaptureCopiedFrame[previous]);
        s_webmCaptureSignalled=s_webmCaptureCopies[previous];
        store_webmCaptureFrame=(store_webmCaptureFrameCount-1)&1;
        if(!store_webmCaptureUnpaced)
            store_webmCaptureUnpacedSeen=false;
        SetEvent(store_webmStreamingEvent);
    }
    ++store_webmCaptureFrameCount;
    gfxvk::RestoreBindings(pass,&saved);
}
#endif
