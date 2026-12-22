// enhanced/demo/demo_playback.cpp: demo/demo_playback.cpp's high-resolution screenshot (the faithful file is
// src/demo/demo_playback_store.cpp), for both renderers.
// - Both: the JPEG never runs past the caller's buffer (P0040, B0115): the encoder writes each piece (the header,
//   each 16-row stripe, the end) into scratch memory sized past its worst case, and a piece is copied in only when it
//   fits; one that doesn't is a retry at lower quality, as the original's overrun was.
// - Both: no picture, and no crash, when a tile texture, its event or its frame can't be made, or the size is 0
//   (P0109, B0116).
// - Vulkan: the tile image and its staging copy made and released by the renderer.
#define T6_SOURCE "demo/demo_playback.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_dx.h"
#include "gfx_d3d/r_image_release.h"
#include "gfx_d3d/jpeg_screenshot.h"
#include "universal/dvar.h"
#include "qcommon/qcommon.h"
#include "t6_static.h"
#include "client/client.h"
#include "client/cl_parse.h"
#include "server/server.h"
#include "universal/q_shared.h"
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
// buffer (bugs.tsv B0115).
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
    if(scratch==nullptr || tileWidth<=0 || tileHeight<=0 || width<=0 || height<=0)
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
        bool broken=false;  // P0109 (B0116): something the capture needs couldn't be made; no attempt will do better
        for(int tileY=0;tileY<height && !broken;tileY+=tileHeight){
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
                    // staging texture it is read back through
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
                    // ID3D11Device::CreateTexture2D (slot 5)
                    if(T6_COM_CALL(DX(device),5,long(WINAPI *)(void *,const D3D11_TEXTURE2D_DESC *,const void *,
                           ID3D11Resource **),&desc,nullptr,&store_143063C70)<0)
                        store_143063C70=nullptr;
                    desc.Usage=D3D11_USAGE_STAGING;
                    desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
                    if(T6_COM_CALL(DX(device),5,long(WINAPI *)(void *,const D3D11_TEXTURE2D_DESC *,const void *,
                           ID3D11Resource **),&desc,nullptr,&store_143063C78)<0)
                        store_143063C78=nullptr;
#endif
                }
                if(store_143063C80==nullptr)
                    store_143063C80=CreateEventA(nullptr,FALSE,FALSE,nullptr);
                if(s_jpegYuv==nullptr){
                    // (the frame's bytes, 1.5 a pixel, have to fit an int)
                    if((static_cast<long long>(width)+16)*(static_cast<long long>(height)+16)>0x50000000LL)
                        broken=true;
                }
                if(store_143063C70==nullptr || store_143063C78==nullptr || store_143063C80==nullptr)
                    broken=true;
                if(broken)
                    break;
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
        // no tile drawn: there is no frame to encode (a width or height of 0)
        if(s_jpegYuv==nullptr)
            broken=true;
        for(int row=0;row<height && !failed && !broken;row+=ENCODE_ROWS){
            if(!AppendPiece(out,scratch,jpeg_screenshot_chunk(scratch,row,&encoder),buffer,bufferSize)){
                failed=true;
                quality*=2;
            }
        }
        // jpeg_screenshot_done
#ifdef T6_VULKAN
        // Vulkan: both given back once the frame that last copied into them has finished
        if(store_143063C70!=nullptr)
            gfxvk::ReleaseEngineTexture(&gfxvk::g_renderer->textures,
                reinterpret_cast<gfxvk::Image *>(store_143063C70),gfxvk::ReleaseFrame());
        store_143063C70=nullptr;
        if(store_143063C78!=nullptr)
            gfxvk::ReleaseStagingTexture(&gfxvk::g_renderer->textures,
                reinterpret_cast<gfxvk::StagingTexture *>(store_143063C78),gfxvk::ReleaseFrame());
        store_143063C78=nullptr;
#else
        if(store_143063C70!=nullptr)
            T6_COM_CALL(store_143063C70,2,unsigned long(WINAPI *)(void *));  // Release
        store_143063C70=nullptr;
        if(store_143063C78!=nullptr)
            T6_COM_CALL(store_143063C78,2,unsigned long(WINAPI *)(void *));
        store_143063C78=nullptr;
#endif
        if(store_143063C80!=nullptr)
            CloseHandle(store_143063C80);
        store_143063C80=nullptr;
        if(s_jpegYuv!=nullptr)
            VirtualFree(s_jpegYuv,0,MEM_RELEASE);
        s_jpegYuv=nullptr;
        if(broken)
            break;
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

// - Both: Demo_ReadPacketEntities keeps the theater file's entity numbers in range (P0081, B0150). It indexes
//   demo.snapshot.ent[1024], demo.snapshot.entClientMask[1024] and cl->entityBaselines[1024] with the entity
//   number from the file, which +1 and +4-bit steps can carry past the 0x3FF terminator and a read past the end
//   makes -1, so a crafted theater file wrote entity states and masks outside those arrays. Here such a number
//   marks the message overflowed and stops the frame; well-formed files are read exactly as the original.
extern const dvar_t *demo_client;           // demo_common.cpp
extern SnapshotInfo_s demo_defaultSnapInfo;  // demo_common.cpp
extern entityState_s demo_defaultEntityState;

// The clip being recorded while a theater film plays (DEMO_CLIP_RECORD_CONTINUOUS).
static bool Demo_IsRecordingClip()
{
	return demo.playbackInited && demo.playback->clipState == DEMO_CLIP_RECORD_CONTINUOUS;
}

// MSG_WriteBits, MSG_WriteBit1 and MSG_WriteBit0 as the Store inlines them into the clip writes: whole bytes are
// started at cursize, bits fill each byte from its low end.
static void MSG_WriteBitsInline(msg_t *msg, int value, int bits)
{
	if (msg->maxsize - msg->cursize < 4)
	{
		msg->overflowed = 1;
		return;
	}
	int bit = msg->bit;
	for (int i = 0; i < bits; ++i)
	{
		if ((bit & 7) == 0)
		{
			bit = msg->cursize * 8;
			msg->data[msg->cursize] = 0;
			++msg->cursize;
		}
		if (value & 1)
			msg->data[bit >> 3] |= (unsigned char)(1 << (bit & 7));
		++bit;
		value >>= 1;
	}
	msg->bit = bit;
}

