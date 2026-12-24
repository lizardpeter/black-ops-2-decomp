// include/gfx_d3d/r_dpvs_store.h: the portal walk's state (gfx_d3d/r_dpvs.cpp's dpvsGlob) as the Store builds lay it
// out: the server PDB's DpvsGlob with 8-byte pointers. Only the fields the reconstruction uses are named.
#pragma once
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"
#include "gfx_d3d/r_pipeline_state_store.h"

// One visit of a cell by the portal walk: the planes it was seen through (server: 4 bytes, the same fields)
struct DpvsCachedCell {
    unsigned int cellIndex:10;
    unsigned int planeIndex:12;
    unsigned int planeCount:5;
    unsigned int frustumPlaneCount:5;
    static int Compare(const void *a,const void *b);  // 1406F6170: by cell, then planeIndex, then frustumPlaneCount
};
static_assert(sizeof(DpvsCachedCell)==4,"Store DpvsCachedCell");

struct DpvsGlob {
    unsigned char pad0[0x29];                        // nearPlane, farPlane, farPlaneEnabled
    bool cacheCells;                                 // the walk under way records the cells it visits
    bool cellsCached;                                // cachedCells holds the camera's
    unsigned char pad1[0xc4a4-0x2b];
    unsigned int numCachedCells;
    unsigned int numCachedPlanes;
    unsigned int cachedCellCount[3];                 // per view: the camera, then the sun shadow's two partitions
    unsigned int cachedCellBase[3];
    DpvsCachedCell cachedCells[512];
    const DpvsCachedCell *cellToCachedCellMap[256];
};
static_assert(offsetof(DpvsGlob,numCachedCells)==0xc4a4,"Store DpvsGlob numCachedCells");
static_assert(offsetof(DpvsGlob,cachedCellCount)==0xc4ac,"Store DpvsGlob cachedCellCount");
static_assert(offsetof(DpvsGlob,cachedCells)==0xc4c4,"Store DpvsGlob cachedCells");
static_assert(offsetof(DpvsGlob,cellToCachedCellMap)==0xccc8,"Store DpvsGlob cellToCachedCellMap");

extern DpvsGlob dpvsGlob;                  // 14265FFC0
extern float store_rg_sunShadowmapScale;   // 1427F1D50: rg.sunShadowmapScale, 0 until a world's sun is set up

void R_SetupWorldSurfacesDpvs(const GfxViewParms *viewParms,unsigned int renderCullFlags);              // 1406FF1A0
void R_AddWorldSurfacesPortalWalk(int cameraCellIndex);                                                 // 140700240
void R_StartCachedDpvsBatches(unsigned int viewIndex,unsigned int renderCullFlags);                     // 1407003F0
void R_SetupSunShadowGlobals();                                                                         // 140708170
void R_SetupSunShadowMaps(const GfxViewParms *viewParms,GfxSunShadow *sunShadow);                       // 14075A2B0
void R_AddSunShadowSurfacesFrustumOnly(unsigned int viewIndex);                                         // 1406FECD0
void R_FinishSunShadowMaps(int viewInfoCount);                                                          // 14075A8B0
void R_SetupViewProjectionMatrices(GfxViewParms *viewParms,bool a,bool b);                              // 140701FA0
void R_SetupVisibilityEarly(const GfxViewParms *viewParmsDpvs,unsigned int renderCullFlags,int recalculateShadows);  // 140707E50
#endif
