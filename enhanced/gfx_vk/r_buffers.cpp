// enhanced/gfx_vk/r_buffers.cpp: gfx_d3d/r_buffers.cpp's buffer creation for the Vulkan renderer. An engine
// ID3D11Buffer pointer holds the renderer's EngineBuffer (vk_buffer.h): static for a zone's vertex and index data,
// dynamic (one copy per discard) for the frame's own geometry. The faithful versions are in
// src/gfx_d3d/r_buffer_store.cpp; each keeps its bookkeeping (sizes, counts, the CPU-side copies) here.
#define T6_SOURCE "gfx_d3d/r_buffers.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "gfx_d3d/r_dx.h"
#include "gfx_d3d/r_buffer_store.h"
#include "gfx_d3d/r_particle_cloud.h"
#include "universal/dvar.h"
#include "enhanced/gfx_vk/vk_renderer.h"
#include <string.h>

extern const dvar_t *store_imageCreateDvar;
extern "C" {
extern GfxVertexBufferState store_skinnedVertexPool[2];
extern ID3D11Buffer *store_particleCloudVertexBuffer;
extern ID3D11Buffer *store_particleCloudIndexBuffer;
void *Store_SkinVirtualAlloc(int bytes);
[[noreturn]] void Store_SkinAllocFatal();
}

namespace {

ID3D11Buffer *Make(unsigned bytes, gfxvk::EngineBufferUse use, bool dynamic, const void *data)
{
	return reinterpret_cast<ID3D11Buffer *>(gfxvk::CreateEngineBuffer(&gfxvk::g_renderer->buffers, bytes, use, dynamic, data));
}

}  // namespace

void Load_IndexBuffer(ID3D11Buffer **out, void *data, int count)
{
	if (Dvar_GetBool(store_imageCreateDvar))
		*out = Make(static_cast<unsigned>(count) * 2u, gfxvk::ENGINE_INDEX_BUFFER, false, data);
}

void Load_VertexBuffer(ID3D11Buffer **out, void *data, int bytes)
{
	if (Dvar_GetBool(store_imageCreateDvar) && data)
		*out = Make(static_cast<unsigned>(bytes), gfxvk::ENGINE_VERTEX_BUFFER, false, data);
	else
		*out = nullptr;
}

void R_InitDynamicVertexBufferState(GfxVertexBufferState *state, int bytes)
{
	state->total = bytes;
	state->used = 0;
	if (Dvar_GetBool(store_imageCreateDvar))
		state->buffer = Make(static_cast<unsigned>(bytes), gfxvk::ENGINE_VERTEX_BUFFER, true, nullptr);
	state->verts = nullptr;
}

void R_ShutdownSkinnedVertexBuffers()
{
	for (GfxVertexBufferState &state : store_skinnedVertexPool)
	{
		if (state.buffer)
		{
			gfxvk::Renderer *renderer = gfxvk::g_renderer;
			gfxvk::ReleaseEngineBuffer(&renderer->buffers, reinterpret_cast<gfxvk::EngineBuffer *>(state.buffer), renderer->device.frameNumber);
			state.buffer = nullptr;
			VirtualFree(state.verts, 0, 0x8000);
			state.verts = nullptr;
		}
	}
}

void R_InitDynamicMesh(GfxMeshData *mesh, unsigned indexCount, unsigned vertCount, unsigned vertSize)
{
	mesh->thisPtr = mesh;
	if (Dvar_GetBool(store_imageCreateDvar))
		mesh->ib = Make(indexCount * 2u, gfxvk::ENGINE_INDEX_BUFFER, true, nullptr);
	mesh->indices = nullptr;
	auto *indices = static_cast<unsigned short *>(Store_SkinVirtualAlloc(static_cast<int>(indexCount * 2u)));
	if (!indices)
		Store_SkinAllocFatal();
	mesh->indices = indices;
	mesh->totalIndexCount = indexCount;
	mesh->indexCount = 0;
	mesh->vertSize = vertSize;
	R_InitDynamicVertexBufferState(&mesh->vb, static_cast<int>(vertCount * vertSize));
}
// 140738DA0, Vulkan: the faithful geometry (r_particle_cloud.h) in two static buffers.
void R_CreateParticleCloudBuffer()
{
	unsigned short indices[2][1024 * 6];
	ParticleCloudVertex verts[2][1024 * 4];
	R_BuildParticleCloud(verts, indices);
	store_particleCloudVertexBuffer = Make(sizeof(verts), gfxvk::ENGINE_VERTEX_BUFFER, false, verts);
	store_particleCloudIndexBuffer = Make(sizeof(indices), gfxvk::ENGINE_INDEX_BUFFER, false, indices);
}
#endif