static void MSG_WriteBitInline(msg_t *msg, bool set)
{
	if (msg->cursize >= msg->maxsize)
	{
		msg->overflowed = 1;
		return;
	}
	int bit = msg->bit;
	if ((bit & 7) == 0)
	{
		bit = msg->cursize * 8;
		msg->data[msg->cursize] = 0;
		++msg->cursize;
	}
	if (set)
		msg->data[bit >> 3] |= (unsigned char)(1 << (bit & 7));
	msg->bit = bit + 1;
}

// 1405EB2A0 (P0081): the faithful reader (src/demo/demo_playback.cpp) with entity numbers kept in [0, 0x3FF).
int Demo_ReadPacketEntities(LocalClientNum_t localClientNum, msg_t *msg, int time, int deltaNum)
{
	int oldindex = 0;
	int numVisibleEntities = 0;
	const int numEntities = MSG_ReadBits(msg, 11);
	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	(void)Dvar_GetInt(demo_client);
	const int oldframeEntityBase = demo.prevNumParsedEntities;
	const int oldframeEntityCount = (cl->parseEntitiesIndex - oldframeEntityBase) % cl->numParseEntities;
	demo.prevNumParsedEntities = cl->parseEntitiesIndex;
	demo.snapshot.prevNumEntities = numEntities;
	int oldnum = deltaNum < 0 ? 9999 : cl->parseEntitiesBuf[oldframeEntityBase % cl->numParseEntities].number;
	msg->lastEntityRef = -1;  // MSG_ClearLastReferencedEntity
	if (Demo_IsRecordingClip())
	{
		MSG_WriteBitsInline(&demo.playback->clipRecordingMsg, numEntities, 11);
		demo.playback->clipRecordingMsg.lastEntityRef = -1;
	}

	while (!msg->overflowed)
	{
		// MSG_ReadEntityIndex(msg, 10), inlined
		int newnum;
		if (MSG_ReadBit(msg))
		{
			newnum = ++msg->lastEntityRef;
		}
		else if (!MSG_ReadBit(msg))
		{
			msg->lastEntityRef += MSG_ReadBits(msg, 4);
			newnum = msg->lastEntityRef;
		}
		else
		{
			newnum = MSG_ReadBits(msg, 10);
			msg->lastEntityRef = newnum;
		}
		if (newnum == 0x3FF)
			break;
		// a read past the end of the file, or a number past the arrays it indexes: corrupt
		if (msg->overflowed || newnum < 0 || newnum > 0x3FF)
		{
			msg->overflowed = 1;
			break;
		}

		if (oldnum < newnum)
		{
			// entities the file left out of this frame: unchanged
			do
			{
				cl->parseEntitiesBuf[cl->parseEntitiesIndex % cl->numParseEntities] =
					cl->parseEntitiesBuf[(oldframeEntityBase + oldindex) % cl->numParseEntities];
				++numVisibleEntities;
				++cl->parseEntitiesIndex;
				++oldindex;
				oldnum = oldindex < oldframeEntityCount
				             ? cl->parseEntitiesBuf[(oldframeEntityBase + oldindex) % cl->numParseEntities].number
				             : 9999;
			} while (oldnum < newnum);
		}
		const entityState_s *from;
		if (oldnum == newnum)
		{
			if (demo.state == DEMO_STATE_PLAYING && demo.header.isDemoClip)
				from = &demo.snapshot.ent[newnum];
			else
				from = &cl->parseEntitiesBuf[(oldframeEntityBase + oldindex) % cl->numParseEntities];
		}
		else
		{
			from = &cl->entityBaselines[newnum];
			if (Demo_IsRecordingClip())
				demo_defaultSnapInfo.fromBaseline = true;
		}
		entityState_s *to = &cl->parseEntitiesBuf[cl->parseEntitiesIndex % cl->numParseEntities];
		const int removed = MSG_ReadDeltaEntity(msg, time, from, to, newnum);
		const int hasClientMask = MSG_ReadBit(msg);
		if (Demo_IsRecordingClip())
		{
			MSG_WriteEntity(&demo_defaultSnapInfo, &demo.playback->clipRecordingMsg, 0, 0, time, from,
			                removed ? 0 : to, DELTA_FLAGS_FORCE);
			demo_defaultSnapInfo.fromBaseline = false;
		}
		if (!removed)
		{
			demo.snapshot.ent[newnum] = *to;
			if (demo.state == DEMO_STATE_PLAYING && demo.header.isDemoClip)
				Demo_AdjustTimeForEntityState(time, demo.playback->clipServerTime, to);
		}
		else
		{
			demo.snapshot.ent[newnum] = demo_defaultEntityState;
		}
		if (hasClientMask)
			demo.snapshot.entClientMask[newnum][0] = MSG_ReadBits(msg, 18);
		else if (removed)
			demo.snapshot.entClientMask[newnum][0] = 0;
		if (Demo_IsRecordingClip())
		{
			if (hasClientMask)
			{
				MSG_WriteBitInline(&demo.playback->clipRecordingMsg, true);
				MSG_WriteBitsInline(&demo.playback->clipRecordingMsg, demo.snapshot.entClientMask[newnum][0], 18);
			}
			else
			{
				MSG_WriteBitInline(&demo.playback->clipRecordingMsg, false);
			}
		}
		if (!removed)
		{
			++numVisibleEntities;
			++cl->parseEntitiesIndex;
		}
		if (oldnum == newnum)
		{
			++oldindex;
			oldnum = oldindex < oldframeEntityCount
			             ? cl->parseEntitiesBuf[(oldframeEntityBase + oldindex) % cl->numParseEntities].number
			             : 9999;
		}
	}
	if (Demo_IsRecordingClip())
		MSG_WriteEntityIndex(&demo_defaultSnapInfo, &demo.playback->clipRecordingMsg, 0x3FF, 10);
	if (oldnum != 9999)
	{
		// the old frame's entities after the last the file named: unchanged
		int index = oldframeEntityBase + oldindex;
		do
		{
			cl->parseEntitiesBuf[cl->parseEntitiesIndex % cl->numParseEntities] =
				cl->parseEntitiesBuf[index % cl->numParseEntities];
			++index;
			++numVisibleEntities;
			++cl->parseEntitiesIndex;
		} while (index - oldframeEntityBase < oldframeEntityCount &&
		         cl->parseEntitiesBuf[index % cl->numParseEntities].number != 9999);
	}
	return numVisibleEntities;
}

