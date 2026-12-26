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

struct PortalHeapNode {
    GfxPortal *portal;
    float dist;
    unsigned char pad[4]; // copied with the node when repairing the heap
};
static_assert(offsetof(PortalHeapNode, dist) == 8 && sizeof(PortalHeapNode) == 0x10, "Store PortalHeapNode");

union GfxHullPointsPool {
    GfxHullPointsPool *nextFree;
    vec2_t points[64];
};
static_assert(sizeof(GfxHullPointsPool) == 0x200, "Store GfxHullPointsPool");

struct GfxPortalWritable {
    bool isQueued;
    bool isAncestor;
    unsigned char recursionDepth;
    unsigned char hullPointCount;
    vec2_t *hullPoints;
    GfxPortal *queuedParent;
};
struct GfxPortal {
    GfxPortalWritable writable;
    DpvsPlane plane;
    GfxCell *cell;
    vec3_t *vertices;
    unsigned char vertexCount;
    vec3_t hullAxis[2];
    vec3_t bounds[2];
};
static_assert(offsetof(GfxPortalWritable, hullPointCount) == 3 && offsetof(GfxPortalWritable, hullPoints) == 8 &&
              offsetof(GfxPortalWritable, queuedParent) == 0x10 && offsetof(GfxPortal, plane) == 0x18 &&
              offsetof(GfxPortal, cell) == 0x30 && offsetof(GfxPortal, vertices) == 0x38 &&
              offsetof(GfxPortal, vertexCount) == 0x40 && offsetof(GfxPortal, hullAxis) == 0x44 &&
              offsetof(GfxPortal, bounds) == 0x5c &&
              sizeof(GfxPortal) == 0x78, "Store GfxPortal");

enum DpvsClipChildren {
    DPVS_DONT_CLIP_CHILDREN = 0,
    DPVS_CLIP_CHILDREN = 1
};

struct GfxAabbTree {
    vec3_t mins;
    vec3_t maxs;
    unsigned short childCount;
    unsigned short surfaceCount;
    unsigned short startSurfIndex;
    unsigned short smodelIndexCount;
    unsigned short *smodelIndexes;
    int childrenOffset;
};
static_assert(offsetof(GfxAabbTree, childCount) == 0x18 && offsetof(GfxAabbTree, smodelIndexCount) == 0x1e &&
              offsetof(GfxAabbTree, smodelIndexes) == 0x20 && offsetof(GfxAabbTree, childrenOffset) == 0x28 &&
              sizeof(GfxAabbTree) == 0x30, "Store GfxAabbTree");

struct GfxStaticModelInst {
    vec3_t mins;
    vec3_t maxs;
    vec3_t lightingOrigin;
};
static_assert(offsetof(GfxStaticModelInst, maxs) == 0xC && sizeof(GfxStaticModelInst) == 0x24,
              "Store GfxStaticModelInst");

struct DpvsPlanes {
    const DpvsPlane *planes;
    int count;
};
static_assert(offsetof(DpvsPlanes, count) == 8 && sizeof(DpvsPlanes) == 0x10, "Store DpvsPlanes");

struct DpvsCellCmd {
    unsigned char type;
    unsigned char viewIndex;
    unsigned char planeCount;
    unsigned char frustumPlaneCount;
    const DpvsPlane *planes;
    union {
        const GfxCell *cell;
        unsigned int cellIndex;
    };
    unsigned short cachedCellIndex;
    unsigned short cachedCellCount;
};
static_assert(offsetof(DpvsCellCmd, planes) == 8 && offsetof(DpvsCellCmd, cell) == 0x10 &&
              offsetof(DpvsCellCmd, cachedCellIndex) == 0x18 && sizeof(DpvsCellCmd) == 0x20, "Store DpvsCellCmd");

struct DpvsDynamicCellCmd_Individual {
    const DpvsPlane *planes;
    unsigned int cellIndex;
    unsigned short viewIndex;
    unsigned char planeCount;
    unsigned char frustumPlaneCount;
};
struct DpvsDynamicCellCmd {
    unsigned int numBatches;
    DpvsDynamicCellCmd_Individual batches[6];
};
static_assert(offsetof(DpvsDynamicCellCmd_Individual, viewIndex) == 0xC &&
              sizeof(DpvsDynamicCellCmd_Individual) == 0x10 && offsetof(DpvsDynamicCellCmd, batches) == 8 &&
              sizeof(DpvsDynamicCellCmd) == 0x68, "Store DpvsDynamicCellCmd");

