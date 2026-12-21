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
#endif