// - Both: Demo_ParseSnapshot keeps the spawn debug buffer's length within demo.spawnDebugBuffer and stops the
//   profile data's lists at the end of the message (P0082, B0149, B0165). The length is a 16-bit value from the
//   file that the original copied into the 16384-byte buffer unchecked: up to 0x7FFF bytes, overwriting the demo
//   state after it, or -1 past the end of the message, a copy of nearly 2^64 bytes. And each list of the extra
//   network profile data goes on while MSG_ReadBit is non-zero, which past the end (-1) it always is. Here a bad
//   length marks the message overflowed, copies nothing and drops the film (Com_Error, as the original does for a
//   missing end marker); a list ends when its bit is not 1. Well-formed files are read exactly as the original.
// Whether the film being played is itself a clip someone saved (demoHeader.isDemoClip).
static bool Demo_IsPlayingDemoClip()
{
	return demo.state == DEMO_STATE_PLAYING && demo.header.isDemoClip;
}

static void MSG_WriteByteInline(msg_t *msg, int c)
{
	if (msg->cursize >= msg->maxsize)
	{
		msg->overflowed = 1;
		return;
	}
	msg->data[msg->cursize] = (unsigned char)c;
	++msg->cursize;
}

static void MSG_WriteLongInline(msg_t *msg, int c)
{
	int newsize = msg->cursize + 4;
	if (newsize > msg->maxsize)
	{
		msg->overflowed = 1;
		return;
	}
	*(int *)&msg->data[msg->cursize] = BigLong(c);
	msg->cursize = newsize;
}

// A section or list entry is present only when its bit reads 1: past the end of the message MSG_ReadBit returns -1,
// which the original takes as another entry, forever.
static bool Demo_ReadPresentBit(msg_t *msg)
{
	return MSG_ReadBit(msg) == 1;
}

// 009151A0  demo/demo_playback.cpp:7531 (inlined in the Store build)
static void Demo_ParseClientPackets(msg_t *msg)
{
	while (Demo_ReadPresentBit(msg))
	{
		MSG_ReadBits(msg, 5);
		while (Demo_ReadPresentBit(msg))
		{
			MSG_ReadLong(msg);
			MSG_ReadBit(msg);
		}
	}
}

// 1405ED3D0 (P0082): the faithful reader (src/demo/demo_playback.cpp) with the spawn debug buffer's length kept
// within demo.spawnDebugBuffer and the profile data's lists ended at the end of the message.
// The faithful notes: Reads one
// recorded snapshot: its header, match state, player states, entities, clients and actors, glass, the extra network
// profile data, the spawn debug buffer and the custom information, writing the same snapshot to the clip being
// recorded, then commits it to cl as CL_ParseSnapshot does. The spawn debug buffer's length comes from the file and
// is not checked against demo.spawnDebugBuffer's 16384 bytes (records/bugs.tsv B0149), and the profile data's
// lists never end past the end of the message (B0165).
void Demo_ParseSnapshot(LocalClientNum_t localClientNum, msg_t *msg)
{
	T6_STATIC clSnapshot_t newSnap T6_AT("Demo_ParseSnapshot", "newSnap");

	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	clientConnection_t *clc = CL_GetLocalClientConnection(localClientNum);
	if (!(demo.state == DEMO_STATE_PLAYING && demo.playbackInited && demo.playback->clipState == DEMO_CLIP_PREVIEW))
		memcpy(&demo.playback->prevSnapshot, &demo.snapshot, sizeof(demoSnapshotData));
	svs.mapCenter[0] = cls.mapCenter[0];
	svs.mapCenter[1] = cls.mapCenter[1];
	svs.mapCenter[2] = cls.mapCenter[2];
	SV_SetServerStaticHeader();

	memset(&newSnap, 0, sizeof(newSnap));
	newSnap.serverCommandNum = clc->serverCommandSequence;
	newSnap.serverTime = MSG_ReadLong(msg);
	newSnap.physicsTime = MSG_ReadLong(msg);
	newSnap.messageNum = clc->serverMessageSequence;
	int deltaNum = MSG_ReadByte(msg);
	if (!deltaNum)
		newSnap.deltaNum = -1;
	else
		newSnap.deltaNum = newSnap.messageNum - deltaNum;
	newSnap.snapFlags = MSG_ReadByte(msg);
	demo.snapshot.messageNum = newSnap.messageNum;
	demo.snapshot.serverCommandNum = newSnap.serverCommandNum;
	demo.snapshot.serverTime = newSnap.serverTime;
	demo.snapshot.physicsTime = newSnap.physicsTime;
	demo.snapshot.snapFlags = newSnap.snapFlags;
	if (Demo_IsPlayingDemoClip())
	{
		demo.playback->originalFilmTime = newSnap.serverTime;
		demo.playback->clipServerTime += 100;
	}
	if (Demo_IsRecordingClip())
	{
		msg_t *clip = &demo.playback->clipRecordingMsg;
		MSG_WriteByteInline(clip, 12);  // svc_snapshot
		MSG_WriteLongInline(clip, newSnap.serverTime);
		MSG_WriteLongInline(clip, newSnap.physicsTime);
		MSG_WriteByteInline(clip, deltaNum);
		MSG_WriteByteInline(clip, newSnap.snapFlags);
	}

	newSnap.valid = 1;
	Demo_ReadMatchState(localClientNum, msg, newSnap.serverTime);
	newSnap.parseMatchStateIndex = cl->parseMatchStateIndex - 1;
	newSnap.ps = Demo_ReadPlayerStates(localClientNum, msg, newSnap.serverTime);
	newSnap.numEntities = Demo_ReadPacketEntities(localClientNum, msg, newSnap.serverTime, newSnap.deltaNum);
	newSnap.parseEntitiesIndex = cl->parseEntitiesIndex - newSnap.numEntities;
	newSnap.numClients = Demo_ReadPacketClients(localClientNum, msg, newSnap.serverTime, newSnap.deltaNum);
	newSnap.parseClientsIndex = cl->parseClientsIndex - newSnap.numClients;
	newSnap.numActors = Demo_ReadPacketActors(localClientNum, msg, newSnap.serverTime, newSnap.deltaNum);
	newSnap.parseActorsIndex = cl->parseActorsIndex - newSnap.numActors;
	if (clGlasses)
		GlassesClient_ParseSnapshot(0, localClientNum, msg, false);
	if (demo.header.hasExtraNetworkProfileData)
	{
		// the extra network profile data, read and dropped
		if (Demo_ReadPresentBit(msg))
		{
			MSG_ReadLong(msg);
			MSG_ReadLong(msg);
		}
		if (Demo_ReadPresentBit(msg))
			MSG_ReadLong(msg);
		while (Demo_ReadPresentBit(msg))
		{
			MSG_ReadBits(msg, 5);
			MSG_ReadLong(msg);
		}
		while (Demo_ReadPresentBit(msg))
		{
			MSG_ReadBits(msg, 5);
			MSG_ReadShort(msg);
		}
		Demo_ParseClientPackets(msg);
		// the Store's last section has a list of byte and short pairs after the server's long
		while (Demo_ReadPresentBit(msg))
		{
			MSG_ReadBits(msg, 5);
			MSG_ReadLong(msg);
			int count = MSG_ReadShort(msg);
			for (int i = 0; i < count; ++i)
			{
				// MSG_ReadByte, inlined, its value unused
				if (msg->readcount < msg->cursize + msg->splitSize)
					++msg->readcount;
				else
					msg->overflowed = 1;
				MSG_ReadShort(msg);
			}
		}
	}
	if (Demo_ReadPresentBit(msg))
	{
		int length = MSG_ReadShort(msg);
		if (length < 0 || length > (int)sizeof(demo.spawnDebugBuffer))
		{
			// past the end of the message (-1) or longer than the buffer: a corrupt file, nothing is copied
			demo.spawnDebugBufferPos = 0;
			msg->overflowed = 1;
			Com_Error(ERR_DROP, "Demo_ParseSnapshot: bad spawn debug buffer length %i", length);
			return;
		}
		demo.spawnDebugBufferPos = length;
		MSG_ReadData(msg, demo.spawnDebugBuffer, demo.spawnDebugBufferPos);
		if (MSG_ReadBit(msg))
			Com_Error(ERR_DROP, "End of spawn debug buffer not found. This is terminal.");
	}
	else
	{
		demo.spawnDebugBufferPos = 0;
	}
	bool hasCustomInformation = MSG_ReadBit(msg) != 0;
	if (hasCustomInformation)
		Demo_ReadCustomSnapshotInformation(localClientNum, msg);

	if (Demo_IsRecordingClip())
	{
		msg_t *clip = &demo.playback->clipRecordingMsg;
		if (clGlasses)
			GlassCl_WriteDemoSnapshot(0, clip);
		if (demo.header.hasExtraNetworkProfileData)
		{
			// none of the profile data's six sections
			for (int i = 0; i < 6; ++i)
				MSG_WriteBitInline(clip, false);
		}
		MSG_WriteBitInline(clip, false);  // no spawn debug buffer
		if (hasCustomInformation)
		{
			MSG_WriteBitInline(clip, true);
			Demo_WriteCustomSnapshotInformation(localClientNum, clip);
		}
		else
		{
			MSG_WriteBitInline(clip, false);
		}
		MSG_WriteByteInline(clip, 14);  // svc_EOF
	}

	// SV_GetServerStaticHeader, inlined
	svs.nextCachedSnapshotFrames = svsHeader.nextCachedSnapshotFrames;
	svs.nextCachedSnapshotMatchStates = svsHeader.nextCachedSnapshotMatchStates;
	svs.nextCachedSnapshotEntities = svsHeader.nextCachedSnapshotEntities;
	svs.nextCachedSnapshotClients = svsHeader.nextCachedSnapshotClients;
	svs.nextCachedSnapshotActors = svsHeader.nextCachedSnapshotActors;
	svs.archivedEntityCount = svsHeader.archivedEntityCount;

	if (Demo_IsPlayingDemoClip())
	{
		newSnap.serverTime = demo.playback->clipServerTime;
		newSnap.physicsTime = demo.playback->clipServerTime;
	}
	else if (Demo_ShouldGenerateKeyFrameSnapshot(localClientNum, newSnap.serverTime))
	{
		Demo_GenerateKeyFrameSnapshot(localClientNum, &demo.snapshot);
	}
	Demo_SetupPlaybackForClient(localClientNum, &newSnap.ps);

	// the snapshots between the last one and this one are lost
	int oldMessageNum = cl->snap.messageNum + 1;
	if (newSnap.messageNum - oldMessageNum >= cl->packetBackupCount)
		oldMessageNum = newSnap.messageNum - cl->packetBackupCount + 1;
	for (; oldMessageNum < newSnap.messageNum; ++oldMessageNum)
		cl->snapshots[oldMessageNum & cl->packetBackupMask].valid = 0;
	cl->snap = newSnap;
	cl->snap.ping = 999;
	cl->snapshots[cl->snap.messageNum & cl->packetBackupMask] = cl->snap;
	cl->newSnapshots = 1;
	cl->snapServerTime = newSnap.serverTime;
}

