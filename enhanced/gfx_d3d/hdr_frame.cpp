// enhanced/gfx_d3d/hdr_frame.cpp: the HDR picture's frame in the Direct3D 11 renderer (P0194, docs/hdr.md; enhanced/hdr.h),
// and the game's functions that change for it: R_Resolve, Load_CreateMaterialPixelShader, RB_SetGammaRamp and
// R_GetBackBufferData. The other renderers' is enhanced/gfx_vk/hdr_frame.cpp.
#define T6_SOURCE "gfx_d3d/rb_backend.cpp"
#if defined(T6_STORE) && !defined(T6_EXPLICIT)
#include "enhanced/hdr.h"
#include "enhanced/hdr_dxbc.h"
#include "enhanced/render_targets.h"
#include "gfx_d3d/r_store_local.h"
#include "gfx_d3d/r_image_create.h"
#include <math.h>
#include <string.h>

extern const dvar_t *r_brightness;
extern const dvar_t *store_imageCreateDvar;

template <typename Result, typename... Args>
static Result Call(void *object, unsigned int slot, Args... args)
{
	return (*reinterpret_cast<Result(WINAPI ***)(void *, Args...)>(object))[slot](object, args...);
}

template <typename Object>
static void Drop(Object **object)
{
	if (*object != nullptr)
		Call<unsigned long>(*object, 2);  // Release
	*object = nullptr;
}

static const GUID IID_IDXGISwapChain4_Hdr = {0x3d585d5a, 0xbd4a, 0x489e, {0xb1, 0xf4, 0x3d, 0xbc, 0xb6, 0x45, 0x2f, 0xfb}};

static void *s_backBuffer;  // the swap chain's view, once the frame has its place in target 2
static void *s_device;      // whose objects these are
static void *s_context, *s_screenVs, *s_presentPs, *s_sdrPs, *s_constants;

// The HDR10 signal on the game's swap chain, made with ten bits a channel; false when the output can't take it. What
// the metadata says is explained in enhanced/gfx_dx12/dx_device.cpp.
bool Hdr_SetSignal(IDXGISwapChain *swapChain)
{
	void *swapChain4 = nullptr;
	if (Call<HRESULT>(swapChain, 0, &IID_IDXGISwapChain4_Hdr, &swapChain4) < 0 || swapChain4 == nullptr)
		return false;
	const unsigned int HDR10 = 12;  // DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020
	unsigned int support = 0;
	const bool taken = Call<HRESULT>(swapChain4, 37, HDR10, &support) >= 0 && (support & 1) &&  // CheckColorSpaceSupport
	                   Call<HRESULT>(swapChain4, 38, HDR10) >= 0;                               // SetColorSpace1
	if (taken)
	{
		const float peak = Hdr_Peak();
		struct
		{
			unsigned short red[2], green[2], blue[2], white[2];
			unsigned int brightest, darkest;
			unsigned short brightestContent, brightestAverage;
		} metadata = {{35400, 14600}, {8500, 39850}, {6550, 2300}, {15635, 16450}, static_cast<unsigned int>(peak), 1,
			static_cast<unsigned short>(peak), static_cast<unsigned short>(peak * 0.5f)};
		Call<HRESULT>(swapChain4, 40, 1u, static_cast<unsigned int>(sizeof(metadata)), &metadata);  // SetHDRMetaData
	}
	Drop(&swapChain4);
	return taken;
}

