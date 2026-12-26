// enhanced/gfx_d3d/hdr.cpp: what the renderers' HDR pictures share (P0194, docs/hdr.md; enhanced/hdr.h): the settings, the
// display, and which of the game's shaders give way to tools/shaders/hdr.hlsl's.
#define T6_SOURCE "gfx_d3d/r_init.cpp"
#if defined(T6_STORE) && defined(_WIN32)
#include "enhanced/hdr.h"
#include "enhanced/hdr_dxbc.h"
#include "enhanced/win_display.h"
#include "gfx_d3d/r_store_local.h"
#include "universal/dvar.h"
#include <string.h>

const dvar_t *_Dvar_RegisterInt(const char *name, int value, int min, int max, unsigned int flags, const char *description);
void Com_Printf(int channel, const char *fmt, ...);
extern const dvar_t *r_brightness;

bool g_hdr;
static const dvar_t *r_hdr, *r_hdrWhite, *r_hdrPeak, *r_hdrState;
static HdrDisplay s_display;
static GfxImage *s_sceneCopy, *s_frameCopy;  // Hdr_ResolveDestination's two

enum HdrState : int
{
	HDR_STATE_DISPLAY_OFF = 0,  // the display isn't in HDR
	HDR_STATE_READY = 1,        // it is; the picture is not
	HDR_STATE_RUNNING = 2,
	HDR_STATE_REFUSED = 3,      // it is, and the graphics driver made no HDR swap chain
};

// IDXGIOutput6's description (dxgi1_6.h), which our headers don't have
struct HdrOutputDesc
{
	WCHAR deviceName[32];
	RECT desktop;
	BOOL attached;
	unsigned int rotation;
	HMONITOR monitor;
	unsigned int bitsPerColor;
	unsigned int colorSpace;
	float red[2], green[2], blue[2], white[2];
	float minLuminance, maxLuminance, maxFullFrameLuminance;
};
static_assert(sizeof(HdrOutputDesc) == 0x98, "DXGI_OUTPUT_DESC1");
static const unsigned int COLOR_SPACE_HDR10 = 12;  // DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020
static const GUID IID_IDXGIFactory1_Hdr = {0x770aae78, 0xf26f, 0x4dba, {0xa8, 0x29, 0x25, 0x3c, 0x83, 0xd1, 0xb3, 0x87}};
static const GUID IID_IDXGIOutput6_Hdr = {0x068346e8, 0xaaec, 0x4b84, {0xad, 0xd7, 0x13, 0x7f, 0x51, 0x3f, 0x77, 0xa1}};

template <typename Result, typename... Args>
static Result Call(void *object, unsigned int slot, Args... args)
{
	return (*reinterpret_cast<Result(WINAPI ***)(void *, Args...)>(object))[slot](object, args...);
}

static void ReleaseObject(void *object)
{
	Call<unsigned long>(object, 2);
}

// The monitor's description from DXGI, by a factory of its own: an older one doesn't see HDR turned on since
static bool OutputDesc(HMONITOR monitor, HdrOutputDesc *desc)
{
	typedef HRESULT(WINAPI *CreateFactory)(const GUID *iid, void **factory);
	const HMODULE dxgi = LoadLibraryA("dxgi.dll");
	const CreateFactory create = dxgi != nullptr ? reinterpret_cast<CreateFactory>(reinterpret_cast<void *>(GetProcAddress(dxgi, "CreateDXGIFactory1"))) : nullptr;
	void *factory = nullptr;
	if (create == nullptr || create(&IID_IDXGIFactory1_Hdr, &factory) < 0)
		return false;
	bool found = false;
	void *adapter, *output, *output6;
	for (unsigned int i = 0; !found && Call<HRESULT>(factory, 12, i, &adapter) >= 0; ++i)  // EnumAdapters1
	{
		for (unsigned int j = 0; !found && Call<HRESULT>(adapter, 7, j, &output) >= 0; ++j)  // EnumOutputs
		{
			if (Call<HRESULT>(output, 0, &IID_IDXGIOutput6_Hdr, &output6) >= 0)
			{
				found = Call<HRESULT>(output6, 27, desc) >= 0 && desc->monitor == monitor;  // GetDesc1
				ReleaseObject(output6);
			}
			ReleaseObject(output);
		}
		ReleaseObject(adapter);
	}
	ReleaseObject(factory);
	return found;
}

void Hdr_ReadDisplay(HMONITOR monitor)
{
	HdrOutputDesc desc;
	s_display = {};
	if (!OutputDesc(monitor, &desc))
		return;
	s_display.on = desc.colorSpace == COLOR_SPACE_HDR10;
	s_display.peak = desc.maxLuminance;
	s_display.white = Sys_MonitorSdrWhite(monitor);
}