// - Both: Demo_Load reads a film's blocks only within the film and the 64 KB buffers (P0083, B0167). A block's
//   compressed size from the file went straight to memcpy into demo.memBlock.compressedMsgBuf (past it, the
//   demo's playback pointer), its expanded size was the decompressor's room in msgBuf0, and the reads ran past the
//   end of the film in memory. Here a size outside [0, 0x10000], or a block that runs past the end, drops the film
//   (EXE_ERR_INVALID_DEMO_FILE, as Demo_ReadFooter does) with nothing copied. Well-formed films load as before.
extern int msgInit __asm__("t6s@qcommon/msg.cpp@@msgInit");
extern "C" void MSG_InitHuffman();
T6_STATIC demoFileBuffer_t s_demoFileBuffer T6_AT("", "s_demoFileBuffer");

static void MSG_InitInline(msg_t *buf, unsigned char *data, int length)
{
	if (!msgInit)
		MSG_InitHuffman();
	memset(buf, 0, sizeof(*buf));
	buf->data = data;
	buf->maxsize = length;
}

static bool Demo_BlockSizesFit(int compressedSize, int uncompressedSize)
{
	return compressedSize >= 0 && compressedSize <= (int)sizeof(demo.memBlock.compressedMsgBuf) &&
	       uncompressedSize >= 0 && uncompressedSize <= (int)sizeof(demo.msgBuf0);
}

// The film is corrupt: nothing more is read from it.
static void Demo_RejectBlock()
{
	demo.memBlock.compressedSize = 0;
	demo.memBlock.uncompressedSize = 0;
	demo.msg.cursize = 0;
	demo.msg.data = demo.msgBuf0;
	demo.msg.overflowed = 1;
	Com_Error(ERR_DROP, "EXE_ERR_INVALID_DEMO_FILE");
}

