// enhanced/gfx_vk/rb_shade.cpp: gfx_d3d/rb_shade.cpp's stream binding for the Vulkan renderer. The faithful version is
// in src/gfx_d3d/rb_shade_store.cpp.
#define T6_SOURCE "gfx_d3d/rb_shade.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "gfx_d3d/r_store_local.h"
#include "enhanced/gfx_vk/engine_objects.h"

// 14073D540 (MP; ZM 14073B070, SP 1405DFEB0), Vulkan: stream 0, with streams 1 and 2 cleared; only what changed is
// bound again.
void R_SetStreamSource(GfxCmdBufPrimState *state, ID3D11Buffer *buffer, unsigned int vertexOffset, unsigned int stride)
{
	gfxvk::PassState *pass = gfxvk::RendererPass(gfxvk::g_renderer, state->device);
	if (state->streams.vbs[0] != buffer || state->streams.offsets[0] != vertexOffset || state->streams.strides[0] != stride)
	{
		state->streams.vbs[0] = buffer;
		state->streams.offsets[0] = vertexOffset;
		state->streams.strides[0] = stride;
		if (pass != nullptr)
			gfxvk::SetVertexStream(pass, 0, reinterpret_cast<gfxvk::EngineBuffer *>(buffer), vertexOffset, stride);
	}
	for (int i = 1; i < 3; ++i)
	{
		if (state->streams.vbs[i] != nullptr || state->streams.offsets[i] != 0 || state->streams.strides[i] != 0)
		{
			state->streams.vbs[i] = nullptr;
			state->streams.offsets[i] = 0;
			state->streams.strides[i] = 0;
			if (pass != nullptr)
				gfxvk::SetVertexStream(pass, static_cast<uint32_t>(i), nullptr, 0, 0);
		}
	}
}
#endif
