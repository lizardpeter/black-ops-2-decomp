// gfx_d3d/r_add_bsp.cpp, Store builds
#define T6_SOURCE "gfx_d3d/r_add_bsp.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_add_bsp_store.h"
#include "gfx_d3d/r_dpvs_store.h"

// 140756D50  CoDMPServer_PC 00A89300. Store omits the trailing viewParms.
void R_InitBspDrawSurfRegions(BspSurfRegions *regions, BspSurfRegionSetupInfo *setupInfo, int setupInfoCount)
{
    for (BspSurfRegion &region : regions->region) {
        R_InitBspDrawSurf(&region.surfData, nullptr, 0);
        region.triSurfCount = 0;
        region.prevDrawSurf.packed = ~0ull;
        region.isUsed = false;
    }
    for (int i = 0; i < setupInfoCount; ++i) {
        const BspSurfRegionSetupInfo &setup = setupInfo[i];
        BspSurfRegion &region = regions->region[setup.bspRegionType];
        region.sceneDrawSurfStage = setup.sceneDrawSurfStage;
        region.isUsed = true;
        region.surfData.drawSurfList.current = scene.drawSurfs[setup.sceneDrawSurfStage];
        region.surfData.drawSurfList.end = region.surfData.drawSurfList.current + setup.sceneDrawSurfMaxCount;
    }
}

static_assert(offsetof(StoreBspSurfNode, flags) == 0x3B && offsetof(StoreBspSurfNode, bounds) == 0x3C,
              "Store BSP surface flags and bounds");
static_assert(offsetof(GfxLight, origin) == 0x20 && offsetof(GfxLight, radius) == 0x2C, "Store BSP light bounds");

unsigned int R_GetLightingMask_Box(const GfxLight *lights, int count, const vec4_t *planes,
                                   const vec3_t &mins, const vec3_t &maxs);

static void R_FlushBspRegion(BspSurfRegion &region)
{
    if (region.triSurfCount) {
        R_AddBspDrawSurfs(region.prevDrawSurf, region.triSurfList, region.triSurfCount,
                          &region.surfData.delayedCmdBuf, &region.surfData.drawSurfList);
    }
}

// 140756E50  CoDMPServer_PC 00A89410
void R_AddAllBspDrawSurfacesRangeCamera(unsigned int beginSurface, unsigned int endSurface, BspSurfRegions *regions,
                                         LocalClientNum_t, const GfxLight *visibleLights, int visibleLightCount,
                                         TestForSunShadowList sunShadowListTest)
{
    const GfxWorldDpvsStatic &dpvs = store_world->dpvs;
    for (unsigned int i = beginSurface; i < endSurface; ++i) {
        if (!dpvs.surfaceVisData[0][i])
            continue;
        GfxDrawSurf drawSurf = dpvs.surfaceMaterials[i];
        eBspSurfRegionType type = BSP_SURF_REGION_LIT;
        if (sunShadowListTest == SUNSHADOWLIST_TEST_ENABLE) {
            __atomic_thread_fence(__ATOMIC_SEQ_CST);
            if (!(dpvs.surfaceVisData[1][i] | dpvs.surfaceVisData[2][i])) {
                drawSurf.packed = (drawSurf.packed & ~(0xFull << 52)) | (1ull << 52);
                type = BSP_SURF_REGION_LIGHT_MAP;
            }
            __atomic_thread_fence(__ATOMIC_SEQ_CST);
        }
        BspSurfRegion &region = regions->region[type];
        unsigned int mask = 0;
        if (visibleLightCount > 0) {
            const StoreBspSurfNode &surface = dpvs.surfaces[i];
            mask = R_GetLightingMask_Box(visibleLights, visibleLightCount,
                                         reinterpret_cast<const vec4_t *>(scene.dynamicSpotLightPlanes),
                                         reinterpret_cast<const vec3_t &>(surface.bounds[0]),
                                         reinterpret_cast<const vec3_t &>(surface.bounds[1]));
        }
        drawSurf.packed = (drawSurf.packed & ~(3ull << 30)) | (static_cast<unsigned long long>(mask) << 30);
        if (drawSurf.packed != region.prevDrawSurf.packed) {
            R_FlushBspRegion(region);
            unsigned int primary = (drawSurf.packed >> 44) & 0xFF;
            if (primary != 1 || ((drawSurf.packed >> 52) & 0xF) != 1) {
                // B1215: the 8-bit index can reach the padding byte just after the 255 flags.
                if (primary == 255)
                    scene.pad_de2ff = 1;
                else
                    scene.shadowableLightIsUsed[primary] = 1;
            }
            region.prevDrawSurf = drawSurf;
            region.triSurfCount = 0;
        }
        region.triSurfList[region.triSurfCount++] = static_cast<unsigned short>(i);
        if (region.triSurfCount == 128) {
            R_FlushBspRegion(region);
            region.triSurfCount = 0;
        }
    }

    for (BspSurfRegion &region : regions->region) {
        if (region.isUsed) {
            R_FlushBspRegion(region);
            R_EndDelayedCmdBuf(&region.surfData.delayedCmdBuf);
            unsigned int stage = region.sceneDrawSurfStage;
            scene.drawSurfCount[stage] = static_cast<int>(region.surfData.drawSurfList.current - scene.drawSurfs[stage]);
        }
    }
}

