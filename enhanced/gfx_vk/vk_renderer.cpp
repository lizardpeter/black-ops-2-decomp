// enhanced/gfx_vk/vk_renderer.cpp: the renderer's instance and its lifecycle (vk_renderer.h).
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_renderer.h"

#include <string.h>

namespace gfxvk {

Renderer *g_renderer = nullptr;

namespace {

bool Fail(Renderer *renderer, const char *text)
{
	if (renderer->device.host.message != nullptr)
		renderer->device.host.message(text);
	DestroyRenderer(renderer);
	return false;
}

}  // namespace

bool CreateRenderer(Renderer *renderer, const RendererDesc *desc)
{
	memset(renderer, 0, sizeof(*renderer));
	if (!CreateDevice(&renderer->device, desc->host))
		return false;  // CreateDevice has said why and cleaned up
	renderer->created = true;
	if (!CreateSwapchain(&renderer->device, &desc->swapchain))
		return Fail(renderer, "Vulkan: the swapchain could not be created");
	InitAllocator(&renderer->allocator, &renderer->device, 0);
	if (!InitResources(&renderer->resources, &renderer->device, &renderer->allocator, 0))
		return Fail(renderer, "Vulkan: the upload context could not be created");
	if (!CreateSamplers(&renderer->samplers, &renderer->device))
		return Fail(renderer, "Vulkan: the samplers could not be created");
	if (!CreatePipelineLayout(&renderer->layout, &renderer->device, &renderer->samplers))
		return Fail(renderer, "Vulkan: the pipeline layout could not be created");
	if (!CreatePipelineCache(&renderer->cache, &renderer->device, desc->pipelineCacheData, desc->pipelineCacheSize))
		return Fail(renderer, "Vulkan: the pipeline cache could not be created");
	InitTextureStore(&renderer->textures, &renderer->resources, desc->msaaSamples);
	InitTargetStore(&renderer->targets, &renderer->textures);
	InitShaderStore(&renderer->shaders, &renderer->device, desc->shaderArena, desc->shaderArenaSize);
	InitBufferStore(&renderer->buffers, &renderer->resources);
	if (!CreateQueryStore(&renderer->queries, &renderer->device))
		return Fail(renderer, "Vulkan: the query pool could not be created");
	if (!CreateContext(&renderer->immediate, &renderer->device, &renderer->resources, CONTEXT_IMMEDIATE, 0))
		return Fail(renderer, "Vulkan: the render thread's command context could not be created");
	const uint32_t deferred = desc->deferredContexts < RENDERER_DEFERRED_CONTEXTS ? desc->deferredContexts : RENDERER_DEFERRED_CONTEXTS;
	for (uint32_t i = 0; i < deferred; ++i)
	{
		if (!CreateContext(&renderer->deferred[i], &renderer->device, &renderer->resources, CONTEXT_DEFERRED, desc->deferredRingSize))
			return Fail(renderer, "Vulkan: a worker's command context could not be created");
		renderer->deferredCount = i + 1;
	}
	return true;
}

void DestroyRenderer(Renderer *renderer)
{
	if (!renderer->created)
		return;
	Device *device = &renderer->device;
	if (device->handle != VK_NULL_HANDLE)
		device->vk.DeviceWaitIdle(device->handle);
	for (uint32_t i = 0; i < renderer->deferredCount; ++i)
		DestroyContext(&renderer->deferred[i]);
	DestroyContext(&renderer->immediate);
	DestroyQueryStore(&renderer->queries);
	DestroyBufferStore(&renderer->buffers);
	DestroyShaderStore(&renderer->shaders);
	DestroyTargetStore(&renderer->targets);
	DestroyTextureStore(&renderer->textures);
	DestroyPipelineCache(&renderer->cache);
	DestroyPipelineLayout(&renderer->layout);
	DestroySamplers(&renderer->samplers);
	DestroyResources(&renderer->resources);
	if (renderer->allocator.device != nullptr)
		DestroyAllocator(&renderer->allocator);
	DestroyDevice(device);
	renderer->deferredCount = 0;
	renderer->created = false;
}

}  // namespace gfxvk
#endif  // T6_VULKAN
