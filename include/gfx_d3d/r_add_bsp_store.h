#pragma once
#include "gfx_d3d/r_store_local.h"
#include "gfx_d3d/r_rendercmds.h"

// gfx_d3d/r_add_cmdbuf.h. The Store prim buffer is indexed by 8-byte
// slots. The draw stream readers use pairs of 32-bit words for those slots.
struct GfxDelayedCmdBuf {
    unsigned long long primDrawSurfPos;
    unsigned int primDrawSurfSize;
    unsigned int pad;
    GfxDrawSurf drawSurfKey;
};
struct GfxDrawSurfList {
    unsigned long long *current;
    unsigned long long *end;
};
struct GfxBspDrawSurfData {
    GfxDelayedCmdBuf delayedCmdBuf;
    GfxDrawSurfList drawSurfList;
};
static_assert(offsetof(GfxDelayedCmdBuf, primDrawSurfSize) == 8 && offsetof(GfxDelayedCmdBuf, drawSurfKey) == 0x10 &&
              sizeof(GfxDelayedCmdBuf) == 0x18, "Store GfxDelayedCmdBuf");
static_assert(offsetof(GfxDrawSurfList, end) == 8 && offsetof(GfxBspDrawSurfData, drawSurfList) == 0x18 &&
              sizeof(GfxBspDrawSurfData) == 0x28, "Store GfxBspDrawSurfData");

static inline void R_InitBspDrawSurf(GfxBspDrawSurfData *data, unsigned long long *surfs, unsigned int count)
{
    data->delayedCmdBuf = {~0ull, 0, 0, {~0ull}};
    data->drawSurfList.current = surfs;
    data->drawSurfList.end = surfs ? surfs + count : nullptr;
}

static inline void R_WritePrimDrawSurfInt(GfxDelayedCmdBuf *buf, unsigned long long value)
{
    memcpy(&frontEndDataOut->primDrawSurfsBuf[2 * buf->primDrawSurfPos], &value, sizeof(value));
    ++buf->primDrawSurfPos;
    --buf->primDrawSurfSize;
}

static inline void R_EndDelayedCmdBuf(GfxDelayedCmdBuf *buf)
{
    if (buf->drawSurfKey.packed != ~0ull) {
        buf->drawSurfKey.packed = ~0ull;
        R_WritePrimDrawSurfInt(buf, 0);
    }
}

int R_AllocDrawSurf(GfxDelayedCmdBuf *buf, GfxDrawSurf drawSurf, GfxDrawSurfList *list, unsigned int size);
void R_AddBspDrawSurfs(GfxDrawSurf drawSurf, const unsigned short *list, unsigned int count,
                       GfxDelayedCmdBuf *buf, GfxDrawSurfList *drawSurfList);

enum eBspSurfRegionType {
    BSP_SURF_REGION_LIT,
    BSP_SURF_REGION_LIGHT_MAP,
    BSP_SURF_REGION_TYPE_COUNT
};
enum TestForSunShadowList {
    SUNSHADOWLIST_TEST_DISABLE,
    SUNSHADOWLIST_TEST_ENABLE
};
struct BspSurfRegionSetupInfo {
    eBspSurfRegionType bspRegionType;
    unsigned int sceneDrawSurfStage;
    unsigned int sceneDrawSurfMaxCount;
};
struct BspSurfRegion {
    unsigned short triSurfList[128];
    GfxBspDrawSurfData surfData;
    unsigned int triSurfCount;
    GfxDrawSurf prevDrawSurf;
    unsigned int sceneDrawSurfStage;
    bool isUsed;
};
struct BspSurfRegions {
    BspSurfRegion region[BSP_SURF_REGION_TYPE_COUNT];
};
static_assert(sizeof(BspSurfRegionSetupInfo) == 0xC && offsetof(BspSurfRegion, surfData) == 0x100 &&
              offsetof(BspSurfRegion, triSurfCount) == 0x128 && offsetof(BspSurfRegion, prevDrawSurf) == 0x130 &&
              offsetof(BspSurfRegion, sceneDrawSurfStage) == 0x138 && offsetof(BspSurfRegion, isUsed) == 0x13C &&
              sizeof(BspSurfRegion) == 0x140 && sizeof(BspSurfRegions) == 0x280, "Store BSP surface regions");
static_assert(offsetof(GfxScene, drawSurfs) == 0xDFEA0 && offsetof(GfxScene, drawSurfCount) == 0xDFDD8,
              "Store scene draw surfaces");

extern const dvar_t *store_r_sortDrawSurfsBsp;
void R_InitBspDrawSurfRegions(BspSurfRegions *regions, BspSurfRegionSetupInfo *setupInfo, int setupInfoCount);
void R_AddAllBspDrawSurfacesRangeCamera(unsigned int beginSurface, unsigned int endSurface, BspSurfRegions *regions,
                                         LocalClientNum_t localClientNum, const GfxLight *visibleLights, int visibleLightCount,
                                         TestForSunShadowList sunShadowListTest);
void R_AddAllBspDrawSurfacesCameraNonlit(unsigned int beginSurface, unsigned int endSurface, unsigned int stage,
                                         unsigned int maxDrawSurfCount);
void R_SortAllBspSurfacesCamera(int addAllList);
void R_AddAllBspDrawSurfacesRangeSunShadow(GfxBspDrawSurfData *surfData, unsigned int partitionIndex,
                                            unsigned int beginSurface, unsigned int endSurface);