// 1405DF380 (P0083): the faithful loader (src/demo/demo_playback.cpp) with every read kept in the film and every
// size kept in the 64 KB buffers.
void Demo_Load()
{
	int bytesRead = 0;
	memset(demo.memBlock.compressedMsgBuf, 0, sizeof(demo.memBlock.compressedMsgBuf));
	MSG_InitInline(&demo.msg, demo.msgBuf0, sizeof(demo.msgBuf0));
	if (demo.playbackInited && demo.playback->clipState == DEMO_CLIP_PREVIEW)
	{
		demoPlayback *playback = demo.playback;
		int index = playback->clipPreviewBufferIndex;
		int compressedSize = *(int *)&playback->mainClipRecordingBuf[index];
		int uncompressedSize = *(int *)&playback->mainClipRecordingBuf[index + 4];
		if (index < 0 || !Demo_BlockSizesFit(compressedSize, uncompressedSize))
		{
			Demo_RejectBlock();
			return;
		}
		demo.memBlock.compressedSize = compressedSize;
		demo.memBlock.uncompressedSize = uncompressedSize;
		playback->clipPreviewBufferIndex = index + 8;
		memcpy(demo.memBlock.compressedMsgBuf, &playback->mainClipRecordingBuf[index + 8], compressedSize);
		playback->clipPreviewBufferIndex += compressedSize;
	}
	else
	{
		unsigned char *buffer = s_demoFileBuffer.buffer;
		int size = s_demoFileBuffer.size;
		int pos = s_demoFileBuffer.readPos;
		int compressedSize;
		do
		{
			if (!buffer || pos < 0 || pos > size - 4)
			{
				Demo_RejectBlock();
				return;
			}
			bytesRead += 4;
			compressedSize = *(int *)&buffer[pos];
			pos += 4;
			s_demoFileBuffer.readPos = pos;
		} while (!compressedSize);
		if (pos > size - 4)
		{
			Demo_RejectBlock();
			return;
		}
		int uncompressedSize = *(int *)&buffer[pos];
		pos += 4;
		if (!Demo_BlockSizesFit(compressedSize, uncompressedSize) || compressedSize > size - pos)
		{
			Demo_RejectBlock();
			return;
		}
		demo.memBlock.compressedSize = compressedSize;
		demo.memBlock.uncompressedSize = uncompressedSize;
		s_demoFileBuffer.readPos = pos;
		memcpy(demo.memBlock.compressedMsgBuf, &buffer[pos], compressedSize);
		s_demoFileBuffer.readPos = pos + compressedSize;
		__atomic_fetch_add(&demo.totalSize, compressedSize + 4 + bytesRead, __ATOMIC_SEQ_CST);
	}
	demo.msg.cursize = Com_DecompressWithZLib(demo.memBlock.compressedMsgBuf, demo.memBlock.compressedSize,
		demo.msgBuf0, demo.memBlock.uncompressedSize);
	demo.msg.data = demo.msgBuf0;
}


// - Both: Demo_ReadFooter keeps a film's footer inside the film and its contents within their arrays, and checks the
//   header read just before it (P0084, B0168, B0169).
//   The footer's size from the end of the film chose where to read with no bound; its block's sizes went to memcpy
//   into the 64 KB compressedMsgBuf (past it, demo.playback) and to the decompressor's room in msgBuf1; and the
//   counts of tagged players, connected players, bookmarks and helicopter patches filled arrays of 30, 50, 2500 and
//   32 (the last copied on into heli_height_lock_patches) without a limit. Here any of those makes the footer
//   invalid, as a wrong version does (Com_Error with a handle, false without). The header's player count (0 to 255
//   from the file) indexes the snapshot's 18 player and client states in every snapshot that follows; the Store
//   reads the header inline in Demo_ProcessPlayback, which calls this next and gives up on the film when it fails,
//   so a count over 18 or a default client outside the players is refused here. Well-formed films read as before.
static bool Demo_InvalidFooter(int handle)
{
	if (handle)
	{
		Com_Error(ERR_DROP, "EXE_ERR_INVALID_DEMO_FILE");
		return false;
	}
	s_demoFileBuffer.readPos = 0;
	return false;
}

