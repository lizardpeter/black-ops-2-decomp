// enhanced/include/enhanced/gfx_vk/engine_objects.h: where the Vulkan renderer's objects live in the engine's own
// structures. A GfxImage's texture field holds the renderer's Image where the Direct3D build keeps a shader resource
// view (vk_texture.h); StoreRenderTarget's colorView and depthView hold TargetViews where it keeps render target and
// depth-stencil views (vk_target.h). For the engine-side files of enhanced/gfx_vk/ only.
#pragma once
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "enhanced/gfx_vk/vk_renderer.h"
#include <string.h>

namespace gfxvk {

inline Image *TextureOf(const GfxImage *image)
{
	Image *texture;
	memcpy(&texture, &image->texture, sizeof(texture));
	return texture;
}

inline void SetTexture(GfxImage *image, Image *texture)
{
	memcpy(&image->texture, &texture, sizeof(texture));
}

inline TargetView *TargetOf(void *view)
{
	return static_cast<TargetView *>(view);
}

// The frame a release happens in: what it releases goes once that frame has finished.
inline uint32_t ReleaseFrame()
{
	return g_renderer->device.frameNumber;
}

}  // namespace gfxvk

// The late latch (P0165, enhanced/gfx_vk/r_state.cpp): before a draw, whether its camera is the scene's, which may still
// turn; and whether sprites placed on the CPU are the scene's too (the render thread's, for the time it is set).
void R_VkSetDrawCamera(gfxvk::PassState *pass);
void R_VkLatchIdentity(bool on);

// The back buffer as the render thread's next frame leaves it, for a thread other than the render thread
// (enhanced/gfx_vk/rb_backend.cpp): an RGBA readback staging texture of the swapchain's size, or null when no frame
// came within two seconds. The caller gives it back (ReleaseStagingTexture).
gfxvk::StagingTexture *R_VkReadBackBuffer();

// The engine's CPU-written textures (WebM, URL images, the camera, VCS, the playlist texture): GetDesc's
// D3D11_CPU_ACCESS_WRITE test, the texture made again as a CPU-writable one (the old one released, as the faithful
// code releases its view), and Map(WRITE_DISCARD) / Unmap. vk_texture.h has the textures themselves.
inline bool Vk_IsCpuWritable(const GfxImage *image)
{
	const gfxvk::Image *texture = gfxvk::TextureOf(image);
	return texture != nullptr && texture->dynamic != 0;
}

inline bool Vk_IsCpuWritable(const GfxImage *image, unsigned width, unsigned height)
{
	const gfxvk::Image *texture = gfxvk::TextureOf(image);
	return texture != nullptr && gfxvk::IsDynamicTexture(texture, width, height, texture->desc.dxgiFormat);
}

inline void Vk_MakeCpuWritable(GfxImage *image, unsigned width, unsigned height, unsigned dxgiFormat, const void *initial = nullptr, unsigned initialPitch = 0)
{
	gfxvk::TextureStore *textures = &gfxvk::g_renderer->textures;
	if (gfxvk::Image *old = gfxvk::TextureOf(image))
		gfxvk::ReleaseEngineTexture(textures, old, gfxvk::ReleaseFrame());
	gfxvk::SetTexture(image, gfxvk::CreateDynamicTexture(textures, width, height, dxgiFormat, initial, initialPitch));
}

// Map(WRITE_DISCARD) of the image's texture: false (nothing to write) when it can't be mapped
inline bool Vk_MapImage(GfxImage *image, unsigned char **data, int *rowPitch)
{
	void *mapped = nullptr;
	uint32_t pitch = 0;
	if (!gfxvk::MapDynamicTexture(&gfxvk::g_renderer->textures, gfxvk::TextureOf(image), &mapped, &pitch))
		return false;
	*data = static_cast<unsigned char *>(mapped);
	*rowPitch = static_cast<int>(pitch);
	return true;
}

inline void Vk_UnmapImage(GfxImage *image)
{
	gfxvk::UnmapDynamicTexture(&gfxvk::g_renderer->textures, gfxvk::TextureOf(image));
}

#ifdef T6_GFX_ENGINE_HELPERS
// r_store_local.h's inline helpers that call Direct3D, for the Vulkan renderer (for files that include r_store_local.h;
// define T6_GFX_ENGINE_HELPERS before this header).

// Store_FlushViewportToHardware: the source's viewport into the state and, when it changed, the context's.
inline void Vk_FlushViewportToHardware(GfxCmdBufSourceState *source, GfxCmdBufState *state)
{
	GfxViewport viewport;
	R_GetViewport(source, &viewport);
	if (viewport.x != state->viewport.x || viewport.y != state->viewport.y || viewport.width != state->viewport.width
		|| viewport.height != state->viewport.height)
	{
		state->viewport = viewport;
		if (gfxvk::PassState *pass = gfxvk::RendererPass(gfxvk::g_renderer, state->prim.device))
			gfxvk::SetViewport(pass, static_cast<float>(viewport.x), static_cast<float>(viewport.y), static_cast<float>(viewport.width),
				static_cast<float>(viewport.height), state->depthRangeFar, state->depthRangeNear);
	}
	R_UpdateViewport(source, &viewport);
}

