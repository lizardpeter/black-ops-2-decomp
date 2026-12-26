// enhanced/gfx_vk/r_scene.cpp: gfx_d3d/r_scene.cpp for the Vulkan renderer: the scene culled for every camera the late
// latch may turn it to (P0165; docs/late-latch.md).
#define T6_SOURCE "gfx_d3d/r_scene.cpp"
#if defined(T6_STORE) && defined(T6_EXPLICIT)
#include "gfx_d3d/r_dpvs_store.h"
#include "enhanced/camera_latch.h"

extern "C" void qsort(void *base, size_t num, size_t width, int (*compare)(const void *, const void *));

// 140707E50 (MP; ZM 140705A00), Vulkan: the faithful function (src/gfx_d3d/r_scene_store.cpp), with the player's scene
// (no cull flags, shadows set up) culled by the view CameraLatch_BeginScene gives: the scene's own, or wider when
// its camera may turn before it is drawn. The sun's shadow maps are fitted to the scene's own view either way: they reach
// past its edges, and a fit that changed with the mouse's speed would make shadows swim.
void R_SetupVisibilityEarly(const GfxViewParms *viewParmsDpvs, unsigned int renderCullFlags, int recalculateShadows)
{
	const GfxViewParms *cull = viewParmsDpvs;
	if (renderCullFlags == 0 && recalculateShadows != 0)
		cull = CameraLatch_BeginScene(const_cast<GfxViewParms *>(viewParmsDpvs));
	else
		CameraLatch_Mark(const_cast<GfxViewParms *>(viewParmsDpvs), CAMERA_LATCH_OFF);
	R_SetupWorldSurfacesDpvs(cull, renderCullFlags);
	const unsigned int base = dpvsGlob.numCachedCells;
	dpvsGlob.cacheCells = true;
	dpvsGlob.cachedCellBase[0] = base;
	R_AddWorldSurfacesPortalWalk(cull->bspCellIndex);
	const unsigned int count = dpvsGlob.numCachedCells - dpvsGlob.cachedCellBase[0];
	dpvsGlob.cacheCells = false;
	dpvsGlob.cachedCellCount[0] = count;
	for (unsigned int i = 0; i < count; ++i)
	{
		const DpvsCachedCell *cell = &dpvsGlob.cachedCells[base + i];
		dpvsGlob.cellToCachedCellMap[cell->cellIndex] = cell;
	}
	qsort(&dpvsGlob.cachedCells[dpvsGlob.cachedCellBase[0]], dpvsGlob.cachedCellCount[0], sizeof(DpvsCachedCell), DpvsCachedCell::Compare);
	dpvsGlob.cellsCached = true;
	R_StartCachedDpvsBatches(0, 1);
	if (recalculateShadows != 0)
	{
		if (store_rg_sunShadowmapScale == 0.0f || store_rg_sunShadowmapScale != store_rg_sunShadowmapScale)
			R_SetupSunShadowGlobals();
		R_SetupSunShadowMaps(viewParmsDpvs, &frontEndDataOut->sunShadow);
		for (unsigned int partition = 1; partition <= 2; ++partition)
			R_AddSunShadowSurfacesFrustumOnly(partition);
		R_FinishSunShadowMaps(1);
	}
}
#endif
