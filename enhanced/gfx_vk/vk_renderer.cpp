// enhanced/gfx_vk/vk_renderer.cpp: the renderer's instance and its lifecycle (vk_renderer.h).
#ifdef T6_EXPLICIT
#include "enhanced/gfx_vk/vk_renderer.h"

#include <string.h>

namespace gfx {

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
	renderer->swapchainDesc = desc->swapchain;
	if (!CreateSwapchain(&renderer->device, &desc->swapchain))
		return Fail(renderer, API_NAME ": the swapchain could not be created");
	InitAllocator(&renderer->allocator, &renderer->device, 0);
	if (!InitResources(&renderer->resources, &renderer->device, &renderer->allocator, 0))
		return Fail(renderer, API_NAME ": the upload context could not be created");
	if (!CreateSamplers(&renderer->samplers, &renderer->device))
		return Fail(renderer, API_NAME ": the samplers could not be created");
	if (!CreateLatch(&renderer->latch, &renderer->resources))
		return Fail(renderer, API_NAME ": the camera latch's buffers could not be created");
	if (!CreatePipelineLayout(&renderer->layout, &renderer->device, &renderer->samplers, &renderer->latch))
		return Fail(renderer, API_NAME ": the pipeline layout could not be created");
	if (!CreatePipelineCache(&renderer->cache, &renderer->device, desc->pipelineCacheData, desc->pipelineCacheSize))
		return Fail(renderer, API_NAME ": the pipeline cache could not be created");
	InitPipelineTable(&renderer->pipelines, &renderer->cache, &renderer->layout);
	InitStateStore(&renderer->states);
	InitTextureStore(&renderer->textures, &renderer->resources, desc->msaaSamples);
	InitTargetStore(&renderer->targets, &renderer->textures);
	InitShaderStore(&renderer->shaders, &renderer->device, desc->shaderArena, desc->shaderArenaSize);
	InitBufferStore(&renderer->buffers, &renderer->resources);
	if (!CreateQueryStore(&renderer->queries, &renderer->device))
		return Fail(renderer, API_NAME ": the query pool could not be created");
	if (!CreateContext(&renderer->immediate, &renderer->device, &renderer->resources, CONTEXT_IMMEDIATE, 0))
		return Fail(renderer, API_NAME ": the render thread's command context could not be created");
	InitPassState(&renderer->immediatePass, &renderer->immediate);
	const uint32_t deferred = desc->deferredContexts < RENDERER_DEFERRED_CONTEXTS ? desc->deferredContexts : RENDERER_DEFERRED_CONTEXTS;
	for (uint32_t i = 0; i < deferred; ++i)
	{
		if (!CreateContext(&renderer->deferred[i], &renderer->device, &renderer->resources, CONTEXT_DEFERRED, desc->deferredRingSize))
			return Fail(renderer, API_NAME ": a worker's command context could not be created");
		InitPassState(&renderer->deferredPasses[i], &renderer->deferred[i]);
		renderer->deferredCount = i + 1;
	}
	return true;
}

void DestroyRenderer(Renderer *renderer)
{
	if (!renderer->created)
		return;
	Device *device = &renderer->device;
	if (device->handle != nullptr)
		WaitDeviceIdle(device);
	for (uint32_t i = 0; i < renderer->deferredCount; ++i)
		DestroyContext(&renderer->deferred[i]);
	DestroyContext(&renderer->immediate);
	DestroyQueryStore(&renderer->queries);
	DestroyBufferStore(&renderer->buffers);
	DestroyShaderStore(&renderer->shaders);
	DestroyTargetStore(&renderer->targets);
	DestroyTextureStore(&renderer->textures);
	DestroyPipelineTable(&renderer->pipelines);
	DestroyPipelineCache(&renderer->cache);
	DestroyPipelineLayout(&renderer->layout);
	DestroyLatch(&renderer->latch);
	DestroySamplers(&renderer->samplers);
	DestroyResources(&renderer->resources);
	if (renderer->allocator.device != nullptr)
		DestroyAllocator(&renderer->allocator);
	DestroyDevice(device);
	renderer->deferredCount = 0;
	renderer->created = false;
}

namespace {

bool RemakeSwapchain(Renderer *renderer)
{
	Device *device = &renderer->device;
	// the images of the frames on their way are still in use
	WaitDeviceIdle(device);
	renderer->swapchainStale = false;
	// a new swapchain starts without the display: taken again when the old one had it
	const bool held = device->exclusiveHeld;
	if (!CreateSwapchain(device, &renderer->swapchainDesc))
		return false;
	if (held)
		AcquireFullScreenExclusive(device);
	return true;
}

}  // namespace

bool RendererRemakeSwapchain(Renderer *renderer)
{
	if (renderer->device.recording)
		return false;  // never under a frame being recorded
	return RemakeSwapchain(renderer);
}