static bool MakeObjects()
{
	if (s_device == DX(device))
		return s_context != nullptr;
	Drop(&s_context);
	Drop(&s_screenVs);
	Drop(&s_presentPs);
	Drop(&s_sdrPs);
	Drop(&s_constants);
	s_device = DX(device);
	const D3D11_BUFFER_DESC desc = {16, D3D11_USAGE_DYNAMIC, D3D11_BIND_CONSTANT_BUFFER, D3D11_CPU_ACCESS_WRITE, 0, 0};
	if (Call<HRESULT>(s_device, 12, HDR_SCREEN_VS, sizeof(HDR_SCREEN_VS), static_cast<void *>(nullptr), &s_screenVs) < 0 ||
	    Call<HRESULT>(s_device, 15, HDR_PRESENT_PS, sizeof(HDR_PRESENT_PS), static_cast<void *>(nullptr), &s_presentPs) < 0 ||
	    Call<HRESULT>(s_device, 15, HDR_SDR_PS, sizeof(HDR_SDR_PS), static_cast<void *>(nullptr), &s_sdrPs) < 0 ||
	    Call<HRESULT>(s_device, 3, &desc, static_cast<const void *>(nullptr), &s_constants) < 0 ||
	    Call<HRESULT>(s_device, 27, 0u, &s_context) < 0)  // CreateDeferredContext
		Drop(&s_context);
	return s_context != nullptr;
}

static void MakeTarget(unsigned char index, GfxImage *image, const char *name)
{
	StoreRenderTarget &target = store_renderTargets[index];
	memset(&target, 0, sizeof(target));
	memset(image, 0, sizeof(*image));
	image->name = name;
	image->category = 5;  // as Image_AllocProg gives the other targets
	Store_ImageSetup(image, static_cast<int>(vidConfig.displayWidth), static_cast<int>(vidConfig.displayHeight), 1, 0x20003, HDR_FRAME_FORMAT, nullptr);
	if (image->texture.basemap == nullptr)
		return;
	ID3D11Resource *resource;
	ID3D11View_GetResource(static_cast<ID3D11View *>(static_cast<void *>(image->texture.basemap)), &resource);
	const unsigned int view[5] = {HDR_FRAME_FORMAT, 4u, 0u, 0u, 0u};  // D3D11_RENDER_TARGET_VIEW_DESC: TEXTURE2D
	if (Call<HRESULT>(DX(device), 9, resource, view, &target.colorView) < 0)
		target.colorView = nullptr;
	IUnknown_Release(resource);
	target.image = image;
	target.width = static_cast<unsigned short>(vidConfig.displayWidth);
	target.height = static_cast<unsigned short>(vidConfig.displayHeight);
}

void Hdr_MakeFrame()
{
	static GfxImage frame, copy;
	MakeObjects();
	MakeTarget(HDR_FRAME_TARGET, &frame, "$hdr_frame");
	MakeTarget(HDR_FRAME_COPY_TARGET, &copy, "$hdr_frame_copy");
	// the frame in the back buffer's place, whose view is kept for showing it
	s_backBuffer = store_renderTargets[2].colorView;
	store_renderTargets[2].colorView = store_renderTargets[HDR_FRAME_TARGET].colorView;
	if (store_renderTargets[2].colorView != nullptr)
		Call<unsigned long>(store_renderTargets[2].colorView, 1);  // AddRef
}

void Hdr_ReleaseFrame()
{
	Hdr_SetFrameCopy(nullptr);
	Drop(&s_backBuffer);
}

// The frame through `shader` over the whole of `target`, on a context of its own: the game's keeps what it has bound
static void DrawFrame(void *target, void *shader)
{
	const GfxImage *const frame = store_renderTargets[HDR_FRAME_TARGET].image;
	if (!MakeObjects() || target == nullptr || frame == nullptr)
		return;
	D3D11_MAPPED_SUBRESOURCE mapped;
	if (Call<HRESULT>(s_context, 14, s_constants, 0u, 4u /* WRITE_DISCARD */, 0u, &mapped) < 0)
		return;
	Hdr_ShowConstants(static_cast<float *>(mapped.pData));
	Call<void>(s_context, 15, s_constants, 0u);
	const float viewport[6] = {0, 0, static_cast<float>(static_cast<int>(vidConfig.displayWidth)), static_cast<float>(static_cast<int>(vidConfig.displayHeight)), 0, 1};
	void *const image = frame->texture.basemap;
	Call<void>(s_context, 33, 1u, &target, static_cast<void *>(nullptr));  // OMSetRenderTargets
	Call<void>(s_context, 44, 1u, viewport);
	Call<void>(s_context, 24, 4u);                                         // a triangle list
	Call<void>(s_context, 11, s_screenVs, static_cast<void *>(nullptr), 0u);
	Call<void>(s_context, 9, shader, static_cast<void *>(nullptr), 0u);
	Call<void>(s_context, 16, 0u, 1u, &s_constants);
	Call<void>(s_context, 8, 0u, 1u, &image);
	Call<void>(s_context, 13, 3u, 0u);
	void *commands = nullptr;
	if (Call<HRESULT>(s_context, 114, FALSE, &commands) >= 0 && commands != nullptr)
		Call<void>(DX(context), 58, commands, TRUE);  // ExecuteCommandList, the context's state put back
	Drop(&commands);
}

