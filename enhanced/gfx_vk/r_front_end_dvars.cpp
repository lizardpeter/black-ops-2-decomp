// enhanced/gfx_vk/r_front_end_dvars.cpp: R_UpdateFrontEndDvarOptions for the Vulkan renderer (P0163, B0237). It is the
// faithful function with one thing changed: the shadow maps' old views are the renderer's own, and are released as
// such. The exe's function calls them as Direct3D objects, so changing the shadow quality ended the game.
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "gfx_d3d/r_store_local.h"
#include "enhanced/gfx_vk/engine_objects.h"

#define T6_RELEASE_TARGET_VIEW(view) \
	gfxvk::ReleaseTargetView(&gfxvk::g_renderer->targets, gfxvk::TargetOf(view), gfxvk::ReleaseFrame())
#include "../../src/gfx_d3d/r_front_end_dvars_store.cpp"
#endif