struct DpvsGlob {
    DpvsPlane nearPlane;
    DpvsPlane farPlane;
    bool farPlaneEnabled;
    bool cacheCells;                                 // the walk under way records the cells it visits
    bool cellsCached;                                // cachedCells holds the camera's
    unsigned char pad1[0x30 - 0x2B];
    const GfxMatrix *viewProjMtx;
    const GfxMatrix *invViewProjMtx;
    const GfxMatrix *projMtx;
    vec4_t viewOrg;
    int viewOrgIsDir;
    unsigned char pad5c[0x20];
    int queuedCount;
    PortalHeapNode *portalQueue;
    GfxHullPointsPool *nextFreeHullPoints;
    float cullDist;
    DpvsPlane childPlanes[2048];
    unsigned char padA094[0xae40-0xa094];
    unsigned int *cellCasterBitsForCell;
    unsigned char cellVisible[256];
    unsigned char cellForceInvisible[256];
    unsigned char padB048[8];
    vec4_t occluderPlanes[325];
    int numOccluders;
    unsigned int numCachedCells;
    unsigned int numCachedPlanes;
    unsigned int cachedCellCount[3];                 // per view: the camera, then the sun shadow's two partitions
    unsigned int cachedCellBase[3];
    DpvsCachedCell cachedCells[512];
    const DpvsCachedCell *cellToCachedCellMap[256];
};
static_assert(offsetof(DpvsGlob, viewProjMtx) == 0x30 && offsetof(DpvsGlob, invViewProjMtx) == 0x38 &&
              offsetof(DpvsGlob, projMtx) == 0x40, "Store DpvsGlob projection matrices");
static_assert(offsetof(DpvsGlob, viewOrg) == 0x48 && offsetof(DpvsGlob, viewOrgIsDir) == 0x58 &&
              offsetof(DpvsGlob, queuedCount) == 0x7C && offsetof(DpvsGlob, portalQueue) == 0x80 &&
              offsetof(DpvsGlob, nextFreeHullPoints) == 0x88, "Store DpvsGlob portal queue");
static_assert(offsetof(DpvsGlob, cellCasterBitsForCell) == 0xae40, "Store DpvsGlob cell caster bits");
static_assert(offsetof(DpvsGlob, childPlanes) == 0x94 && offsetof(DpvsGlob, cellVisible) == 0xae48 &&
              offsetof(DpvsGlob, cellForceInvisible) == 0xaf48, "Store DpvsGlob cell visibility");
static_assert(offsetof(DpvsGlob, occluderPlanes) == 0xb050 && offsetof(DpvsGlob, numOccluders) == 0xc4a0,
              "Store DpvsGlob occluders");
static_assert(offsetof(DpvsGlob,numCachedCells)==0xc4a4,"Store DpvsGlob numCachedCells");
static_assert(offsetof(DpvsGlob,cachedCellCount)==0xc4ac,"Store DpvsGlob cachedCellCount");
static_assert(offsetof(DpvsGlob,cachedCells)==0xc4c4,"Store DpvsGlob cachedCells");
static_assert(offsetof(DpvsGlob,cellToCachedCellMap)==0xccc8,"Store DpvsGlob cellToCachedCellMap");

extern GfxWorldDpvsStatic *store_worldDpvsStatic;   // 1427E7380, initialized from store_world->dpvs
extern DpvsGlob dpvsGlob;                  // 14265FFC0
extern float store_rg_sunShadowmapScale;   // 1427F1D50: rg.sunShadowmapScale, 0 until a world's sun is set up

bool TestOccluders(const vec3_t *bounds, int numOccluders, vec4_t *plane);            // 140756130
vec4_t *TestOccludersPartial(const vec3_t *bounds, int *numOccludersPtr, vec4_t *plane); // 140756330
int R_CullBoxDpvs(const vec3_t &min, const vec3_t &max, const DpvsPlane *planes, int planeCount); // 1405BA9A0
int Store_CullSphereDpvs(const vec3_t &center, float radius, const DpvsPlane *planes, int planeCount); // 1406F60E0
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
