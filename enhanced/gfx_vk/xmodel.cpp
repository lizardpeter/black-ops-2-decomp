// enhanced/gfx_vk/xmodel.cpp: xanim/xmodel.cpp's release of a model's surface buffers for the Vulkan renderer.
#define T6_SOURCE "xanim/xmodel.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "gfx_d3d/r_store_local.h"
#include "enhanced/gfx_vk/engine_objects.h"

// 140210F70, Vulkan: as the faithful XModelReleaseResources (src/xanim/xmodel_store.cpp), each surface's vertex and
// index buffers given back to the renderer's buffer store, which frees them once the frame they were released in has
// finished on the GPU (vk_buffer.h); Release on them would be a call into the renderer's own object. Without a
// renderer (it went with its buffers) the pointers are only forgotten.
void XModelReleaseResources(XModel *model)
{
	gfxvk::Renderer *renderer = gfxvk::g_renderer;
	for (unsigned int i = 0; i < model->numsurfs; ++i)
	{
		StoreXSurface *surf = &model->surfs[i];
		if (surf->vb0 && renderer != nullptr)
			gfxvk::ReleaseEngineBuffer(&renderer->buffers, reinterpret_cast<gfxvk::EngineBuffer *>(surf->vb0), gfxvk::ReleaseFrame());
		surf->vb0 = nullptr;
		if (surf->ib && renderer != nullptr)
			gfxvk::ReleaseEngineBuffer(&renderer->buffers, reinterpret_cast<gfxvk::EngineBuffer *>(surf->ib), gfxvk::ReleaseFrame());
		surf->ib = nullptr;
	}
}
#endif
