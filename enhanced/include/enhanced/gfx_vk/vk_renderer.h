// enhanced/include/enhanced/gfx_vk/vk_renderer.h: the Vulkan renderer's one instance, which the engine's functions
// (their Vulkan versions under enhanced/gfx_vk/, in files named after the original source files) work through. Made by
// the Vulkan R_CreateDeviceInternal, destroyed by the Vulkan R_Shutdown path.
#pragma once
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_device.h"
#include "enhanced/gfx_vk/vk_memory.h"
#include "enhanced/gfx_vk/vk_resources.h"
#include "enhanced/gfx_vk/vk_sampler.h"
#include "enhanced/gfx_vk/vk_pipeline.h"
#include "enhanced/gfx_vk/vk_texture.h"
#include "enhanced/gfx_vk/vk_target.h"
#include "enhanced/gfx_vk/vk_shader.h"
#include "enhanced/gfx_vk/vk_buffer.h"
#include "enhanced/gfx_vk/vk_query.h"
#include "enhanced/gfx_vk/vk_pass.h"
#include "enhanced/gfx_vk/vk_state.h"

namespace gfxvk {

// The engine's deferred contexts: 4 command buffer types x 33 (dx.cmdBuf, R_InitHardware).
enum : uint32_t { RENDERER_DEFERRED_CONTEXTS = 4 * 33 };

struct Renderer
{
	Device device;
	Allocator allocator;
	Resources resources;
	SamplerTable samplers;
	CameraLatch latch;        // the frame view's latest turn (P0165)
	PipelineLayout layout;
	PipelineCache cache;
	PipelineTable pipelines;  // every pipeline made, shared by the threads that draw
	StateStore states;        // the engine's blend, depth-stencil and rasterizer state objects
	TextureStore textures;
	TargetStore targets;  // the views drawn into (StoreRenderTarget's colorView and depthView)
	ShaderStore shaders;  // its compiler arena is allocated with the renderer
	BufferStore buffers;
	QueryStore queries;   // occlusion queries and the event queries used as fences
	CommandContext immediate;                           // the render thread's (dx.context, gfxCmdBufState.prim.device)
	PassState immediatePass;                            // what the render thread has bound, and its pass
	CommandContext deferred[RENDERER_DEFERRED_CONTEXTS];
	PassState deferredPasses[RENDERER_DEFERRED_CONTEXTS];  // each worker context's bound state and layouts  // the workers' (dx.cmdBuf[type].context[i])
	uint32_t deferredCount;
	SwapchainDesc swapchainDesc;  // what the swapchain was last made from (remade from it when it goes out of date)
	bool swapchainStale;          // out of date, or v-sync changed: remade before the next frame
	uint32_t frameFailures;       // frames that could not be begun or presented
	bool created;
	uint32_t windowWidth, windowHeight;  // the window size a swapchain was last made again for (RendererFrameContext)
};

struct RendererDesc
{
	const Host *host;
	SwapchainDesc swapchain;
	uint32_t msaaSamples;            // r_aaSamples, for textures that ask to be multisampled
	void *shaderArena;               // the shader compiler's memory (16 MiB)
	size_t shaderArenaSize;
	const void *pipelineCacheData;   // last run's pipeline cache, or null
	size_t pipelineCacheSize;
	uint32_t deferredContexts;       // up to RENDERER_DEFERRED_CONTEXTS
	VkDeviceSize deferredRingSize;   // each deferred context's first constant ring (they grow when they fill)
};

// Everything in order: the device, the swapchain, memory and uploads, samplers, the pipeline layout and cache, the
// texture, shader and buffer stores, the immediate context and the deferred ones. False, with the host told why, when
// any of it fails; what was made is destroyed again.
bool CreateRenderer(Renderer *renderer, const RendererDesc *desc);
// Waits for the GPU and destroys everything, in the reverse order. Safe on a renderer that was not (fully) created.
void DestroyRenderer(Renderer *renderer);

// Null until the device exists.
// The render thread's context, recording: the frame is begun here when it isn't yet (the first thing the engine does
// after a present). Before it is begun, what was released in frames that have since finished is destroyed. Null when no
// frame can be begun (the device lost, the window minimized to nothing).
CommandContext *RendererFrameContext(Renderer *renderer);
// The bound state of an engine context pointer (dx.context, prim.device, a GfxCmdBuf's device): the render thread's,
// with its frame begun, or a worker's, its commands begun for this frame the first time it is used after being
// executed. Null when there is no frame. A worker's is used only on the worker's thread until FinishCommandList.
PassState *RendererPass(Renderer *renderer, void *engineContext);
// IDXGISwapChain::Present: ends the frame (begun if nothing was recorded) and presents it. `vsync` picks FIFO or
// immediate presentation; a change remakes the swapchain before the next frame, as does a swapchain out of date.
FrameStatus RendererPresent(Renderer *renderer, bool vsync);
// The frame ended without presenting and waited for on the GPU, so what it copied for the CPU can be read: the
// Direct3D build's map of a staging copy, which waits for the copy, and its skipped Present while a high-resolution
// screenshot is taken. The next frame draws on into the same swapchain image. False, with nothing ended, while a
// worker's commands for the frame are being recorded or wait to be executed (they belong to this frame).
bool RendererFinishUnpresented(Renderer *renderer);
// The swapchain made again from swapchainDesc now, between frames (the render thread's), with the display taken again
// if it was held.
bool RendererRemakeSwapchain(Renderer *renderer);

extern Renderer *g_renderer;

}  // namespace gfxvk
#endif  // T6_VULKAN