bool Hdr_Wanted(HMONITOR monitor)
{
	r_hdr = _Dvar_RegisterInt("r_hdr", 0, 0, 1, 1, "HDR picture, on a display that is in HDR. A change waits for the next start");
	r_hdrWhite = _Dvar_RegisterInt("r_hdrWhite", 0, 0, 500, 1,
	                               "HDR: how bright white is, in nits (menus, the HUD, a white wall). 0: as bright as Windows has other programs");
	r_hdrPeak = _Dvar_RegisterInt("r_hdrPeak", 0, 0, 10000, 1, "HDR: the brightest the display gets, in nits. 0: what the display says");
	r_hdrState = _Dvar_RegisterInt("r_hdrState", 0, 0, 3, 0x40, "HDR now: 0 the display is not in HDR, 1 it is, 2 the picture is too, 3 the driver refused");
	Hdr_ReadDisplay(monitor);
	Dvar_SetIntFromSource(r_hdrState, s_display.on ? HDR_STATE_READY : HDR_STATE_DISPLAY_OFF, DVAR_SOURCE_INTERNAL);
	return s_display.on && Dvar_GetInt(r_hdr) != 0;
}

void Hdr_Settled(bool on)
{
	g_hdr = on;
	Dvar_SetIntFromSource(r_hdrState, on ? HDR_STATE_RUNNING : HDR_STATE_REFUSED, DVAR_SOURCE_INTERNAL);
	Com_Printf(8, on ? "HDR: on, white at %d nits, the display's peak %d nits\n" : "^3HDR: the graphics driver made no HDR swap chain\n",
	           static_cast<int>(s_display.white), static_cast<int>(s_display.peak));
}

static float White()
{
	const int chosen = Dvar_GetInt(r_hdrWhite);
	const float white = chosen > 0 ? static_cast<float>(chosen) : s_display.white > 0 ? s_display.white : 200.0f;
	return white < 80.0f ? 80.0f : white > 500.0f ? 500.0f : white;
}

float Hdr_Peak()
{
	const int chosen = Dvar_GetInt(r_hdrPeak);
	// (a display that gives no peak, or one no HDR display has, is taken for a common one)
	return chosen > 0 ? static_cast<float>(chosen) : s_display.peak >= 200.0f && s_display.peak <= 10000.0f ? s_display.peak : 1000.0f;
}

void Hdr_ShowConstants(float constants[4])
{
	const float white = White(), peak = Hdr_Peak();
	float brightness = Dvar_GetFloat(r_brightness);
	brightness = brightness > 1.0f ? 1.0f : brightness > 0.0f ? brightness : 0.0f;
	constants[0] = white;
	constants[1] = peak > white * 1.25f ? peak : white * 1.25f;  // white itself stays below the roll-off
	constants[2] = (brightness - 1.0f) * 0.2f;  // RB_SetGammaRamp's
	constants[3] = 0.0f;
}

// The game's shaders are known by the checksum their containers carry. bloom_apply is the patch zones' (multiplayer's and
// Zombies' are one program, compiled apart); bloom_apply_hq the code zones'.
const void *Hdr_PixelShader(const void *program, unsigned int *size)
{
	struct Replaced
	{
		unsigned int size;
		unsigned char checksum[16];
		const void *program;
		unsigned int programSize;
	};
	static const Replaced REPLACED[] = {
		{1692, {0x85, 0x99, 0x2c, 0x83, 0xfa, 0x45, 0xd0, 0xb6, 0x91, 0x24, 0x34, 0x09, 0xcd, 0xe1, 0xaf, 0x0c}, HDR_APPLY_PS, sizeof(HDR_APPLY_PS)},
		{1700, {0x51, 0x6f, 0xe9, 0xa0, 0x34, 0x3f, 0x19, 0x9a, 0xd0, 0x3b, 0xf7, 0xdc, 0x6f, 0x1d, 0x09, 0xae}, HDR_APPLY_PS, sizeof(HDR_APPLY_PS)},
		{7592, {0x23, 0x07, 0x6f, 0xc8, 0xf7, 0x75, 0x40, 0x71, 0xca, 0xc3, 0xe3, 0xc2, 0x6f, 0x50, 0x54, 0x38}, HDR_APPLY_HQ_PS, sizeof(HDR_APPLY_HQ_PS)},
	};
	if (g_hdr)
	{
		for (const Replaced &shader : REPLACED)
		{
			if (*size == shader.size && memcmp(static_cast<const unsigned char *>(program) + 4, shader.checksum, 16) == 0)
			{
				*size = shader.programSize;
				return shader.program;
			}
		}
	}
	return program;
}

void Hdr_SetFrameCopy(GfxImage *image)
{
	if (s_sceneCopy != nullptr)  // the targets' release finds its own there
		store_renderTargets[6].image = store_renderTargets[7].image = s_sceneCopy;
	s_frameCopy = image;
	s_sceneCopy = image != nullptr ? store_renderTargets[7].image : nullptr;
}

void Hdr_UseFrameCopy()
{
	if (s_frameCopy != nullptr)
		store_renderTargets[6].image = store_renderTargets[7].image = s_frameCopy;
}

GfxImage *Hdr_ResolveDestination(GfxImage *image, bool frame)
{
	if (s_frameCopy == nullptr || (image != s_sceneCopy && image != s_frameCopy))
		return image;
	GfxImage *const copy = frame ? s_frameCopy : s_sceneCopy;
	store_renderTargets[6].image = store_renderTargets[7].image = copy;
	return copy;
}
#endif
