// enhanced/demo/demo_playback.cpp: demo/demo_playback.cpp's high-resolution screenshot (the faithful file is
// src/demo/demo_playback_store.cpp), for both renderers.
// - Both: the JPEG never runs past the caller's buffer (P0040, B0115): the encoder writes each piece (the header,
//   each 16-row stripe, the end) into scratch memory sized past its worst case, and a piece is copied in only when it
//   fits; one that doesn't is a retry at lower quality, as the original's overrun was.
// - Vulkan: the tile image and its staging copy made and released by the renderer.
#define T6_SOURCE "demo/demo_playback.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_dx.h"
#include "gfx_d3d/r_image_release.h"
#include "gfx_d3d/jpeg_screenshot.h"
#include "universal/dvar.h"
#include "qcommon/qcommon.h"
#include "client/client.h"
#include "cgame_mp/cg_local_mp.h"
#include "demo/demo.h"
#include "ui/ui.h"
#ifdef T6_VULKAN
#include "gfx_d3d/r_pipeline_state_store.h"  // GfxImage, for engine_objects.h
#include "enhanced/gfx_vk/vk_renderer.h"
#include "enhanced/gfx_vk/engine_objects.h"
#endif
#include <string.h>

extern "C" int alwaysfails;
extern ID3D11Resource *store_143063C70;  // the tile the frame is resolved into (rb_backend.cpp)
extern ID3D11Resource *store_143063C78;  // its staging copy
extern HANDLE store_143063C80;           // set by RB_SwapBuffers once the copy is made
extern StoreRenderTarget store_renderTargets[72];
extern const dvar_t *r_bloomTweaks;            // 1427E7238
extern const dvar_t *vc_RGBH;                  // 1427E6B38
extern const dvar_t *vc_RGBL;                  // 1427E6B50
extern const dvar_t *vc_YH;                    // 14266D4E8
extern const dvar_t *vc_YL;                    // 1427E6BA0
extern const dvar_t *r_poisonFX_debug_enable;  // 1427E7240
extern const dvar_t *r_superFlareDraw;         // 1427E7248
extern const dvar_t *r_forceLod;               // 1427E7250

void Dvar_SetVec4(const dvar_t *dvar,float x,float y,float z,float w);  // 14046CF80
void CL_UpdateUIVisibilityBits(LocalClientNum_t localClientNum);       // 1401BCFE0
void SCR_UpdateScreen();
void R_SyncRenderThread();
void *Store_SkinVirtualAlloc(int bytes);
[[noreturn]] void Store_SkinAllocFatal();

namespace {

const int ENCODE_ROWS=16;

// The inlined Dvar_GetVec4: no type check, zeros without a dvar.
void GetVec4(const dvar_t *dvar,float *out)
{
    if(dvar==nullptr){
        out[0]=out[1]=out[2]=out[3]=0.0f;
        return;
    }
    for(int i=0;i<4;++i)
        out[i]=dvar->current.vector[i];
}

// The inlined Dvar_SetBool: a bool dvar takes the value, any other type the string "1" or "0".
void SetBool(const dvar_t *dvar,bool value)
{
    if(dvar==nullptr || dvar->name==nullptr)
        return;
    DvarValue v;
    if(dvar->type==DVAR_TYPE_BOOL)
        v.enabled=value;
    else
        v.string=value?"1":"0";
    Dvar_SetVariant(const_cast<dvar_t *>(dvar),v,DVAR_SOURCE_INTERNAL);
}

// P0040 (B0115): the encoder (jpeg_encode::begin 1405CD110, jpeg_screenshot_chunk 1405CD950) writes freely through
// the pointer it is given, so each piece is written into scratch memory sized past its worst case and copied into the
// caller's buffer only when it fits. A baseline JPEG's 8x8 block is at most 27 bits of DC (a 16-bit code and 11 bits)
// and 63 AC coefficients of 26 bits (16 and 10): 209 bytes, 418 if every byte needs a stuffed zero; a 16-row stripe
// of the 4:2:0 frame is six blocks per 16 columns. The scratch allows 1024 bytes a block, with a stripe more than the
// frame is wide, and 4 KB for the headers (the tables and markers begin writes are a little over 600 bytes).
const long long JPEG_BLOCK_BOUND=1024;
const long long JPEG_HEADER_BOUND=0x1000;
const long long JPEG_END_BOUND=2*4+2;  // the bit buffer's four bytes, each maybe stuffed, and the EOI marker

long long JpegScratchSize(int width)
{
    const long long stripe=(static_cast<long long>(width>0?width:0)/16+2)*6*JPEG_BLOCK_BOUND;
    return stripe>JPEG_HEADER_BOUND?stripe:JPEG_HEADER_BOUND;
}

// Copies the piece [scratch, end) to out when it fits in the buffer; false (nothing written) when it doesn't.
bool AppendPiece(unsigned char *&out,const unsigned char *scratch,const unsigned char *end,unsigned char *buffer,
    int bufferSize)
{
    const long long n=end-scratch;
    if(n<0 || (out-buffer)+n>static_cast<long long>(bufferSize))
        return false;
    memcpy(out,scratch,static_cast<size_t>(n));
    out+=n;
    return true;
}

}  // namespace

