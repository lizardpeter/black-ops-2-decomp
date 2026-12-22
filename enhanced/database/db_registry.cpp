// enhanced/database/db_registry.cpp: a map's buffers are released with its zone (P0094, records/bugs.tsv B0186). The
// faithful file is src/database/db_registry_store.cpp.
//
// The zone unloader calls this for the world the way it calls XModelReleaseResources for a model: the asset's own
// header, its data still loaded, the render thread idle and its streams cleared (DB_UnbindRenderState, by both callers).
#define T6_SOURCE "database/db_registry.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// as in database/db_registry.h, which can't be included beside r_store_local.h (each declares DB_FindXAssetHeader)
union XAssetHeader
{
	GfxWorld *gfxWorld;
	void *data;
};
[[noreturn]] void Sys_Error(const char *error, ...);
void R_ReleaseWorldBuffers(GfxWorld *world);  // enhanced/gfx_d3d/r_bsp.cpp

// 140211210: as the faithful DB_RemoveGfxWorld, then the world's buffers
void DB_RemoveGfxWorld(XAssetHeader header)
{
	if (rgp.world)
		Sys_Error("Cannot unload bsp while it is in use");
	rgp.pad_9c01[0] = 0;
	if (header.gfxWorld)
		R_ReleaseWorldBuffers(header.gfxWorld);
}
#endif