// Store_FinishDeferredCmdBuf: a worker's FinishCommandList, its list (the worker's pass state, vk_pass.h) in
// dx.cmdBuf's list slot. A worker that recorded nothing still gives an (empty) list, as Direct3D does.
inline void Vk_FinishDeferredCmdBuf(GfxCmdBuf *cmdBuf)
{
	ID3D11DeviceContext *context = DX(cmdBuf)[cmdBuf->viewIndex].context[cmdBuf->deviceIndex];
	gfxvk::PassState *pass = gfxvk::RendererPass(gfxvk::g_renderer, context);
	void **listSlot = &DX(cmdBuf)[cmdBuf->viewIndex].list[cmdBuf->deviceIndex];
	*listSlot = pass != nullptr && gfxvk::FinishCommandList(pass) ? pass : nullptr;
}

// Store_ExecuteAndReleaseDeferredCmdList: the list executed on the render thread's context, and the slot emptied
// (the list's "release": the worker records again in the next frame).
inline void Vk_ExecuteAndReleaseDeferredCmdList(void **commandListSlot)
{
	gfxvk::PassState *worker = static_cast<gfxvk::PassState *>(*commandListSlot);
	if (worker != nullptr)
	{
		if (gfxvk::PassState *immediate = gfxvk::RendererPass(gfxvk::g_renderer, &gfxvk::g_renderer->immediate))
			gfxvk::ExecuteCommandList(immediate, worker);
	}
	*commandListSlot = nullptr;
}

// ID3D11DeviceContext::End on an event query (the frame's fences): it marks the frame being recorded.
inline void Vk_EndEventQuery(ID3D11Query *query)
{
	gfxvk::Renderer *renderer = gfxvk::g_renderer;
	gfxvk::CommandContext *context = gfxvk::RendererFrameContext(renderer);
	if (context != nullptr)
		gfxvk::EndQuery(&renderer->queries, reinterpret_cast<gfxvk::Query *>(query), context->commands[context->slot], renderer->device.frameNumber);
}
// The Direct3D calls the draw and tess functions make, each as the renderer's (the porting of those functions replaces
// a call to an ID3D11DeviceContext method by the function of the same name here, its arguments unchanged).
inline gfxvk::PassState *Vk_Pass(ID3D11DeviceContext *device)
{
	return gfxvk::RendererPass(gfxvk::g_renderer, device);
}

// IASetIndexBuffer: always 16-bit indices (DXGI_FORMAT_R16_UINT) in the engine
inline void Vk_IASetIndexBuffer(ID3D11DeviceContext *device, ID3D11Buffer *buffer, unsigned, unsigned offset)
{
	if (gfxvk::PassState *pass = Vk_Pass(device))
		gfxvk::SetIndexBuffer(pass, reinterpret_cast<gfxvk::EngineBuffer *>(buffer), offset);
}

// PSSetShaderResources: `views` points at the views (a GfxImage's or GfxTexture's first field holds its view)
inline void Vk_PSSetShaderResources(ID3D11DeviceContext *device, unsigned slot, unsigned count, const void *views)
{
	gfxvk::PassState *pass = Vk_Pass(device);
	if (pass == nullptr)
		return;
	for (unsigned i = 0; i < count; ++i)
	{
		gfxvk::Image *image = nullptr;
		if (views != nullptr)
			memcpy(&image, static_cast<const unsigned char *>(views) + i * sizeof(void *), sizeof(image));
		gfxvk::SetShaderResource(pass, slot + i, image);
	}
}

inline void Vk_IASetVertexBuffers(ID3D11DeviceContext *device, unsigned first, unsigned count, ID3D11Buffer *const *buffers,
	const unsigned *strides, const unsigned *offsets)
{
	gfxvk::PassState *pass = Vk_Pass(device);
	if (pass == nullptr)
		return;
	for (unsigned i = 0; i < count; ++i)
		gfxvk::SetVertexStream(pass, first + i, reinterpret_cast<gfxvk::EngineBuffer *>(buffers[i]), offsets[i], strides[i]);
}

inline void Vk_RSSetViewports(ID3D11DeviceContext *device, unsigned count, const D3D11ViewportLocal *viewports)
{
	if (count == 0)
		return;
	if (gfxvk::PassState *pass = Vk_Pass(device))
		gfxvk::SetViewport(pass, viewports->TopLeftX, viewports->TopLeftY, viewports->Width, viewports->Height, viewports->MinDepth, viewports->MaxDepth);
}

inline void Vk_RSSetScissorRects(ID3D11DeviceContext *device, unsigned count, const D3D11_RECT *rects)
{
	if (count == 0)
		return;
	if (gfxvk::PassState *pass = Vk_Pass(device))
		gfxvk::SetScissor(pass, rects->left, rects->top, rects->right, rects->bottom);
}

// PSSetShader: the engine's pixel shader object (MaterialPixelShader::ps) is the renderer's Shader
inline void Vk_PSSetShader(ID3D11DeviceContext *device, void *shader, void *, unsigned)
{
	if (gfxvk::PassState *pass = Vk_Pass(device))
		pass->pixelShader = static_cast<const gfxvk::Shader *>(shader);
}

