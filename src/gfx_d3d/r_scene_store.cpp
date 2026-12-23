// gfx_d3d/r_scene.cpp, Store build (t6mp_msstore; ZM and SP share the source)
#define T6_SOURCE "gfx_d3d/r_scene.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"
#include "gfx_d3d/r_dpvs_store.h"

// 14070C5A0  gfx_d3d/r_scene.cpp (Xbox 360 client MAP: R_InitScene 82C55D00)
// Each of the 50 draw surface stages gets its list in the scene and the list's size; the stages and lists are the
// server PDB's GfxScene. The cached shadowable lights start out invalid.
#define T6_SCENE_STAGE(stage,list) \
    scene.drawSurfs[stage]=scene.list; \
    scene.maxDrawSurfCount[stage]=static_cast<int>(sizeof(scene.list)/sizeof(scene.list[0]))
void R_InitScene()
{
    T6_SCENE_STAGE(0,bspDrawSurfs);
    T6_SCENE_STAGE(1,smodelDrawSurfsLight);
    T6_SCENE_STAGE(2,entDrawSurfsLight);
    T6_SCENE_STAGE(3,bspDrawSurfsLightMap);
    T6_SCENE_STAGE(4,smodelDrawSurfsLightMapOpaque);
    T6_SCENE_STAGE(5,entDrawSurfsLightMapOpaque);
    T6_SCENE_STAGE(6,depthHackCameraDrawSurfs);
    T6_SCENE_STAGE(7,bspDrawSurfsLitTrans);
    T6_SCENE_STAGE(8,smodelDrawSurfsLitTrans);
    T6_SCENE_STAGE(9,entDrawSurfsLitTrans);
    T6_SCENE_STAGE(10,smodelDrawSurfsLitQuasiOpaque);
    T6_SCENE_STAGE(11,entDrawSurfsLitQuasiOpaque);
    T6_SCENE_STAGE(12,fxDrawSurfsLight);
    T6_SCENE_STAGE(13,fxDrawSurfsLightAuto);
    T6_SCENE_STAGE(14,fxDrawSurfsLightDecal);
    T6_SCENE_STAGE(15,codemeshDrawSurfsLight);
    T6_SCENE_STAGE(16,bspDrawSurfsEmissiveOpaque);
    T6_SCENE_STAGE(17,smodelDrawSurfsEmissiveOpaque);
    T6_SCENE_STAGE(18,entDrawSurfsEmissiveOpaque);
    T6_SCENE_STAGE(19,bspDrawSurfsEmissiveTrans);
    T6_SCENE_STAGE(20,smodelDrawSurfsEmissiveTrans);
    T6_SCENE_STAGE(21,entDrawSurfsEmissiveTrans);
    T6_SCENE_STAGE(22,smodelDrawSurfsEmissiveFX);
    T6_SCENE_STAGE(23,entDrawSurfsEmissiveFX);
    T6_SCENE_STAGE(24,fxDrawSurfsEmissive);
    T6_SCENE_STAGE(25,fxDrawSurfsEmissiveAuto);
    T6_SCENE_STAGE(26,fxDrawSurfsEmissiveDecal);
    T6_SCENE_STAGE(27,fxDrawSurfsEmissiveViewmodel);
    T6_SCENE_STAGE(28,fxDrawSurfsEmissiveSuperflare);
    T6_SCENE_STAGE(29,bspSunShadowDrawSurfs0);
    T6_SCENE_STAGE(30,smodelSunShadowDrawSurfs0);
    T6_SCENE_STAGE(31,entSunShadowDrawSurfs0);
    T6_SCENE_STAGE(32,codemeshSunShadowDrawSurfs0);
    T6_SCENE_STAGE(33,bspSunShadowDrawSurfs1);
    T6_SCENE_STAGE(34,smodelSunShadowDrawSurfs1);
    T6_SCENE_STAGE(35,entSunShadowDrawSurfs1);
    T6_SCENE_STAGE(36,codemeshSunShadowDrawSurfs1);
    T6_SCENE_STAGE(37,bspSpotShadowDrawSurfs0);
    T6_SCENE_STAGE(38,smodelSpotShadowDrawSurfs0);
    T6_SCENE_STAGE(39,entSpotShadowDrawSurfs0);
    T6_SCENE_STAGE(40,bspSpotShadowDrawSurfs1);
    T6_SCENE_STAGE(41,smodelSpotShadowDrawSurfs1);
    T6_SCENE_STAGE(42,entSpotShadowDrawSurfs1);
    T6_SCENE_STAGE(43,bspSpotShadowDrawSurfs2);
    T6_SCENE_STAGE(44,smodelSpotShadowDrawSurfs2);
    T6_SCENE_STAGE(45,entSpotShadowDrawSurfs2);
    T6_SCENE_STAGE(46,bspSpotShadowDrawSurfs3);
    T6_SCENE_STAGE(47,smodelSpotShadowDrawSurfs3);
    T6_SCENE_STAGE(48,entSpotShadowDrawSurfs3);
    T6_SCENE_STAGE(49,entDrawSurfsSonar);
    scene.invalidateShadowableLightCache=true;
}
#undef T6_SCENE_STAGE

extern "C" void qsort(void *base,size_t num,size_t width,int (*compare)(const void *,const void *));

// 140707E50  gfx_d3d/r_scene.cpp:6877 (CoDMPServer_PC 00A1F1C0)
// What a view can see: the cells its portals show, cached and sorted for the surface jobs that then start, and with
// recalculateShadows the sun shadow's two partitions around the view. The Store inlines R_DpvsGetVisibleCells and
// R_SunShadowMaps. dpvsGlob keeps pointing at the view's matrices.
void R_SetupVisibilityEarly(const GfxViewParms *viewParmsDpvs,unsigned int renderCullFlags,int recalculateShadows)
{
    R_SetupWorldSurfacesDpvs(viewParmsDpvs,renderCullFlags);
    // R_DpvsGetVisibleCells
    const unsigned int base=dpvsGlob.numCachedCells;
    dpvsGlob.cacheCells=true;
    dpvsGlob.cachedCellBase[0]=base;
    R_AddWorldSurfacesPortalWalk(viewParmsDpvs->bspCellIndex);
    const unsigned int count=dpvsGlob.numCachedCells-dpvsGlob.cachedCellBase[0];
    dpvsGlob.cacheCells=false;
    dpvsGlob.cachedCellCount[0]=count;
    for(unsigned int i=0;i<count;++i){
        const DpvsCachedCell *cell=&dpvsGlob.cachedCells[base+i];
        dpvsGlob.cellToCachedCellMap[cell->cellIndex]=cell;
    }
    qsort(&dpvsGlob.cachedCells[dpvsGlob.cachedCellBase[0]],dpvsGlob.cachedCellCount[0],sizeof(DpvsCachedCell),DpvsCachedCell::Compare);
    dpvsGlob.cellsCached=true;
    R_StartCachedDpvsBatches(0,1);
    if(recalculateShadows!=0){
        if(store_rg_sunShadowmapScale==0.0f||store_rg_sunShadowmapScale!=store_rg_sunShadowmapScale)
            R_SetupSunShadowGlobals();
        R_SetupSunShadowMaps(viewParmsDpvs,&frontEndDataOut->sunShadow);
        for(unsigned int partition=1;partition<=2;++partition)  // R_SunShadowMaps
            R_AddSunShadowSurfacesFrustumOnly(partition);
        R_FinishSunShadowMaps(1);
    }
}
#endif