// 1405EE2A0 (P0084): the faithful reader (src/demo/demo_playback.cpp) with the footer kept inside the film, its
// block within the 64 KB buffers and its counts within their arrays; a footer that breaks one is an invalid film, as
// a wrong version is. The faithful notes: Reads the footer at the end of the
// film in memory: its size and version, then a compressed block (as Demo_Load reads one) expanded into msgBuf1, and
// from that the footer's times, tagged players, names, connected players, bookmarks and helicopter patches. The
// Store has no footer file of its own: with no handle it builds the server's file name and reads the same buffer.
// Nothing from the file is checked: the footer size picks where to read without a bound, the block's sizes go to
// memcpy and the decompressor as Demo_Load's do, and the four counts fill arrays of 30, 50, 2500 and 32 (the last
// also copied into heli_height_lock_patches) without a limit (records/bugs.tsv B0168).
bool Demo_ReadFooter(char *name, int handle)
{
#define DEMO_FOOTER_INVALID() return Demo_InvalidFooter(handle)
	if (!handle)
		va("%s.demo", name);
	// The film's header, read just before (inlined in Demo_ProcessPlayback 1405E9510, which calls this next and stops
	// when it fails): its player count indexes demo.snapshot's 18 player and client states in every snapshot, and
	// its default client must be one of them or none, as the server's assert in Demo_ReadHeader says (B0169).
	int maxClients = demo.header.maxClients;
	int defaultClient = demo.header.defaultClient;
	if (maxClients < 0 || maxClients > (int)(sizeof(demo.snapshot.ps) / sizeof(demo.snapshot.ps[0])) ||
	    ((defaultClient < 0 || defaultClient >= maxClients) && defaultClient != -1))
		DEMO_FOOTER_INVALID();
	unsigned char *buffer = s_demoFileBuffer.buffer;
	int end = s_demoFileBuffer.size;
	if (!buffer || end < 16)
		DEMO_FOOTER_INVALID();
	int pos = end - 8;
	s_demoFileBuffer.readPos = pos;
	int numBytesToRead = *(int *)&buffer[pos];
	s_demoFileBuffer.readPos = pos + 4;
	int versionEnd = *(int *)&buffer[pos + 4];
	s_demoFileBuffer.readPos = pos + 8;
	if (versionEnd != demo.header.version)
	{
		if (handle)
		{
			Com_Error(ERR_DROP, "EXE_ERR_INVALID_DEMO_FILE");
			return false;
		}
		s_demoFileBuffer.readPos = 0;
		return false;
	}
	// the footer's block, its size and version and the 8 bytes of sizes before it must lie in the film
	if (numBytesToRead < 8 || numBytesToRead > end - 8)
		DEMO_FOOTER_INVALID();
	int start = end - numBytesToRead;
	s_demoFileBuffer.readPos = start - 8;
	int compressedSize = *(int *)&buffer[start - 8];
	int uncompressedSize = *(int *)&buffer[start - 4];
	if (compressedSize < 0 || compressedSize > (int)sizeof(demo.memBlock.compressedMsgBuf) ||
	    compressedSize > end - 8 - start || uncompressedSize < 0 || uncompressedSize > (int)sizeof(demo.msgBuf1))
		DEMO_FOOTER_INVALID();
	s_demoFileBuffer.readPos = start - 4;
	demo.memBlock.compressedSize = compressedSize;
	demo.memBlock.uncompressedSize = uncompressedSize;
	s_demoFileBuffer.readPos = start;
	memcpy(demo.memBlock.compressedMsgBuf, &buffer[start], compressedSize);
	s_demoFileBuffer.readPos = start + compressedSize;
	memset(demo.msgBuf1, 0, sizeof(demo.msgBuf1));
	msg_t msg;
	MSG_InitInline(&msg, demo.msgBuf1, sizeof(demo.msgBuf1));
	msg.cursize = Com_DecompressWithZLib(demo.memBlock.compressedMsgBuf, demo.memBlock.compressedSize, demo.msgBuf1,
		demo.memBlock.uncompressedSize);

	demoFooter *footer = &demo.footer;
	footer->version = MSG_ReadLong(&msg);
	if (footer->version != demo.header.version)
	{
		if (handle)
		{
			Com_Error(ERR_DROP, "EXE_ERR_INVALID_DEMO_FILE");
			return false;
		}
		s_demoFileBuffer.readPos = 0;
		return false;
	}
	footer->startTime = MSG_ReadLong(&msg);
	footer->endTime = MSG_ReadLong(&msg);
	footer->info.taggedPlayers.count = MSG_ReadLong(&msg);
	if (footer->info.taggedPlayers.count > 30)
		DEMO_FOOTER_INVALID();
	for (int i = 0; i < footer->info.taggedPlayers.count; ++i)
		footer->info.taggedPlayers.playerIndex[i] = MSG_ReadLong(&msg);  // B0168: count is not checked against 30
	MSG_ReadString(&msg, footer->info.gameType, sizeof(footer->info.gameType));
	MSG_ReadString(&msg, footer->info.mapName, sizeof(footer->info.mapName));
	MSG_ReadString(&msg, footer->info.zmGameModeGroup, sizeof(footer->info.zmGameModeGroup));
	MSG_ReadString(&msg, footer->info.zmMapStartLoc, sizeof(footer->info.zmMapStartLoc));
	MSG_ReadString(&msg, footer->info.authorName, sizeof(footer->info.authorName));
	MSG_ReadString(&msg, footer->info.name, sizeof(footer->info.name));
	footer->info.isModifiedName = MSG_ReadBit(&msg) != 0;
	MSG_ReadString(&msg, footer->info.description, sizeof(footer->info.description));
	footer->info.isModifiedDescription = MSG_ReadBit(&msg) != 0;
	footer->info.createTime = MSG_ReadLong(&msg);
	footer->numConnectedPlayers = MSG_ReadLong(&msg);
	if (footer->numConnectedPlayers > 50)
		DEMO_FOOTER_INVALID();
	for (int i = 0; i < footer->numConnectedPlayers; ++i)  // B0168: not checked against 50
	{
		demoConnectedPlayers *player = &footer->connectedPlayers[i];
		player->playerIndex = (unsigned char)MSG_ReadByte(&msg);
		player->clientNum = (ClientNum_t)MSG_ReadByte(&msg);
		player->xuid = MSG_ReadInt64(&msg);
		player->connectTime = MSG_ReadLong(&msg);
		player->disconnectTime = MSG_ReadLong(&msg);
		player->assignedTeam = MSG_ReadByte(&msg);
		player->assignedFFATeam = MSG_ReadByte(&msg);
	}
	footer->numDefaultBookmarks = MSG_ReadLong(&msg);
	if (footer->numDefaultBookmarks > 2500)
		DEMO_FOOTER_INVALID();
	for (int i = 0; i < footer->numDefaultBookmarks; ++i)  // B0168: not checked against 2500
	{
		demoDefaultBookmark *bookmark = &footer->defaultBookmarks[i];
		bookmark->type = MSG_ReadByte(&msg);
		bookmark->time = MSG_ReadLong(&msg);
		bookmark->clientNum1 = MSG_ReadByte(&msg);
		bookmark->clientNum2 = MSG_ReadByte(&msg);
		bookmark->entityNumber = MSG_ReadLong(&msg);
		bookmark->eType = MSG_ReadShort(&msg);
		bookmark->roundNumber = MSG_ReadByte(&msg);
		bookmark->entBirthTime = MSG_ReadLong(&msg);
		bookmark->overrideEntityCamera = MSG_ReadBit(&msg) != 0;
		bookmark->scoreEventPriority = MSG_ReadByte(&msg);
	}
	footer->numHeliPatches = MSG_ReadLong(&msg);
	if (footer->numHeliPatches > 32)
		DEMO_FOOTER_INVALID();
	for (int i = 0; i < footer->numHeliPatches; ++i)  // B0168: not checked against 32
	{
		demoHeliPatches *patch = &footer->heliPatches[i];
		patch->brushmodel = MSG_ReadLong(&msg);
		patch->origin.v[0] = MSG_ReadFloat(&msg);
		patch->origin.v[1] = MSG_ReadFloat(&msg);
		patch->origin.v[2] = MSG_ReadFloat(&msg);
		patch->targetname = (unsigned short)MSG_ReadShort(&msg);
		patch->enabled = MSG_ReadBit(&msg) != 0;
	}
	num_heli_height_lock_patches = footer->numHeliPatches;
	if (footer->numHeliPatches > 0)
		memcpy(heli_height_lock_patches, footer->heliPatches, (size_t)(unsigned)footer->numHeliPatches * sizeof(demoHeliPatches));
	if (!handle)
		s_demoFileBuffer.readPos = 0;
	return true;
#undef DEMO_FOOTER_INVALID
}


