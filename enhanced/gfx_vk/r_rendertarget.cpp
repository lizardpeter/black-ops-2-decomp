// enhanced/gfx_vk/r_rendertarget.cpp: gfx_d3d/r_rendertarget.cpp's render targets for the Vulkan renderer. A target's
// colour and depth views are the renderer's TargetViews (vk_target.h) and the images the engine samples are Images or
// views of them (vk_texture.h); each function keeps the faithful one's sizes, formats and bookkeeping and replaces
// only the Direct3D calls, one for one (a CreateRenderTargetView is a CreateTargetView, an AddRef a Retain, a Release a
// Release). The faithful versions are in src/gfx_d3d/r_rendertarget_store.cpp, r_render_target_create.cpp,
// r_extra_cam_targets.cpp and r_image_release.cpp.
#define T6_SOURCE "gfx_d3d/r_rendertarget.cpp"
#if defined(T6_STORE) && defined(T6_EXPLICIT)
#include "enhanced/render_targets.h"
#include "enhanced/hdr.h"
#include "gfx_d3d/r_store_local.h"
#include "gfx_d3d/r_extra_cam_targets.h"
#include "gfx_d3d/r_image_release.h"
#include "gfx_d3d/r_render_target_create.h"
#include "enhanced/gfx_vk/engine_objects.h"
#include <string.h>

extern "C" void Store_ImageSetup(GfxImage *image, int width, int height, int depth, unsigned flags, unsigned format, void *data);
extern const dvar_t *store_sm_sunQuality;
extern const dvar_t *store_sm_spotQuality;
extern StoreExtraCamSettings store_extraCamSettings;
extern "C" {
extern StoreRenderTarget store_renderTargets[72];
extern unsigned char store_imageProgs[];  // GfxImage[], 0x68 each
extern unsigned long long store_renderTargetShutdownState;
}

namespace {

gfx::Renderer *R() { return gfx::g_renderer; }

gfx::TargetView *View(gfx::Image *image, unsigned format, unsigned mip)
{
	return gfx::CreateTargetView(&R()->targets, image, format, mip);
}

void Retain(void *view)
{
	gfx::RetainTargetView(&R()->targets, gfx::TargetOf(view));
}

void Release(void *view)
{
	gfx::ReleaseTargetView(&R()->targets, gfx::TargetOf(view), gfx::ReleaseFrame());
}

// The depth texture a sized target draws into (CreateTexture2D with no GfxImage): one mip, the typeless family's
// resource format, depth-stencil and (`sampled`) shader resource.
gfx::Image *DepthTexture(unsigned width, unsigned height, unsigned format, unsigned samples, bool sampled)
{
	gfx::ImageDesc desc = {};
	desc.type = gfx::IMAGE_2D;
	desc.width = width;
	desc.height = height;
	desc.depth = 1;
	desc.mips = 1;
	desc.dxgiFormat = format;
	desc.samples = samples;
	desc.usage = gfx::IMAGE_DEPTH_TARGET | (sampled ? gfx::IMAGE_SAMPLED : 0u);
	return gfx::CreateStoreImage(&R()->textures, &desc);
}

void ReleaseTexture(gfx::Image *image)
{
	gfx::ReleaseEngineTexture(&R()->textures, image, gfx::ReleaseFrame());
}

// The faithful R_ShutdownRenderTargets' and R_ShutdownExtraCamRenderTargets' release of one slot.
void ReleaseTarget(StoreRenderTarget &t)
{
	if (t.colorView)
		Release(t.colorView);
	if (t.depthView)
		Release(t.depthView);
	if (t.image)
		Image_Release(t.image);
	memset(&t, 0, sizeof(t));
}

}  // namespace

// 140752470 (MP; ZM 14074FFB0, SP 1405F8D90), Vulkan. The image is made by Store_ImageSetup (Image_Create2DTexture_PC,
// enhanced/gfx_vk/r_image.cpp) and the view is of its first mip; a scene target with r_aaSamples is multisampled
// because its image is. When r_imageCreate kept the image from being made there is no view (the faithful function
// reads a null view's resource then).
extern "C" void Store_ImageSetupRenderTarget(int index, unsigned width, unsigned height, unsigned format, int colorTarget,
	StoreRenderTarget *target)
{
	width &= 65535;
	height &= 65535;
	GfxImage *image = Image_AllocProg(index, 5, 0);
	target->image = image;
	const char *name = image->name;
	unsigned flags = 0x20003;
	if (!strcmp(name, "$scene"))
		flags = 0x60003;
	else if (!strcmp(name, "$ssao_csz") || !strcmp(name, "$dof_scene_fp16"))
		flags = 0x30001;
	Store_ImageSetup(image, width, height, 1, flags, format, nullptr);
	gfx::Image *const texture = gfx::TextureOf(image);
	if (!colorTarget)
		target->depthView = texture != nullptr ? View(texture, format, 0) : nullptr;
	else
		target->colorView = texture != nullptr ? View(texture, format == 27 ? 28u : format, 0) : nullptr;
	target->height = static_cast<unsigned short>(height);
	target->width = static_cast<unsigned short>(width);
}

