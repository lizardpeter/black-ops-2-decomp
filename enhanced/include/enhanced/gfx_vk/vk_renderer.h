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

namespace gfxvk {

// The engine's deferred contexts: 4 command buffer types x 33 (dx.cmdBuf, R_InitHardware).
enum : uint32_t { RENDERER_DEFERRED_CONTEXTS = 4 * 33 };

struct Renderer
{
	Device device;
	Allocator allocator;
	Resources resources;
	SamplerTable samplers;
	PipelineLayout layout;
	PipelineCache cache;
	TextureStore textures;
	TargetStore targets;  // the views drawn into (StoreRenderTarget's colorView and depthView)
	ShaderStore shaders;  // its compiler arena is allocated with the renderer
	BufferStore buffers;
	QueryStore queries;   // occlusion queries and the event queries used as fences
	CommandContext immediate;                           // the render thread's (dx.context, gfxCmdBufState.prim.device)
	CommandContext deferred[RENDERER_DEFERRED_CONTEXTS];  // the workers' (dx.cmdBuf[type].context[i])
	uint32_t deferredCount;
	bool created;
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
extern Renderer *g_renderer;

}  // namespace gfxvk
#endif  // T6_VULKAN