CommandContext *RendererFrameContext(Renderer *renderer)
{
	Device *device = &renderer->device;
	if (device->recording)
		return renderer->immediate.recording ? &renderer->immediate : nullptr;
	// a swapchain that no longer fits its window is made again (Windows sizes a swapchain by the window's client area,
	// and not every window system reports one that stopped fitting as out of date)
	uint32_t width, height;
	if (!renderer->swapchainStale && !device->imageHeld && device->host.windowSize != nullptr &&
	    device->host.windowSize(&device->host, &width, &height) && width != 0 && height != 0 &&
	    (width != device->swapchain.extent.width || height != device->swapchain.extent.height) &&
	    (width != renderer->windowWidth || height != renderer->windowHeight))
	{
		// once per window size: a surface that keeps its own size whatever the window's is not made again every frame
		renderer->windowWidth = width;
		renderer->windowHeight = height;
		renderer->swapchainStale = true;
	}
	if (renderer->swapchainStale && !RemakeSwapchain(renderer))
	{
		++renderer->frameFailures;
		return nullptr;
	}
	Commands frame;
	FrameStatus status = BeginFrame(device, &frame);
	if (status == FRAME_OUT_OF_DATE)
	{
		// the window changed under the swapchain: once more with one made for it
		if (!RemakeSwapchain(renderer))
		{
			++renderer->frameFailures;
			return nullptr;
		}
		status = BeginFrame(device, &frame);
	}
	if (status != FRAME_OK)
	{
		++renderer->frameFailures;
		return nullptr;
	}
	// BeginFrame waited for this slot's previous frame: everything released up to that frame can go
	if (device->frameNumber >= FRAME_SLOTS)
	{
		const uint32_t finished = device->frameNumber - FRAME_SLOTS;
		CollectReleasedTargets(&renderer->targets, finished);
		CollectReleasedTextures(&renderer->textures, finished);
		CollectReleasedBuffers(&renderer->buffers, finished);
		CollectReleasedQueries(&renderer->queries, finished);
		CollectReleasedPipelines(&renderer->pipelines, &renderer->shaders, finished);
	}
	if (BeginContext(&renderer->immediate, device->frameNumber % FRAME_SLOTS, nullptr) == nullptr)
	{
		++renderer->frameFailures;
		return nullptr;
	}
	renderer->immediatePass.open = false;  // a pass never outlives its frame; what is bound does
	return &renderer->immediate;
}

PassState *RendererPass(Renderer *renderer, void *engineContext)
{
	if (engineContext == &renderer->immediate)
	{
		if (RendererFrameContext(renderer) == nullptr)
			return nullptr;
		RecordDynamicUploads(&renderer->immediatePass, &renderer->textures);
		return &renderer->immediatePass;
	}
	CommandContext *const context = static_cast<CommandContext *>(engineContext);
	if (context < renderer->deferred || context >= renderer->deferred + renderer->deferredCount)
		return nullptr;
	PassState *const pass = &renderer->deferredPasses[context - renderer->deferred];
	if (!context->recording)
	{
		// recorded within the frame the render thread has begun; a list finished but not executed is not begun over
		if (pass->finished || !renderer->device.recording)
			return nullptr;
		if (BeginContext(context, renderer->device.frameNumber % FRAME_SLOTS, nullptr) == nullptr)
			return nullptr;
		pass->open = false;
		pass->boundCommands = nullptr;
	}
	return pass;
}

namespace {

FrameStatus EndRendererFrame(Renderer *renderer, bool present)
{
	if (RendererFrameContext(renderer) == nullptr)
		return FRAME_FAILED;
	EndPass(&renderer->immediatePass);
	// the textures uploaded since the last frame, before the frame that draws with them (the same queue: the upload
	// batch runs first). Images still in the batch were drawn as in their resting layout (vk_draw.cpp ReadLayout).
	FlushEngineTextures(&renderer->textures);
	FrameStatus status = FRAME_FAILED;
	if (EndContext(&renderer->immediate))
	{
		uint32_t count;
		const Commands *const commands = ContextCommands(&renderer->immediate, &count);
		FinishLatch(&renderer->latch, renderer->immediate.slot);  // the last thing before the frame is submitted
		status = EndFrame(&renderer->device, commands, count, present);
	}
	return status;
}

}  // namespace

bool RendererFinishUnpresented(Renderer *renderer)
{
	for (uint32_t i = 0; i < renderer->deferredCount; ++i)
		if (renderer->deferred[i].recording || renderer->deferredPasses[i].finished)
			return false;
	const FrameStatus status = EndRendererFrame(renderer, false);
	if (status != FRAME_OK)
	{
		++renderer->frameFailures;
		return false;
	}
	return WaitFrame(&renderer->device, renderer->device.frameNumber - 1);
}

FrameStatus RendererPresent(Renderer *renderer, bool vsync)
{
	const FrameStatus status = EndRendererFrame(renderer, true);
	if (status == FRAME_FAILED)
		++renderer->frameFailures;
	if (status == FRAME_OUT_OF_DATE)
		renderer->swapchainStale = true;
	if (vsync != renderer->swapchainDesc.vsync)
	{
		renderer->swapchainDesc.vsync = vsync;
		renderer->swapchainStale = true;
	}
	return status;
}

}  // namespace gfx
#endif  // T6_EXPLICIT