// P0124 (B0205): the bloom's source, `width` by 720, as enhanced/gfx_d3d/r_rendertarget.cpp's. The bloom does without it.
static void MakeBloomSource(unsigned short width)
{
	static GfxImage image;  // the game's own program images are all in use
	StoreRenderTarget &target = store_renderTargets[BLOOM_SOURCE_TARGET];
	memset(&target, 0, sizeof(target));
	if (vidConfig.sceneHeight <= BLOOM_SOURCE_LINES || width == 0)
		return;
	memset(&image, 0, sizeof(image));
	image.name = "$bloom_mip0";
	image.category = 5;  // as Image_AllocProg gives the other targets
	Store_ImageSetup(&image, width, BLOOM_SOURCE_LINES, 1, 0x20003, 0xa, nullptr);
	gfx::Image *const texture = gfx::TextureOf(&image);
	if (texture == nullptr)
		return;
	target.colorView = View(texture, 0xa, 0);
	target.image = &image;
	target.width = width;
	target.height = BLOOM_SOURCE_LINES;
}

// Store only (MP 140752660), Vulkan: the colour target and a depth buffer of the same size.
extern "C" void Store_InitSizedTargetWithDepth(int index, int w, int h, unsigned, unsigned format, unsigned, StoreRenderTarget *target)
{
	Store_ImageSetupRenderTarget(index, static_cast<unsigned short>(w <= 1 ? 1 : w), static_cast<unsigned short>(h <= 1 ? 1 : h), format, 1, target);
	const unsigned depthFormat = store_depthTextureFormat;
	gfx::Image *const depth = DepthTexture(static_cast<unsigned>(w), static_cast<unsigned>(h), depthFormat, 1, false);
	target->depthView = View(depth, depthFormat, 0);
	ReleaseTexture(depth);
}

// 140752780, Vulkan.
void R_InitSizedRenderTargetImage(int imageProgType, int fullscreen, int picmip, unsigned int format, int usage,
	StoreRenderTarget *target, bool allocateDepth)
{
	(void)fullscreen;
	(void)usage;
	const int sceneW = static_cast<int>(vidConfig.sceneWidth);
	const int sceneH = static_cast<int>(vidConfig.sceneHeight);
	const int shiftedW = sceneW >> picmip;
	const int shiftedH = sceneH >> picmip;
	const unsigned short w = static_cast<unsigned short>(shiftedW <= 1 ? 1 : shiftedW);
	const unsigned short h = static_cast<unsigned short>(shiftedH <= 1 ? 1 : shiftedH);
	Store_ImageSetupRenderTarget(imageProgType, w, h, format, 1, target);
	if (allocateDepth)
	{
		const unsigned msType = DX(multiSampleType);
		const bool useMsaa = imageProgType == 9 && msType > 1u;
		const unsigned depthFmt = store_depthTextureFormat;
		// the typeless family's resource format, so the depth can be read (R_CreateDepthReadImage)
		unsigned texFmt = depthFmt;
		if (depthFmt == 0x28u)
			texFmt = 0x27u;
		else if (depthFmt == 0x2Du)
			texFmt = 0x2Cu;
		else if (depthFmt == 0x14u)
			texFmt = 0x13u;
		gfx::Image *const depth = DepthTexture(w, h, texFmt, useMsaa ? msType : 1u, true);
		target->depthView = View(depth, depthFmt, 0);
		ReleaseTexture(depth);
	}
	for (int platform = 0; platform < 2; ++platform)
	{
		const unsigned baseW = platform == 1 ? 640u : static_cast<unsigned>(sceneW);
		const unsigned baseH = platform == 1 ? 480u : static_cast<unsigned>(sceneH);
		const unsigned pw = baseW >> picmip;
		const unsigned ph = baseH >> picmip;
		const unsigned short mw = static_cast<unsigned short>(pw <= 1u ? 1u : pw);
		const unsigned short mh = static_cast<unsigned short>(ph <= 1u ? 1u : ph);
		target->image->cardMemory.platform[platform] = static_cast<int>(Store_ImageMipBytes(format, mw, mh, 1u));
	}
}