inline void Vk_ClearRenderTargetView(ID3D11DeviceContext *device, void *view, const float *color)
{
	if (gfxvk::PassState *pass = Vk_Pass(device))
		gfxvk::ClearColor(pass, gfxvk::TargetOf(view), color);
}

inline void Vk_ClearDepthStencilView(ID3D11DeviceContext *device, void *view, unsigned flags, float depth, unsigned char stencil)
{
	if (gfxvk::PassState *pass = Vk_Pass(device))
		gfxvk::ClearDepthStencil(pass, gfxvk::TargetOf(view), flags, depth, stencil);
}

// Begin / End / GetData on a query of the renderer's (vk_query.h)
inline void Vk_Begin(ID3D11DeviceContext *device, ID3D11Query *query)
{
	if (gfxvk::PassState *pass = Vk_Pass(device))
	{
		gfxvk::CommandContext *context = pass->context;
		gfxvk::BeginQuery(&gfxvk::g_renderer->queries, reinterpret_cast<gfxvk::Query *>(query), context->commands[context->slot]);
	}
}

inline void Vk_End(ID3D11DeviceContext *device, ID3D11Query *query)
{
	if (gfxvk::PassState *pass = Vk_Pass(device))
	{
		gfxvk::CommandContext *context = pass->context;
		gfxvk::EndQuery(&gfxvk::g_renderer->queries, reinterpret_cast<gfxvk::Query *>(query), context->commands[context->slot],
			gfxvk::g_renderer->device.frameNumber);
	}
}

// S_OK (0) with the data, or S_FALSE (1) while it isn't ready; the flags (D3D11_ASYNC_GETDATA_DONOTFLUSH) change nothing
inline long Vk_GetData(ID3D11DeviceContext *, ID3D11Query *query, void *data, unsigned size, unsigned)
{
	uint64_t value = 0;
	if (gfxvk::GetQueryData(&gfxvk::g_renderer->queries, reinterpret_cast<gfxvk::Query *>(query), &value) != gfxvk::QUERY_DATA_READY)
		return 1;
	if (data != nullptr)
		memcpy(data, &value, size < sizeof(value) ? size : sizeof(value));
	return 0;
}

// r_store_local.h's MapBuffer: WRITE_DISCARD (4) the buffer's next copy, WRITE_NO_OVERWRITE (5) its current one
inline HRESULT Vk_MapBuffer(ID3D11Buffer *buffer, unsigned mapType, D3D11_MAPPED_SUBRESOURCE *mapped)
{
	gfxvk::Renderer *renderer = gfxvk::g_renderer;
	void *data = gfxvk::MapEngineBuffer(&renderer->buffers, reinterpret_cast<gfxvk::EngineBuffer *>(buffer), mapType != 5u, renderer->device.frameNumber);
	mapped->pData = data;
	mapped->RowPitch = 0;
	mapped->DepthPitch = 0;
	return data != nullptr ? 0 : static_cast<HRESULT>(0x887A0005);  // DXGI_ERROR_DEVICE_REMOVED's stand-in for a copy in use
}

// ID3D11DeviceContext::Map of an engine buffer (the draw functions map only buffers)
inline HRESULT Vk_Map(ID3D11DeviceContext *, void *buffer, unsigned, unsigned mapType, unsigned, D3D11_MAPPED_SUBRESOURCE *mapped)
{
	return Vk_MapBuffer(static_cast<ID3D11Buffer *>(buffer), mapType, mapped);
}

// Unmap: the buffers stay mapped
inline void Vk_Unmap(ID3D11DeviceContext *, void *, unsigned)
{
}

// r_store_local.h's BindSampler (the inlined R_SetSampler)
inline void Vk_BindSampler(GfxCmdBufState *state, unsigned textureIndex, unsigned samplerIndex, unsigned char samplerState, GfxImage *image)
{
	if (state->samplerTexture[textureIndex] != image)
	{
		state->samplerTexture[textureIndex] = image;
		if (gfxvk::PassState *pass = Vk_Pass(state->prim.device))
			gfxvk::SetShaderResource(pass, textureIndex, image != nullptr ? gfxvk::TextureOf(image) : nullptr);
	}
	if (state->refSamplerState[samplerIndex] != samplerState)
	{
		state->refSamplerState[samplerIndex] = samplerState;
		const unsigned fullState = samplerState;
		if (state->samplerState[samplerIndex] != fullState)
		{
			R_HW_ForceSamplerState(state->prim.device, samplerIndex, fullState);
			state->samplerState[samplerIndex] = fullState;
		}
	}
}

// r_store_local.h's FlushStreams: the dirty interval of streams bound again
inline void Vk_FlushStreams(GfxCmdBufPrimState *state, int first, int last)
{
	if (first < 0)
		return;
	Vk_IASetVertexBuffers(state->device, static_cast<unsigned>(first), static_cast<unsigned>(last - first + 1), &state->streams.vbs[first],
		&state->streams.strides[first], &state->streams.offsets[first]);
}
#endif
#endif