// 1405DF940: renders the current frame `height` pixels high (and as wide as the display's shape gives) in
// display-sized tiles, and encodes it as a JPEG into buffer, retrying up to three times at lower quality when it does
// not fit. Effects that would differ between tiles are turned off for the capture and restored after it. Returns
// whether a picture was written; *size is its length. Encoding only starts once the whole frame is rendered, so a
// failed attempt renders every tile again; the overrun is only detected after the encoder has written past the
// buffer (bugs.tsv B0115). The tile textures are released without a check (B0116).
bool Demo_HiResScreenshotInternal(LocalClientNum_t localClientNum,int height,int *size,unsigned char *buffer,
    int bufferSize,bool hideGameHud)
{
    bool done=false;
    bool oldHideGameHud=false;
    if(buffer==nullptr)
        return false;
    cg_t *cgameGlob=cgArray;
    cgameGlob->renderScreen=1;
    const bool oldBloomTweaks=Dvar_GetBool(r_bloomTweaks);
    SetBool(r_bloomTweaks,true);
    float oldRGBH[4],oldRGBL[4],oldYH[4],oldYL[4];
    GetVec4(vc_RGBH,oldRGBH);
    GetVec4(vc_RGBL,oldRGBL);
    GetVec4(vc_YH,oldYH);
    GetVec4(vc_YL,oldYL);
    Dvar_SetVec4(vc_RGBH,0.0f,0.0f,0.0f,0.0f);
    Dvar_SetVec4(vc_RGBL,0.0f,0.0f,0.0f,0.0f);
    Dvar_SetVec4(vc_YH,0.0f,0.0f,0.0f,0.0f);
    Dvar_SetVec4(vc_YL,0.0f,0.0f,0.0f,0.0f);
    const bool oldPoisonFX=Dvar_GetBool(r_poisonFX_debug_enable);
    SetBool(r_poisonFX_debug_enable,false);
    const bool oldSuperFlare=Dvar_GetBool(r_superFlareDraw);
    SetBool(r_superFlareDraw,false);
    const int oldForceLod=Dvar_GetInt(r_forceLod);
    Dvar_SetIntFromSource(r_forceLod,4,DVAR_SOURCE_INTERNAL);
    const bool oldHideDemoHud=demo.playback->hideDemoHud;
    demo.playback->hideDemoHud=true;
    if(hideGameHud){
        oldHideGameHud=demo.playback->hideGameHud;
        demo.playback->hideGameHud=true;
    }
    CL_UpdateUIVisibilityBits(localClientNum);

    const int tileWidth=static_cast<int>(cls.vidConfig.displayWidth);
    const int tileHeight=static_cast<int>(cls.vidConfig.displayHeight);
    int quality=0x100;
    const float invTileHeight=1.0f/static_cast<float>(tileHeight);
    const int width=static_cast<int>(static_cast<float>(tileWidth)*invTileHeight*cls.vidConfig.aspectRatioDisplayPixel
        *static_cast<float>(height));
    for(int i=0;i<2;++i)
        SCR_UpdateScreen();
    R_SyncRenderThread();

    // R_BeginHiResShot
    s_hiResShot.active=1;
    s_hiResShot.unknown28=0;
    const float scaleY=static_cast<float>(height)*invTileHeight;
    const float scaleX=static_cast<float>(width)/static_cast<float>(tileWidth);
    s_hiResShot.scale[1]=scaleY;
    s_hiResShot.scale[0]=scaleX;
    s_hiResShot.unknown14[0]=scaleX;
    s_hiResShot.unknown14[1]=scaleY;
    *size=0;
    jpeg_encode encoder;
    int attempt=0;
    const long long scratchSize=JpegScratchSize(width);
    unsigned char *const scratch=static_cast<unsigned char *>(
        VirtualAlloc(nullptr,static_cast<SIZE_T>(scratchSize),MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));
    if(scratch==nullptr)
        attempt=3;  // no picture, everything restored below
    while(attempt<3){
        if(quality>0x800 || done)
            break;
        unsigned char *out=buffer;
        if(!AppendPiece(out,scratch,encoder.begin(scratch,width,height,quality),buffer,bufferSize)){
            quality*=2;
            ++attempt;
            continue;
        }
        const int tileCount=((tileWidth-1+width)/tileWidth)*(height/ENCODE_ROWS);
        int tileIndex=0;
        bool failed=false;
        for(int tileY=0;tileY<height;tileY+=tileHeight){
            if(width<=0)
                continue;
            const float invTileCount=1.0f/static_cast<float>(tileCount);
            int tileX=0;
            do{
                const float progress=static_cast<float>(tileIndex)*invTileCount;
                ++tileIndex;
                if(store_143063C78==nullptr){
#ifdef T6_VULKAN
                    // Vulkan: the tile the frame is copied into (R8G8B8A8_UNORM, render target 2's size) and the
                    // staging texture it is read back through; neither result is checked, as in the faithful code
                    // (B0116)
                    gfxvk::TextureStore *const textures=&gfxvk::g_renderer->textures;
                    const gfxvk::ImageDesc desc={gfxvk::IMAGE_2D,store_renderTargets[2].width,store_renderTargets[2].height,
                        1,1,0x1C,1,gfxvk::IMAGE_SAMPLED};
                    store_143063C70=reinterpret_cast<ID3D11Resource *>(gfxvk::CreateStoreImage(textures,&desc));
                    store_143063C78=reinterpret_cast<ID3D11Resource *>(
                        gfxvk::CreateReadbackTexture(textures,desc.width,desc.height,0x1C));
#else
                    D3D11_TEXTURE2D_DESC desc;
                    desc.Width=store_renderTargets[2].width;
                    desc.Height=store_renderTargets[2].height;
                    desc.MipLevels=1;
                    desc.ArraySize=1;
                    desc.Format=0x1C;  // DXGI_FORMAT_R8G8B8A8_UNORM
                    desc.SampleDesc.Count=1;
                    desc.SampleDesc.Quality=0;
                    desc.Usage=0;
                    desc.BindFlags=0;
                    desc.CPUAccessFlags=0;
                    desc.MiscFlags=0;
                    do{  // ID3D11Device::CreateTexture2D (slot 5); the result is not checked (B0116)
                        T6_COM_CALL(DX(device),5,long(WINAPI *)(void *,const D3D11_TEXTURE2D_DESC *,const void *,
                            ID3D11Resource **),&desc,nullptr,&store_143063C70);
                    }while(alwaysfails);
                    desc.Usage=D3D11_USAGE_STAGING;
                    desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
                    do{
                        T6_COM_CALL(DX(device),5,long(WINAPI *)(void *,const D3D11_TEXTURE2D_DESC *,const void *,
                            ID3D11Resource **),&desc,nullptr,&store_143063C78);
                    }while(alwaysfails);
#endif
                }
                if(store_143063C80==nullptr)
                    store_143063C80=CreateEventA(nullptr,FALSE,FALSE,nullptr);
                if(s_jpegYuv==nullptr){
                    const int chroma=((width+16)/2)*(height+16);
                    void *yuv=Store_SkinVirtualAlloc((height+16)*(width+16)+(chroma/2)*2);
                    if(yuv==nullptr)
                        Store_SkinAllocFatal();
                    s_jpegYuv=static_cast<unsigned char *>(yuv);
                }
                // jpeg_screenshot_set_frame_info
                s_jpegTileHeight=tileHeight;
                s_jpegProgress=progress;
                s_jpegFrameWidth=width;
                s_jpegFrameHeight=height;
                s_jpegTileWidth=tileWidth;
                s_jpegTileX=tileX;
                s_jpegTileY=tileY;
                s_jpegSingleTile=width<=tileWidth && height<=tileHeight;
                // R_UpdateHiResShot
                const float offsetX=static_cast<float>(tileX)/static_cast<float>(width);
                const float offsetY=static_cast<float>(tileY)/static_cast<float>(height);
                s_hiResShot.offset[0]=offsetX;
                s_hiResShot.unknown1C[0]=offsetX;
                s_hiResShot.offset[1]=offsetY;
                s_hiResShot.unknown1C[1]=offsetY;
                SCR_UpdateScreen();
                HiResScreenshot_draw(tileX,tileY);
                tileX+=tileWidth;
            }while(tileX<width);
        }
        for(int row=0;row<height && !failed;row+=ENCODE_ROWS){
            if(!AppendPiece(out,scratch,jpeg_screenshot_chunk(scratch,row,&encoder),buffer,bufferSize)){
                failed=true;
                quality*=2;
            }
        }
        // jpeg_screenshot_done
#ifdef T6_VULKAN
        // Vulkan: both given back once the frame that last copied into them has finished
        gfxvk::ReleaseEngineTexture(&gfxvk::g_renderer->textures,reinterpret_cast<gfxvk::Image *>(store_143063C70),
            gfxvk::ReleaseFrame());
        store_143063C70=nullptr;
        gfxvk::ReleaseStagingTexture(&gfxvk::g_renderer->textures,reinterpret_cast<gfxvk::StagingTexture *>(store_143063C78),
            gfxvk::ReleaseFrame());
        store_143063C78=nullptr;
#else
        T6_COM_CALL(store_143063C70,2,unsigned long(WINAPI *)(void *));  // Release (B0116: unchecked)
        store_143063C70=nullptr;
        T6_COM_CALL(store_143063C78,2,unsigned long(WINAPI *)(void *));
        store_143063C78=nullptr;
#endif
        CloseHandle(store_143063C80);
        store_143063C80=nullptr;
        VirtualFree(s_jpegYuv,0,MEM_RELEASE);
        s_jpegYuv=nullptr;
        if(failed){
            ++attempt;
            continue;
        }
        // jpeg_encode::end: flush the bit buffer (a 0xFF byte is followed by a stuffed 0), then the EOI marker
        unsigned char *end=scratch;
        if(encoder.unknown184!=0){
            encoder.unknown180<<=(32-encoder.unknown184)&31;
            for(unsigned n=(encoder.unknown184+7u)>>3;n!=0 && end-scratch<JPEG_END_BOUND-2;--n){
                const unsigned char byte=static_cast<unsigned char>(encoder.unknown180>>24);
                *end++=byte;
                if(byte==0xFF)
                    *end++=0;
                encoder.unknown180<<=8;
            }
        }
        end[0]=0xFF;
        end[1]=0xD9;
        end+=2;
        if(!AppendPiece(out,scratch,end,buffer,bufferSize)){
            quality*=2;
            ++attempt;
            continue;
        }
        done=true;
        *size=static_cast<int>(out-buffer);
        ++attempt;
    }
    if(scratch!=nullptr)
        VirtualFree(scratch,0,MEM_RELEASE);

    // R_EndHiResShot
    s_hiResShot.active=0;
    s_hiResShot.offset[0]=s_hiResShot.offset[1]=0.0f;
    s_hiResShot.unknown1C[0]=s_hiResShot.unknown1C[1]=0.0f;
    s_hiResShot.scale[0]=1.0f;
    s_hiResShot.unknown14[0]=1.0f;
    s_hiResShot.scale[1]=1.0f;
    s_hiResShot.unknown14[1]=1.0f;
    s_hiResShot.unknown28=0;
    cgameGlob->renderScreen=0;
    SetBool(r_bloomTweaks,oldBloomTweaks);
    Dvar_SetVec4(vc_RGBH,oldRGBH[0],oldRGBH[1],oldRGBH[2],oldRGBH[3]);
    Dvar_SetVec4(vc_RGBL,oldRGBL[0],oldRGBL[1],oldRGBL[2],oldRGBL[3]);
    Dvar_SetVec4(vc_YH,oldYH[0],oldYH[1],oldYH[2],oldYH[3]);
    Dvar_SetVec4(vc_YL,oldYL[0],oldYL[1],oldYL[2],oldYL[3]);
    SetBool(r_poisonFX_debug_enable,oldPoisonFX);
    SetBool(r_superFlareDraw,oldSuperFlare);
    Dvar_SetIntFromSource(r_forceLod,oldForceLod,DVAR_SOURCE_INTERNAL);
    demo.playback->requestedForScreenshotCapture=false;
    demo.playback->hideDemoHud=oldHideDemoHud;
    if(hideGameHud)
        demo.playback->hideGameHud=oldHideGameHud;
    CL_UpdateUIVisibilityBits(localClientNum);
    return done;
}
#endif