// - Both: Demo_ReadPacketClients keeps a film's client numbers within demo.snapshot.client[18] (P0085, B0170). Five
//   bits give up to 31 and the one-bit step adds one to the last number without end, so a crafted film wrote client
//   states (0x120 bytes each) past the array, over the actor states and the demo state after them. A number outside
//   the 18 now marks the message overflowed and ends the frame's client list, as a message that runs out does.
// 009107D0  demo/demo_playback.cpp:1296 Demo_SwitchPlayerInternal(localClientNum, false, -1, false), as the Store
// inlines it into Demo_ReadPacketClients: follow the next player who is in the game. The loop runs over the film's
// header.maxClients and reads demo.snapshot.client[] and ps[] for each (18 of them; records/bugs.tsv B0169).
static void Demo_SwitchToNextPlayer(LocalClientNum_t localClientNum)
{
	int current = Dvar_GetInt(demo_client);
	int next = current;
	int maxClients = demo.header.maxClients;
	if (maxClients <= 0)
		return;
	for (int i = 0; i < maxClients; ++i)
	{
		++next;
		if (next >= maxClients)
			next = 0;
		else if (next < 0)
			next = maxClients - 1;
		if (demo.snapshot.client[next].clientIndex >= 0 && demo.snapshot.ps[next].commandTime &&
		    demo.snapshot.ps[next].clientNum == next && current != next)
		{
			Demo_SetupForPlayerSwitch(localClientNum);
			Dvar_SetIntFromSource(demo_client, next, DVAR_SOURCE_INTERNAL);
			break;
		}
	}
	if (current != next)
	{
		// Demo_SetWorldFogSnapTransition, inlined: cg_t.refdef.worldFogSnapTransition (refdef_t has no Store
		// layout here yet)
		*((unsigned char *)cgArray + 0x6472C) = 1;
	}
}

// 1405EC1F0 (P0085): the faithful reader (src/demo/demo_playback.cpp) with the client number kept within
// demo.snapshot.client[18]. The faithful notes: (Demo_ReadPacketClients, without its Demo_Printf; it inlines
// MSG_ReadEntityIndex(msg, 5), the clip writes, Dvar_GetInt(demo_client), Demo_GetClipState and the removal path's
// MSG_WriteDeltaClient). Merges the recorded frame's client states into the parse-client ring like
// CL_ParsePacketEntities does entities, keeping a copy of each in demo.snapshot.client[]; when the client being
// followed leaves, it switches to a live one or the next. The client number from the file indexes
// demo.snapshot.client[18] unchecked: five bits give up to 31, and the one-bit step adds one to the last number with
// no end at all, so a crafted film writes client states past the array (records/bugs.tsv B0170).
int Demo_ReadPacketClients(LocalClientNum_t localClientNum, msg_t *msg, int time, int deltaNum)
{
	int oldindex = 0;
	const int numClients = MSG_ReadBits(msg, 5);
	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	const int followedClient = Dvar_GetInt(demo_client);
	const int oldframeClientBase = demo.prevNumParsedClients;
	const int oldframeClientCount = (cl->parseClientsIndex - oldframeClientBase) % cl->numParseClients;
	demo.prevNumParsedClients = cl->parseClientsIndex;
	demo.snapshot.prevNumClients = numClients;
	int oldnum = deltaNum < 0 ? 9999 : cl->parseClientsBuf[oldframeClientBase % cl->numParseClients].clientIndex;
	if (Demo_IsRecordingClip())
	{
		MSG_WriteBitsInline(&demo.playback->clipRecordingMsg, numClients, 5);
		demo.playback->clipRecordingMsg.lastEntityRef = -1;
	}
	msg->lastEntityRef = -1;  // MSG_ClearLastReferencedEntity

	while (!msg->overflowed && MSG_ReadBit(msg))
	{
		// MSG_ReadEntityIndex(msg, 5), inlined
		int newnum;
		if (MSG_ReadBit(msg))
			newnum = ++msg->lastEntityRef;
		else
			newnum = msg->lastEntityRef = MSG_ReadBits(msg, 5);
		if (newnum < 0 || newnum >= (int)(sizeof(demo.snapshot.client) / sizeof(demo.snapshot.client[0])))
		{
			// not one of the film's 18 clients (or past the end of the message): a corrupt frame
			msg->overflowed = 1;
			break;
		}

		if (oldnum < newnum)
		{
			// clients the file left out of this frame: unchanged
			do
			{
				cl->parseClientsBuf[cl->parseClientsIndex % cl->numParseClients] =
					cl->parseClientsBuf[(oldframeClientBase + oldindex) % cl->numParseClients];
				++oldindex;
				++cl->parseClientsIndex;
				oldnum = oldindex < oldframeClientCount
				             ? cl->parseClientsBuf[(oldframeClientBase + oldindex) % cl->numParseClients].clientIndex
				             : 9999;
			} while (oldnum < newnum);
		}
		const clientState_s *from =
			oldnum == newnum ? &cl->parseClientsBuf[(oldframeClientBase + oldindex) % cl->numParseClients] : 0;
		clientState_s *to = &cl->parseClientsBuf[cl->parseClientsIndex % cl->numParseClients];
		const int removed = MSG_ReadDeltaClient(msg, time, from, to, newnum);
		if (Demo_IsRecordingClip())
		{
			if (!removed)
			{
				MSG_WriteDeltaClient(&demo_defaultSnapInfo, &demo.playback->clipRecordingMsg, time, from, to, 1);
			}
			else
			{
				// MSG_WriteDeltaClient(.., from, NULL, 1), inlined: its field lists are looked up and not used
				msg_t *clip = &demo.playback->clipRecordingMsg;
				MSG_GetNetFieldList(NET_FIELD_TYPE_CLIENT_STATE, demo_defaultSnapInfo.demoSnapshot);
				MSG_GetNetFieldList(NET_FIELD_TYPE_CLIENT_STATE, demo_defaultSnapInfo.demoSnapshot);
				clientState_s none;
				if (!from)
				{
					memset(&none, 0, sizeof(none));
					from = &none;
				}
				MSG_WriteEntityRemoval(&demo_defaultSnapInfo, clip, (unsigned char *)from, 5, true);
			}
		}
		if (!removed)
		{
			demo.snapshot.client[newnum] = *to;  // B0170: newnum is not checked against 18
			++cl->parseClientsIndex;
		}
		else
		{
			if (!Demo_IsPlayingDemoClip() && !Demo_IsClipPreviewRunning() &&
			    followedClient == demo.snapshot.client[newnum].clientIndex &&
			    !Demo_SwitchPlayerInternal(localClientNum, false, -1, true))
				Demo_SwitchToNextPlayer(localClientNum);
			demo.snapshot.client[newnum] = demo_defaultClientState;
		}
		if (oldnum == newnum)
		{
			++oldindex;
			oldnum = oldindex < oldframeClientCount
			             ? cl->parseClientsBuf[(oldframeClientBase + oldindex) % cl->numParseClients].clientIndex
			             : 9999;
		}
	}
	if (Demo_IsRecordingClip())
		MSG_WriteBitInline(&demo.playback->clipRecordingMsg, false);
	if (oldnum != 9999)
	{
		// the old frame's clients after the last the file named: unchanged
		int index = oldframeClientBase + oldindex;
		do
		{
			cl->parseClientsBuf[cl->parseClientsIndex % cl->numParseClients] =
				cl->parseClientsBuf[index % cl->numParseClients];
			++index;
			++cl->parseClientsIndex;
		} while (index - oldframeClientBase < oldframeClientCount &&
		         cl->parseClientsBuf[index % cl->numParseClients].clientIndex != 9999);
	}
	return numClients;
}