void Hdr_ShowFrame()
{
	Sys_EnterCriticalSection(CRITSECT_DXCONTEXT);
	DrawFrame(s_backBuffer, s_presentPs);
	Sys_LeaveCriticalSection(CRITSECT_DXCONTEXT);
}

// The frame as an ordinary display would have it, in an 8-bit texture the caller releases; null without one
ID3D11Texture2D *Hdr_FramePicture()
{
	const unsigned int desc[11] = {vidConfig.displayWidth, vidConfig.displayHeight, 1u, 1u, 0x1Cu, 1u, 0u, 0u, 0x20u /* a render target */, 0u, 0u};
	ID3D11Texture2D *texture = nullptr;
	void *view = nullptr;
	if (Call<HRESULT>(DX(device), 5, desc, static_cast<const void *>(nullptr), &texture) < 0 || texture == nullptr)
		return nullptr;
	if (Call<HRESULT>(DX(device), 9, texture, static_cast<const void *>(nullptr), &view) >= 0)
	{
		Sys_EnterCriticalSection(CRITSECT_DXCONTEXT);
		DrawFrame(view, s_sdrPs);
		Sys_LeaveCriticalSection(CRITSECT_DXCONTEXT);
	}
	Drop(&view);
	return texture;
}

// src: Store MP 14072C680 R_Resolve. Enhanced: with HDR the scene and the finished frame are copied to an image each.
void R_Resolve(const StoreCmdBufContext *context, GfxImage *image)
{
	const unsigned char from = context->state->renderTargetId;
	if (g_hdr)
		image = Hdr_ResolveDestination(image, from == 2 || from == 3);
	void *const source = store_renderTargets[from].colorView;
	ID3D11Resource *sourceResource = nullptr, *resource = nullptr;
	Call<void>(source, 7, &sourceResource);  // GetResource
	Call<void>(image->texture.basemap, 7, &resource);
	unsigned int desc[5] = {};  // D3D11_RENDER_TARGET_VIEW_DESC
	Call<void>(source, 8, desc);
	if (desc[1] == 6u)  // TEXTURE2DMS: ResolveSubresource
		Call<void>(context->state->prim.device, 57, resource, 0u, sourceResource, 0u, desc[0]);
	else  // CopyResource
		Call<void>(context->state->prim.device, 47, resource, sourceResource);
	IUnknown_Release(resource);
	IUnknown_Release(sourceResource);
}

// src: Store MP 140719C70 Load_CreateMaterialPixelShader. Enhanced: HDR's own last pass over the scene.
void Load_CreateMaterialPixelShader(GfxPixelShaderLoadDef *loadDef, MaterialPixelShader *mtlShader)
{
	if (!Dvar_GetBool(store_imageCreateDvar))
	{
		mtlShader->ps = nullptr;
		return;
	}
	unsigned int size = loadDef->programSize;
	const void *const program = Hdr_PixelShader(loadDef->program, &size);
	Call<HRESULT>(DX(device), 15, program, static_cast<size_t>(size), static_cast<void *>(nullptr), &mtlShader->ps);
	__atomic_fetch_add(&store_totalExternalBytes, 10000, __ATOMIC_SEQ_CST);
}

