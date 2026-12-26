// enhanced/gfx_vk/hdr_frame.cpp: the HDR picture's frame in the Vulkan and Direct3D 12 renderers (P0194, docs/hdr.md;
// enhanced/hdr.h): the image that stands in for the back buffer, and the pass that shows it in the display's signal.
#define T6_SOURCE "gfx_d3d/rb_backend.cpp"
#if defined(T6_STORE) && defined(T6_EXPLICIT)
#include "enhanced/hdr.h"
#include "enhanced/hdr_dxbc.h"
#include "enhanced/render_targets.h"
#include "gfx_d3d/r_store_local.h"
#include "enhanced/gfx_vk/engine_objects.h"
#include <string.h>

extern "C" void Store_ImageSetup(GfxImage *image, int width, int height, int depth, unsigned flags, unsigned format, void *data);

static gfx::TargetView *s_backBuffer;  // the swap chain's, once the frame has its place in target 2
static const gfx::Renderer *s_shadersOf;
static gfx::Shader *s_screenVs, *s_presentPs, *s_sdrPs;
static const gfx::VertexLayout *s_noVertices;

static void MakeTarget(unsigned char index, GfxImage *image, const char *name)
{
	StoreRenderTarget &target = store_renderTargets[index];
	memset(&target, 0, sizeof(target));
	memset(image, 0, sizeof(*image));
	image->name = name;
	image->category = 5;  // as Image_AllocProg gives the other targets
	Store_ImageSetup(image, static_cast<int>(vidConfig.displayWidth), static_cast<int>(vidConfig.displayHeight), 1, 0x20003, HDR_FRAME_FORMAT, nullptr);
	gfx::Image *const texture = gfx::TextureOf(image);
	if (texture == nullptr)
		return;
	target.colorView = gfx::CreateTargetView(&gfx::g_renderer->targets, texture, HDR_FRAME_FORMAT, 0);
	target.image = image;
	target.width = static_cast<unsigned short>(vidConfig.displayWidth);
	target.height = static_cast<unsigned short>(vidConfig.displayHeight);
}

void Hdr_MakeFrame()
{
	static GfxImage frame, copy;
	gfx::Renderer *const renderer = gfx::g_renderer;
	if (s_shadersOf != renderer)
	{
		s_shadersOf = renderer;
		s_screenVs = gfx::CreateEngineShader(&renderer->shaders, HDR_SCREEN_VS, sizeof(HDR_SCREEN_VS), gfx::SHADER_STAGE_VERTEX);
		s_noVertices = s_screenVs != nullptr ? gfx::CreateEngineVertexLayout(&renderer->shaders, nullptr, 0, s_screenVs) : nullptr;
		s_presentPs = gfx::CreateEngineShader(&renderer->shaders, HDR_PRESENT_PS, sizeof(HDR_PRESENT_PS), gfx::SHADER_STAGE_PIXEL);
		s_sdrPs = gfx::CreateEngineShader(&renderer->shaders, HDR_SDR_PS, sizeof(HDR_SDR_PS), gfx::SHADER_STAGE_PIXEL);
	}
	MakeTarget(HDR_FRAME_TARGET, &frame, "$hdr_frame");
	MakeTarget(HDR_FRAME_COPY_TARGET, &copy, "$hdr_frame_copy");
	// the frame in the back buffer's place, whose view is kept for showing it
	s_backBuffer = gfx::TargetOf(store_renderTargets[2].colorView);
	store_renderTargets[2].colorView = store_renderTargets[HDR_FRAME_TARGET].colorView;
	gfx::RetainTargetView(&renderer->targets, gfx::TargetOf(store_renderTargets[2].colorView));
}

void Hdr_ReleaseFrame()
{
	Hdr_SetFrameCopy(nullptr);
	gfx::ReleaseTargetView(&gfx::g_renderer->targets, s_backBuffer, gfx::ReleaseFrame());
	s_backBuffer = nullptr;
}

// The frame through `shader` over the whole of `target`, with what the render thread has bound left as it was
static void DrawFrame(gfx::PassState *pass, gfx::TargetView *target, const gfx::Shader *shader)
{
	static float constants[4];  // read again as the draw is recorded
	gfx::PassBindings saved;
	gfx::SaveBindings(pass, &saved);
	const auto savedConstants = pass->constants[0];
	const uint32_t savedCamera = pass->cameraMode;
	pass->cameraMode = 0;
	Hdr_ShowConstants(constants);
	gfx::SetTargets(pass, &target, 1, nullptr);
	gfx::SetViewport(pass, 0, 0, static_cast<float>(target->width), static_cast<float>(target->height), 0, 1);
	gfx::SetScissor(pass, 0, 0, static_cast<int>(target->width), static_cast<int>(target->height));
	gfx::SetShaderResource(pass, 0, gfx::TextureOf(store_renderTargets[HDR_FRAME_TARGET].image));
	gfx::SetShaders(pass, s_screenVs, shader);
	gfx::SetVertexLayout(pass, s_noVertices);
	gfx::ResetStates(pass);
	gfx::SetStateBits(pass, 0x18000000u, 2u);  // every channel written, no blending; no depth test
	if (gfx::SetConstants(pass, 0, constants, sizeof(constants)))
		gfx::Draw(pass, &gfx::g_renderer->pipelines, gfx::TOPOLOGY_TRIANGLE_LIST, 3, 0);
	pass->cameraMode = savedCamera;
	pass->constants[0] = savedConstants;
	gfx::RestoreBindings(pass, &saved);
}

void Hdr_ShowFrame()
{
	gfx::PassState *const pass = gfx::RendererPass(gfx::g_renderer, DX(context));
	if (pass == nullptr || s_backBuffer == nullptr || s_screenVs == nullptr || s_presentPs == nullptr || s_sdrPs == nullptr)
		return;
	// HDR turned off in Windows since: Direct3D's swap chain stays HDR10 and Windows converts it; a Vulkan surface may have
	// lost the format, and its swap chain is then an ordinary one
	const gfx::Swapchain &swapchain = gfx::g_renderer->device.swapchain;
	s_backBuffer->format = swapchain.format;
	DrawFrame(pass, s_backBuffer, swapchain.hdr ? s_presentPs : s_sdrPs);
}

// CopyBackBuffer's place: the frame as an ordinary display would have it, into an 8-bit image of its size
void Hdr_CopyFrame(gfx::PassState *pass, gfx::Image *destination)
{
	gfx::Renderer *const renderer = gfx::g_renderer;
	const gfx::ImageDesc desc = {gfx::IMAGE_2D, vidConfig.displayWidth, vidConfig.displayHeight, 1, 1, 0x1C, 1,
		gfx::IMAGE_SAMPLED | gfx::IMAGE_COLOR_TARGET};
	gfx::Image *const picture = gfx::CreateStoreImage(&renderer->textures, &desc);
	gfx::TargetView *const view = picture != nullptr ? gfx::CreateTargetView(&renderer->targets, picture, 0x1C, 0) : nullptr;
	if (view != nullptr && s_screenVs != nullptr && s_sdrPs != nullptr)
	{
		DrawFrame(pass, view, s_sdrPs);
		gfx::CopyImage(pass, destination, picture);
	}
	gfx::ReleaseTargetView(&renderer->targets, view, gfx::ReleaseFrame());
	gfx::ReleaseEngineTexture(&renderer->textures, picture, gfx::ReleaseFrame());
}
#endif