// - Both: Demo_ReadPacketActors keeps a film's actor numbers within demo.snapshot.actor[32] (P0086, B0171). The
//   one-bit step adds one to the last number without end and a read past the end of the message gives -1, so a
//   crafted film wrote actor states (0x64 bytes each) past or before the array. A number outside the 32 now marks the
//   message overflowed and ends the frame's actor list, as a message that runs out does.
// 1405ECB80 (P0086): the faithful reader (src/demo/demo_playback.cpp) with the actor number kept within
// demo.snapshot.actor[32]. The faithful notes: (Demo_ReadPacketActors, without its Demo_Printf; it inlines
// MSG_ReadEntityIndex(msg, 5), the clip writes and the removal path's MSG_WriteDeltaActor). Merges the recorded
// frame's actor states into the parse-actor ring, keeping a copy of each in demo.snapshot.actor[]. An actor the old
// frame lacks is read against an all-zero state. The actor number from the file indexes demo.snapshot.actor[32]
// unchecked: the one-bit step adds one to the last number with no end and a read past the end of the message gives
// -1, so a crafted film writes actor states past (or before) the array (records/bugs.tsv B0171).
int Demo_ReadPacketActors(LocalClientNum_t localClientNum, msg_t *msg, int time, int deltaNum)
{
	int oldindex = 0;
	const int numActors = MSG_ReadLong(msg);
	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	const int oldframeActorBase = demo.prevNumParsedActors;
	const int oldframeActorCount = (cl->parseActorsIndex - oldframeActorBase) % cl->numParseActors;
	demo.prevNumParsedActors = cl->parseActorsIndex;
	int oldnum;
	if (deltaNum < 0 || oldframeActorCount <= 0)
		oldnum = 9999;
	else
		oldnum = cl->parseActorsBuf[oldframeActorBase % cl->numParseActors].actorIndex;
	demo.snapshot.prevNumActors = numActors;
	msg->lastEntityRef = -1;  // MSG_ClearLastReferencedEntity
	if (Demo_IsRecordingClip())
	{
		MSG_WriteLongInline(&demo.playback->clipRecordingMsg, numActors);
		demo.playback->clipRecordingMsg.lastEntityRef = -1;
	}

	while (!msg->overflowed && MSG_ReadBit(msg))
	{
		// MSG_ReadEntityIndex(msg, 5), inlined
		int newnum;
		if (MSG_ReadBit(msg))
			newnum = ++msg->lastEntityRef;
		else
			newnum = msg->lastEntityRef = MSG_ReadBits(msg, 5);
		if (newnum < 0 || newnum >= (int)(sizeof(demo.snapshot.actor) / sizeof(demo.snapshot.actor[0])))
		{
			// not one of the film's 32 actors (or past the end of the message): a corrupt frame
			msg->overflowed = 1;
			break;
		}

		if (oldnum < newnum)
		{
			// actors the file left out of this frame: unchanged
			do
			{
				cl->parseActorsBuf[cl->parseActorsIndex % cl->numParseActors] =
					cl->parseActorsBuf[(oldframeActorBase + oldindex) % cl->numParseActors];
				++oldindex;
				++cl->parseActorsIndex;
				oldnum = oldindex < oldframeActorCount
				             ? cl->parseActorsBuf[(oldframeActorBase + oldindex) % cl->numParseActors].actorIndex
				             : 9999;
			} while (oldnum < newnum);
		}
		actorState_s none;
		const actorState_s *from;
		if (oldnum == newnum)
		{
			from = &cl->parseActorsBuf[(oldframeActorBase + oldindex) % cl->numParseActors];
		}
		else
		{
			memset(&none, 0, sizeof(none));
			from = &none;
			if (Demo_IsRecordingClip())
				demo_defaultSnapInfo.fromBaseline = true;
		}
		actorState_s *to = &cl->parseActorsBuf[cl->parseActorsIndex % cl->numParseActors];
		const int removed = MSG_ReadDeltaActor(msg, time, from, to, newnum);
		if (Demo_IsRecordingClip())
		{
			msg_t *clip = &demo.playback->clipRecordingMsg;
			if (!removed)
			{
				MSG_WriteDeltaActor(&demo_defaultSnapInfo, clip, time, from, to, 1);
			}
			else
			{
				// MSG_WriteDeltaActor(.., from, NULL, 1), inlined: its field lists are looked up and not used
				MSG_GetNetFieldList(NET_FIELD_TYPE_ACTORSTATE, demo_defaultSnapInfo.demoSnapshot);
				MSG_GetNetFieldList(NET_FIELD_TYPE_ACTORSTATE, demo_defaultSnapInfo.demoSnapshot);
				MSG_WriteEntityRemoval(&demo_defaultSnapInfo, clip, (unsigned char *)from, 5, true);
			}
			demo_defaultSnapInfo.fromBaseline = false;
		}
		if (!removed)
		{
			demo.snapshot.actor[newnum] = *to;  // B0171: newnum is not checked against 32
			++cl->parseActorsIndex;
		}
		else
		{
			demo.snapshot.actor[newnum] = demo_defaultActorState;
		}
		if (oldnum == newnum)
		{
			++oldindex;
			oldnum = oldindex < oldframeActorCount
			             ? cl->parseActorsBuf[(oldframeActorBase + oldindex) % cl->numParseActors].actorIndex
			             : 9999;
		}
	}
	if (Demo_IsRecordingClip())
		MSG_WriteBitInline(&demo.playback->clipRecordingMsg, false);
	if (oldnum != 9999)
	{
		// the old frame's actors after the last the file named: unchanged
		int index = oldframeActorBase + oldindex;
		do
		{
			cl->parseActorsBuf[cl->parseActorsIndex % cl->numParseActors] =
				cl->parseActorsBuf[index % cl->numParseActors];
			++index;
			++cl->parseActorsIndex;
		} while (index - oldframeActorBase < oldframeActorCount &&
		         cl->parseActorsBuf[index % cl->numParseActors].actorIndex != 9999);
	}
	return numActors;
}

#endif