// 140752200, Vulkan: one of the 32 streaming scratch images, remade at the size asked for with `initialData` (rows
// of width * 4 bytes, R8G8B8A8_UNORM). Only a texture made here is released (P0137, B0231): the image starts with the
// default image's, which isn't its own.
static gfx::Image *s_tempTargetTextures[32];

GfxImage *R_AllocateTempRenderTarget(unsigned short width, unsigned short height, const void *initialData)
{
	int slot = -1;
	for (int i = 0; i < 32; ++i)
	{
		if (s_tempRenderTargets[i].inUse == 0)
		{
			slot = i;
			break;
		}
	}
	if (slot < 0)
		return nullptr;
	s_tempRenderTargets[slot].inUse = 2;
	GfxImage *image = s_tempRenderTargets[slot].image;
	image->width = width;
	image->height = height;
	if (gfx::TextureOf(image) != nullptr && gfx::TextureOf(image) == s_tempTargetTextures[slot])
		ReleaseTexture(gfx::TextureOf(image));
	const gfx::EngineTextureDesc desc = {gfx::ENGINE_MAP_2D, image->width, image->height, 1, 1, 0, 28};
	const gfx::SubresourceData data = {initialData, static_cast<uint32_t>(width) * 4u, 0};
	gfx::SetTexture(image, gfx::CreateEngineTexture(&R()->textures, &desc, initialData != nullptr ? &data : nullptr));
	s_tempTargetTextures[slot] = gfx::TextureOf(image);
	return image;
}

// 140752360, Vulkan: mip `mipLevel` of the source image as a target of its own and as the program image's texture.
void R_ShareRenderTargetMip(int imageProgType, StoreRenderTarget *target, GfxImage *sourceImage, unsigned int format,
	unsigned int mipLevel)
{
	const unsigned short w = static_cast<unsigned short>(sourceImage->width >> mipLevel);
	const unsigned short h = static_cast<unsigned short>(sourceImage->height >> mipLevel);
	target->image = Image_AllocProg(imageProgType, 5, 0);
	target->width = w;
	target->height = h;
	gfx::Image *const source = gfx::TextureOf(sourceImage);
	target->colorView = View(source, format, mipLevel);
	gfx::SetTexture(target->image, gfx::CreateEngineTextureView(&R()->textures, source, format, mipLevel, 1));
}

// 1407529A0, Vulkan: the target's depth buffer, every mip, as a texture.
GfxImage *R_CreateDepthReadImage(int imageProgType, StoreRenderTarget *target)
{
	GfxImage *image = Image_AllocProg(imageProgType, 5, 0);
	gfx::TargetView *const depth = gfx::TargetOf(target->depthView);
	unsigned srvFmt = depth != nullptr ? depth->dxgiFormat : 0u;
	if (srvFmt == 0x28u)
		srvFmt = 0x29u;
	else if (srvFmt == 0x2Du)
		srvFmt = 0x2Eu;
	else if (srvFmt == 0x14u)
		srvFmt = 0x15u;
	gfx::SetTexture(image, depth != nullptr ? gfx::CreateEngineTextureView(&R()->textures, depth->image, srvFmt, 0, 0) : nullptr);
	image->width = target->width;
	image->height = target->height;
	image->depth = 1;
	return image;
}