// Nonlit and shadow passes batch consecutive keys in the same way. The
// spotlight pass supplies a sorted index list in place of a linear range.
template <typename Visible>
static void R_SubmitBspRange(GfxBspDrawSurfData *data, unsigned int beginSurface, unsigned int endSurface,
                             Visible visible, const unsigned short *sorted = nullptr)
{
    const GfxDrawSurf *materials = store_world->dpvs.surfaceMaterials;
    unsigned short triSurfList[128];
    unsigned int count = 0;
    GfxDrawSurf prevDrawSurf = {~0ull};
    for (unsigned int i = beginSurface; i < endSurface; ++i) {
        if (!visible(i))
            continue;
        unsigned int index = sorted ? sorted[i] : i;
        GfxDrawSurf drawSurf = materials[index];
        if (prevDrawSurf.packed != drawSurf.packed) {
            if (count)
                R_AddBspDrawSurfs(prevDrawSurf, triSurfList, count, &data->delayedCmdBuf, &data->drawSurfList);
            prevDrawSurf = drawSurf;
            count = 0;
        }
        triSurfList[count++] = static_cast<unsigned short>(index);
        if (count == 128) {
            R_AddBspDrawSurfs(prevDrawSurf, triSurfList, count, &data->delayedCmdBuf, &data->drawSurfList);
            count = 0;
        }
    }
    if (count)
        R_AddBspDrawSurfs(prevDrawSurf, triSurfList, count, &data->delayedCmdBuf, &data->drawSurfList);
}

// 1407571E0  CoDMPServer_PC 00A899E0
void R_AddAllBspDrawSurfacesCameraNonlit(unsigned int beginSurface, unsigned int endSurface, unsigned int stage,
                                         unsigned int maxDrawSurfCount)
{
    GfxBspDrawSurfData data;
    R_InitBspDrawSurf(&data, scene.drawSurfs[stage], maxDrawSurfCount);
    const unsigned char *visData = store_world->dpvs.surfaceVisData[0];
    R_SubmitBspRange(&data, beginSurface, endSurface, [visData](unsigned int i) {
        return visData[i] && !(store_worldDpvsStatic->surfaces[i].flags & 8);
    });
    R_EndDelayedCmdBuf(&data.delayedCmdBuf);
    scene.drawSurfCount[stage] = static_cast<int>(data.drawSurfList.current - scene.drawSurfs[stage]);
}

// 140757520  CoDMPServer_PC 00A89EC0
void R_SortAllBspSurfacesCamera(int addAllList)
{
    if (addAllList == 0) {
        if (Dvar_GetBool(store_r_sortDrawSurfsBsp)) {
            R_SortDrawSurfs(scene.drawSurfs[0], scene.drawSurfCount[0]);
            R_SortDrawSurfs(scene.drawSurfs[3], scene.drawSurfCount[3]);
        }
    } else if (addAllList == 1) {
        R_SortDrawSurfs(scene.drawSurfs[7], scene.drawSurfCount[7]);
    } else if (addAllList == 2) {
        if (Dvar_GetBool(store_r_sortDrawSurfsBsp))
            R_SortDrawSurfs(scene.drawSurfs[16], scene.drawSurfCount[16]);
    } else {
        R_SortDrawSurfs(scene.drawSurfs[19], scene.drawSurfCount[19]);
    }
}

extern const dvar_t *store_sm_fastSunShadow;

// 140757600  CoDMPServer_PC 00A89FB0
void R_AddAllBspDrawSurfacesRangeSunShadow(GfxBspDrawSurfData *surfData, unsigned int partitionIndex,
                                            unsigned int beginSurface, unsigned int endSurface)
{
    const GfxWorldDpvsStatic &dpvs = store_world->dpvs;
    // B1214: the two loops selected by this test both use surfaceCastsSunShadow.
    bool fast = Dvar_GetBool(store_sm_fastSunShadow) && !frontEndDataOut->hasApproxSunDirChanged;
    (void)fast;
    const unsigned char *casts = dpvs.surfaceCastsSunShadow;
    const unsigned char *visData = dpvs.surfaceVisData[partitionIndex + 1];
    R_SubmitBspRange(surfData, beginSurface, endSurface, [visData, casts](unsigned int i) {
        return visData[i] && casts[i];
    });
}

// 140757A10  CoDMPServer_PC 00A8A600. Store drops shadowViewParms.
void R_AddAllBspDrawSurfacesSpotShadow(unsigned int spotShadowIndex, unsigned int primaryLightIndex)
{
    unsigned int stage = 37 + 3 * spotShadowIndex;
    unsigned long long *drawSurfs = scene.drawSurfs[stage];
    unsigned long long *first = drawSurfs + scene.drawSurfCount[stage];
    GfxBspDrawSurfData data;
    R_InitBspDrawSurf(&data, drawSurfs, scene.maxDrawSurfCount[stage]);
    data.drawSurfList.current = first;
    const GfxShadowGeometry &geometry = store_world->shadowGeom[primaryLightIndex];
    R_SubmitBspRange(&data, 0, geometry.surfaceCount, [](unsigned int) { return true; }, geometry.sortedSurfIndex);
    R_EndDelayedCmdBuf(&data.delayedCmdBuf);
    int added = static_cast<int>(data.drawSurfList.current - first);
    scene.drawSurfCount[stage] += added;
    // B1216: the sort starts at the base even when this pass appended to a nonempty list.
    if (Dvar_GetBool(store_r_sortDrawSurfsBsp))
        R_SortDrawSurfs(drawSurfs, added);
}
#endif