// src: Store MP 14072F570 RB_SetGammaRamp. Enhanced: not on the HDR signal, whose last pass has the curve
// (Hdr_ShowConstants).
void RB_SetGammaRamp()
{
	if (g_hdr)
		return;
	struct GammaCaps
	{
		BOOL scaleAndOffset;
		float highest, lowest;
		unsigned int points;
		float positions[1025];
	};
	struct Gamma
	{
		float scale[3], offset[3], curve[1025][3];
	};
	void *output = nullptr;
	if (Call<HRESULT>(DX(swapChain), 15, &output) < 0 || output == nullptr)
		return;
	GammaCaps caps = {};
	if (Call<HRESULT>(output, 13, &caps) >= 0)
	{
		Gamma gamma = {};
		gamma.scale[0] = gamma.scale[1] = gamma.scale[2] = 1.0f;
		float brightness = Dvar_GetFloat(r_brightness);
		brightness = brightness > 1.0f ? 1.0f : brightness < 0.0f ? 0.0f : brightness;
		const float bias = (brightness - 1.0f) * 0.2f;
		const unsigned int points = caps.points < 1025 ? caps.points : 1025;
		const float step = 1.0f / static_cast<float>(static_cast<int>(caps.points));
		for (unsigned int i = 0; i < points; ++i)
		{
			float v = static_cast<float>(static_cast<int>(i)) * step + bias;
			v = v > 1.0f ? 1.0f : v < 0.0f ? 0.0f : v;
			const float light = v * v;
			const float out = light > 0.00313080009f ? powf(light, 0.416666657f) * 1.05499995f - 0.0549999997f : light * 12.9200001f;
			gamma.curve[i][0] = gamma.curve[i][1] = gamma.curve[i][2] = out;
		}
		Call<HRESULT>(output, 14, &gamma);
	}
	Drop(&output);
}

// src: Store MP R_GetBackBufferData (src/gfx_d3d/r_screenshot_store.cpp). Enhanced: with HDR the picture an ordinary display would
// have. The back buffer is never multisampled (R_SetupSwapChainDesc), so the original's resolve is not kept.
bool R_GetBackBufferData(int, int, int width, int height, int, unsigned char *buffer)
{
	ID3D11Texture2D *source = nullptr, *copy = nullptr;
	if (g_hdr)
		source = Hdr_FramePicture();
	else if (Call<HRESULT>(DX(swapChain), 9, 0u, &IID_ID3D11Texture2D, &source) < 0)
		return false;
	if (source == nullptr)
		return false;
	unsigned int desc[11] = {};  // D3D11_TEXTURE2D_DESC
	Call<void>(source, 10, desc);
	desc[7] = 3u;  // a staging texture the CPU reads
	desc[8] = 0u;
	desc[9] = 0x20000u;
	desc[10] = 0u;
	if (Call<HRESULT>(DX(device), 5, desc, static_cast<const void *>(nullptr), &copy) < 0 || copy == nullptr)
	{
		Drop(&source);
		return false;
	}
	EnterCriticalSection(&s_criticalSectionDxDevice);
	Call<void>(DX(context), 47, copy, source);
	Drop(&source);
	D3D11_MAPPED_SUBRESOURCE mapped = {};
	const HRESULT result = Call<HRESULT>(DX(context), 14, copy, 0u, 1u, 0u, &mapped);
	LeaveCriticalSection(&s_criticalSectionDxDevice);
	if (result < 0)
	{
		Drop(&copy);
		return false;
	}
	for (int y = 0; y < height; ++y)
	{
		const unsigned char *from = static_cast<const unsigned char *>(mapped.pData) + static_cast<size_t>(y) * mapped.RowPitch;
		for (int x = 0; x < width; ++x, from += 4, buffer += 3)
		{
			buffer[0] = from[2];
			buffer[1] = from[1];
			buffer[2] = from[0];
		}
	}
	EnterCriticalSection(&s_criticalSectionDxDevice);
	Call<void>(DX(context), 15, copy, 0u);
	LeaveCriticalSection(&s_criticalSectionDxDevice);
	Drop(&copy);
	return true;
}
#endif
