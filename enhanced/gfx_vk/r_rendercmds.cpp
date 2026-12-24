// enhanced/gfx_vk/r_rendercmds.cpp: gfx_d3d/r_rendercmds.cpp's release of the frame's meshes for the Vulkan renderer.
// The faithful version is in src/gfx_d3d/r_rendercmds_store.cpp.
#define T6_SOURCE "gfx_d3d/r_rendercmds.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "gfx_d3d/r_store_local.h"
#include "enhanced/gfx_vk/engine_objects.h"

namespace {

void ReleaseBuffer(ID3D11Buffer *&buffer)
{
	if (buffer != nullptr)
		gfxvk::ReleaseEngineBuffer(&gfxvk::g_renderer->buffers, reinterpret_cast<gfxvk::EngineBuffer *>(buffer), gfxvk::ReleaseFrame());
	buffer = nullptr;
}

// A mesh's CPU copies and its buffers. The faithful function releases the vertex buffer only: the index buffer
// R_InitDynamicMesh made is never released, so every device reset leaked it (bugs.tsv B0123).
void FreeMesh(GfxMeshData *mesh, bool verts)
{
	if (verts)
	{
		VirtualFree(mesh->vb.verts, 0, 0x8000);
		mesh->vb.verts = nullptr;
	}
	VirtualFree(mesh->indices, 0, 0x8000);
	mesh->indices = nullptr;
	ReleaseBuffer(mesh->vb.buffer);
	ReleaseBuffer(mesh->ib);
}

}  // namespace

// 14071B610, Vulkan: the code meshes, the mark and glass meshes of both back-end buffers and the full-scene quads.
void R_FreeRenderBuffers()
{
	for (int i = 0; i < 2; ++i)
		FreeMesh(&g_codeMesh[i], true);
	for (int i = 0; i < 2; ++i)
	{
		s_backEndData[i].endFence = nullptr;
		FreeMesh(&s_backEndData[i].markMesh, true);
	}
	for (int i = 0; i < 4; ++i)
		FreeMesh(&gfxMeshGlob.fullSceneViewMesh[i].meshData, false);
	for (int i = 0; i < 2; ++i)
		FreeMesh(&s_backEndData[i].glassMesh, true);
}

// R_FreeGlassRenderBuffers (the server's 00A2EF60), Vulkan: at a map's end, from GlassCl_FreeMemory
// (enhanced/gfx_vk/dynamic_memory.cpp).
void R_FreeGlassRenderBuffers()
{
	for (int i = 0; i < 2; ++i)
	{
		FreeMesh(&s_backEndData[i].glassMesh, true);
		s_backEndData[i].glassMesh = {};
	}
}
#endif