// 140752AA0, Vulkan. The back buffer's view is whichever swapchain image the frame acquired; dx.backBuffer and
// dx.windows[0].swapChain stay null (the device has no Direct3D swap chain). dx.windows[0].view has no reference of its
// own, as in the faithful function: nothing releases it there.
void R_InitRenderTargets()
{
	store_renderTargets[2].width = static_cast<unsigned short>(vidConfig.displayWidth);
	store_renderTargets[2].height = static_cast<unsigned short>(vidConfig.displayHeight);
	gfx::Renderer *const renderer = R();
	DX(windows)[0].swapChain = DX(swapChain);
	store_renderTargets[2].colorView = gfx::CreateBackBufferView(&renderer->targets, vidConfig.displayWidth,
		vidConfig.displayHeight, renderer->device.swapchain.format);
	if (g_hdr)  // P0194
		Hdr_MakeFrame();
	DX(windows)[0].view = static_cast<ID3D11View *>(store_renderTargets[2].colorView);
	if (g_allocateMinimalResources)
	{
		store_renderTargets[2].depthView = nullptr;
	}
	else
	{
		// R24G8_TYPELESS, one sample, a depth-stencil target, seen as D24_UNORM_S8_UINT
		gfx::Image *const texture = DepthTexture(vidConfig.displayWidth, vidConfig.displayHeight, 0x2Cu, 1, false);
		store_renderTargets[2].depthView = View(texture, 0x2Du, 0);
		ReleaseTexture(texture);
	}
	R_InitSizedRenderTargetImage(9, 0, 0, Hdr_SceneFormat(0x1b), 0, &store_renderTargets[4], true);
	if (g_allocateMinimalResources)
		return;
	R_InitSizedRenderTargetImage(8, 0, 0, Hdr_SceneFormat(0x1c), 0, &store_renderTargets[7], false);
	if (g_allocateMinimalResources)
		return;
	R_CreateDepthReadImage(11, &store_renderTargets[4]);
	R_InitSizedRenderTargetImage(2, 0, 0, 0x29, 0, &store_renderTargets[8], false);
	// entries that are another target under a second number hold their own references to its views
	store_renderTargets[3] = store_renderTargets[2];
	Retain(store_renderTargets[2].colorView);
	Retain(store_renderTargets[3].depthView);
	store_renderTargets[6] = store_renderTargets[7];
	Retain(store_renderTargets[7].colorView);
	Retain(store_renderTargets[6].depthView);
	if (g_hdr)
		Hdr_SetFrameCopy(store_renderTargets[HDR_FRAME_COPY_TARGET].image);
	R_InitSizedRenderTargetImage(10, 0, 0, g_hdr ? static_cast<unsigned>(HDR_FRAME_FORMAT) : 0x1cu, 0, &store_renderTargets[1], false);
	store_renderTargets[5] = store_renderTargets[4];
	store_renderTargets[5].colorView = nullptr;
	Retain(store_renderTargets[4].depthView);
	// the shadow maps: two sun partitions one above the other, and the spot atlas
	const int sunQuality = store_sm_sunQuality != nullptr ? Dvar_GetInt(store_sm_sunQuality) : 0;
	DX(sunShadowPartition) = static_cast<unsigned short>(0x400u << (sunQuality & 31));
	const int spotQuality = store_sm_spotQuality != nullptr ? Dvar_GetInt(store_sm_spotQuality) : 0;
	DX(spotShadowPartition) = static_cast<unsigned short>(0x200u << (spotQuality & 31));
	const unsigned short sunSize = DX(sunShadowPartition);
	const unsigned short sunHeight = static_cast<unsigned short>(sunSize + sunSize);
	Store_ImageSetupRenderTarget(0, sunSize, sunHeight, 0x28, 0, &store_renderTargets[15]);
	Store_ImageTrackMemory(store_renderTargets[15].image, 3, 0x28, sunSize, sunHeight, 1);
	const unsigned short spotSize = static_cast<unsigned short>(DX(spotShadowPartition) + DX(spotShadowPartition));
	Store_ImageSetupRenderTarget(1, spotSize, spotSize, 0x28, 0, &store_renderTargets[16]);
	Store_ImageTrackMemory(store_renderTargets[16].image, 3, 0x28, spotSize, spotSize, 1);
	// (NVIDIA stereo's surface creation mode: the Vulkan build has no stereo handle)
	R_InitSizedRenderTargetImage(4, 0, 2, 0x1c, 0, &store_renderTargets[13], false);
	R_InitSizedRenderTargetImage(5, 0, 2, 0x1c, 0, &store_renderTargets[14], false);
	R_InitSizedRenderTargetImage(3, 0, 2, 0x1c, 0, &store_renderTargets[11], false);
	R_InitSizedRenderTargetImage(6, 0, 2, 0x1c, 0, &store_renderTargets[9], false);
	R_InitSizedRenderTargetImage(7, 0, 2, 0x1c, 0, &store_renderTargets[10], false);
	// camera-space depth for the ambient occlusion, each mip a target of its own
	R_InitSizedRenderTargetImage(13, 0, 0, 0x29, 0, &store_renderTargets[46], false);
	for (int mip = 0; mip < 6; ++mip)
		R_ShareRenderTargetMip(14 + mip, &store_renderTargets[47 + mip], store_renderTargets[46].image, 0x29, static_cast<unsigned>(mip));
	R_InitSizedRenderTargetImage(20, 0, 0, 0x1c, 0, &store_renderTargets[53], false);
	R_InitSizedRenderTargetImage(21, 0, 0, 0x1c, 0, &store_renderTargets[54], false);
	R_InitSizedRenderTargetImage(22, 0, 0, 0x1d, 0, &store_renderTargets[55], false);
	R_InitSizedRenderTargetImage(23, 0, 0, 0x1d, 0, &store_renderTargets[56], false);
	{
		// the scene target read as sRGB, every mip
		GfxImage *const image = Image_AllocProg(24, 5, 0);
		gfx::TargetView *const scene = gfx::TargetOf(store_renderTargets[4].colorView);
		gfx::SetTexture(image, scene != nullptr ? gfx::CreateEngineTextureView(&renderer->textures, scene->image, Hdr_SceneFormat(0x1Du), 0, 0) : nullptr);
		image->width = store_renderTargets[4].width;
		image->height = store_renderTargets[4].height;
		image->depth = 1;
	}
	R_InitSizedRenderTargetImage(39, 0, 1, 0x22, 0, &store_renderTargets[26], false);
	R_InitSizedRenderTargetImage(40, 0, 1, 0x22, 0, &store_renderTargets[27], false);
	// the high quality depth of field's chain
	R_InitSizedRenderTargetImage(41, 0, 0, 0xa, 0, &store_renderTargets[28], false);
	for (int mip = 0; mip < 6; ++mip)
		R_ShareRenderTargetMip(42 + mip, &store_renderTargets[29 + mip], store_renderTargets[28].image, 0xa, static_cast<unsigned>(mip));
	R_InitSizedRenderTargetImage(48, 0, 0, 0x18, 0, &store_renderTargets[35], false);
	{
		// the bloom chain: pairs of targets 360, 180, 90 and 45 lines high at the scene's shape (bugs.tsv B0074)
		const float aspect = static_cast<float>(static_cast<int>(static_cast<unsigned short>(vidConfig.sceneWidth))) /
			static_cast<float>(static_cast<int>(static_cast<unsigned short>(vidConfig.sceneHeight)));
		const unsigned short width = static_cast<unsigned short>(Store_FloorToInt(aspect * 720.0f));
		unsigned height = 360;
		for (int level = 0; level < 4; ++level)
		{
			const unsigned short levelWidth = static_cast<unsigned short>(width >> (level + 1));
			Store_ImageSetupRenderTarget(49 + level * 2, levelWidth, height, 0xa, 1, &store_renderTargets[36 + level * 2]);
			Store_ImageSetupRenderTarget(50 + level * 2, levelWidth, height, 0xa, 1, &store_renderTargets[37 + level * 2]);
			height >>= 1;
		}
		MakeBloomSource(width);
	}
	R_InitSizedRenderTargetImage(57, 0, 3, 0x1c, 0, &store_renderTargets[44], false);
	Store_ImageSetupRenderTarget(58, 0x400, 0x20, 0x18, 1, &store_renderTargets[45]);  // the colour lookup table
	Store_ImageSetupRenderTarget(38, 0x100, 0x100, 0x1c, 1, &store_renderTargets[25]);
	if (store_renderTargets[17].width == 0 && g_ui3dStatus.initialized)
		R_InitUI3DRenderTarget(g_ui3dStatus.width, g_ui3dStatus.height, 0, g_ui3dStatus.hasPingPongBuffer);
	if (store_extraCamSettings.enabled && store_renderTargets[19].image == nullptr)
		R_InitExtraCamRenderTargets(store_extraCamSettings.width, store_extraCamSettings.height, store_extraCamSettings.multiWidth,
			store_extraCamSettings.multiHeight, store_extraCamSettings.location);
	R_InitSizedRenderTargetImage(35, 0, 1, 0x1c, 0, &store_renderTargets[57], true);
	R_InitSizedRenderTargetImage(36, 0, 1, 0x1c, 0, &store_renderTargets[58], false);
	R_CreateDepthReadImage(37, &store_renderTargets[57]);
}

// 140753660 (MP; ZM 1407511A0, SP 1405F9F80), Vulkan.
void R_ShutdownRenderTargets()
{
	if (g_hdr)
		Hdr_ReleaseFrame();
	for (StoreRenderTarget &t : store_renderTargets)
		ReleaseTarget(t);
	// three of the program images (the server's Image_GetProg(24), (11) and (37)), in this order
	Image_Release(reinterpret_cast<GfxImage *>(store_imageProgs + 24 * 0x68));
	Image_Release(reinterpret_cast<GfxImage *>(store_imageProgs + 11 * 0x68));
	Image_Release(reinterpret_cast<GfxImage *>(store_imageProgs + 37 * 0x68));
	store_renderTargetShutdownState = 0;
}

// Store only (MP 140753840), Vulkan.
void R_ShutdownExtraCamRenderTargets()
{
	store_extraCamSettings.enabled = 0;
	for (int i = 19; i < 25; ++i)
		ReleaseTarget(store_renderTargets[i]);
}
#endif
