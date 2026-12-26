// gfx_d3d/r_dpvs_static.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_dpvs_static.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_dpvs_store.h"
#include "gfx_d3d/r_worker_batch_store.h"
#include "t6_static.h"

T6_STATIC T6_THREAD unsigned char *g_smodelVisData T6_AT("", "g_smodelVisData");
T6_STATIC T6_THREAD unsigned char *g_surfaceVisData T6_AT("", "g_surfaceVisData");

// 140756090  gfx_d3d/r_dpvs_static.cpp:312 (CoDMPServer_PC 00A7CBD0)
int R_CullBoxLeaf(const float *mins,const float *maxs,const DpvsClipPlanes *clip)
{
    unsigned int count=clip->count;
    for(unsigned int i=0;i<count;++i){
        const float *c=clip->planes[i].coeffs;
        float x=(c[0]<0.0f)?mins[0]:maxs[0];
        float y=(c[1]<0.0f)?mins[1]:maxs[1];
        float z=(c[2]<0.0f)?mins[2]:maxs[2];
        if(c[3]+c[0]*x+c[1]*y+c[2]*z<=0.0f){
            return 1;
        }
    }
    return 0;
}

static void R_LoadOccluderBounds(const vec3_t *bounds, vec3_t *box)
{
    for (int i = 0; i < 2; ++i)
        for (int j = 0; j < 3; ++j)
            box[i].v[j] = Store_MaskFloat(bounds[i].v[j], g_keepXYZ.m128_u32[j]);
}

// For each plane choose the corner furthest along its normal, or the opposite
// corner for the overlap test. The Store shuffle adds x to z, then folds in y.
static bool R_InsideOccluder(const vec3_t *box, const vec4_t *planes, bool opposite)
{
    float maximum = 0.0f;
    for (int i = 4; i >= 0; --i) {
        const vec4_t &p = planes[i];
        float x = box[(p.x > 0.0f) != opposite].x * p.x;
        float y = box[(p.y > 0.0f) != opposite].y * p.y;
        float z = box[(p.z > 0.0f) != opposite].z * p.z;
        float distance = (y + 0.0f * p.w) + (x + z) - p.w;
        if (i == 4 || distance > maximum)
            maximum = distance;
    }
    return maximum < 0.0f;
}

// 140756130  CoDMPServer_PC 00A7CC60
bool TestOccluders(const vec3_t *bounds, int numOccluders, vec4_t *plane)
{
    if (!numOccluders)
        return false;
    vec3_t box[2];
    R_LoadOccluderBounds(bounds, box);
    for (int i = 0; i < numOccluders; ++i)
        if (R_InsideOccluder(box, &plane[i * 5], false))
            return true;
    return false;
}

// 140756330  CoDMPServer_PC 00A7CE50
vec4_t *TestOccludersPartial(const vec3_t *bounds, int *numOccludersPtr, vec4_t *plane)
{
    vec3_t box[2];
    R_LoadOccluderBounds(bounds, box);
    int i = 0;
    while (i < *numOccludersPtr) {
        const vec4_t *current = &plane[i * 5];
        if (R_InsideOccluder(box, current, false)) {
            *numOccludersPtr = 0;
            return nullptr;
        }
        if (R_InsideOccluder(box, current, true)) {
            ++i;
            continue;
        }

        // Move the rejected occluder to the tail and test its replacement.
        // B1204: the Store loads unaligned but rounds both destinations down.
        const vec4_t *last = &plane[--*numOccludersPtr * 5];
        vec4_t a[5], b[5];
        memcpy(a, current, sizeof(a));
        memcpy(b, last, sizeof(b));
        memcpy(reinterpret_cast<void *>(reinterpret_cast<size_t>(last) & ~size_t(15)), a, sizeof(a));
        memcpy(reinterpret_cast<void *>(reinterpret_cast<size_t>(current) & ~size_t(15)), b, sizeof(b));
    }
    return plane;
}

static float R_BoxCornerDistance(const GfxAabbTree *tree, const DpvsPlane &plane, bool positive)
{
    const float *p = plane.coeffs;
    float d = p[3];
    for (int i = 0; i < 3; ++i) {
        float value = ((p[i] >= 0.0f) == positive ? tree->maxs : tree->mins).v[i];
        d += p[i] * value;
    }
    return d;
}

// 1407567B0  CoDMPServer_PC 00A7D300
int R_AddAabbTreeSurfacesInFrustum_r(const GfxAabbTree *tree, const DpvsClipPlanes *planes, int treeDepth,
                                     int numOccluders, vec4_t *occluderPlanes)
{
    unsigned char *smodelVisData = g_smodelVisData;
    unsigned char *surfaceVisData = g_surfaceVisData;
    if (numOccluders) {
        const vec3_t bounds[2] = {tree->mins, tree->maxs};
        occluderPlanes = TestOccludersPartial(bounds, &numOccluders, occluderPlanes);
    }
    if (!occluderPlanes)
        return treeDepth;

    DpvsClipPlanes clip;
    clip.count = 0;
    for (unsigned int i = 0; i < planes->count; ++i) {
        const DpvsPlane &p = planes->planes[i];
        if (!(R_BoxCornerDistance(tree, p, true) > 0.0f))
            return treeDepth;
        if (!(R_BoxCornerDistance(tree, p, false) >= 0.0f))
            clip.planes[clip.count++] = p;
    }
    if (!clip.count && !numOccluders) {
        // Fully visible subtree. Its indices already include all descendants.
        for (unsigned int i = 0; i < tree->smodelIndexCount; ++i)
            smodelVisData[tree->smodelIndexes[i]] = 1;
        for (unsigned int i = 0; i < tree->surfaceCount; ++i)
            surfaceVisData[store_worldDpvsStatic->sortedSurfIndex[tree->startSurfIndex + i]] = 1;
    } else if (tree->childCount) {
        const GfxAabbTree *children = reinterpret_cast<const GfxAabbTree *>(
            reinterpret_cast<const unsigned char *>(tree) + tree->childrenOffset);
        // B1205: Store ignores the returned depths and passes zero to each child.
        for (unsigned int i = 0; i < tree->childCount; ++i)
            R_AddAabbTreeSurfacesInFrustum_r(&children[i], &clip, 0, numOccluders, occluderPlanes);
    } else {
        const GfxWorldDpvsStatic *world = store_worldDpvsStatic;
        for (unsigned int i = 0; i < tree->smodelIndexCount; ++i) {
            unsigned int index = tree->smodelIndexes[i];
            if (g_smodelVisData[index])
                continue;
            const GfxStaticModelInst &model = world->smodelInsts[index];
            const vec3_t bounds[2] = {model.mins, model.maxs};
            if (!R_CullBoxLeaf(model.mins.v, model.maxs.v, &clip) && !TestOccluders(bounds, numOccluders, occluderPlanes))
                g_smodelVisData[index] = 1;
        }
        for (unsigned int i = 0; i < tree->surfaceCount; ++i) {
            unsigned int index = world->sortedSurfIndex[tree->startSurfIndex + i];
            if (surfaceVisData[index])
                continue;
            vec3_t bounds[2];
            memcpy(bounds, world->surfaces[index].bounds, sizeof(bounds));
            if (!R_CullBoxLeaf(bounds[0].v, bounds[1].v, &clip) && !TestOccluders(bounds, numOccluders, occluderPlanes))
                surfaceVisData[index] = 1;
        }
    }
    return treeDepth;
}

// 140756C30  CoDMPServer_PC 00A7D990
int R_AddCellStaticSurfacesInFrustum(const GfxCell *cell, const DpvsPlanes *planes, unsigned int viewIndex)
{
    if (!cell->aabbTree)
        return 0;
    DpvsClipPlanes clip;
    clip.count = planes->count;
    // B1206: copies the command's count directly into the 16-plane clip buffer.
    if (clip.count)
        memcpy(clip.planes, planes->planes, sizeof(DpvsPlane) * clip.count);
    if (viewIndex)
        return R_AddAabbTreeSurfacesInFrustum_r(cell->aabbTree, &clip, 1, 0, dpvsGlob.occluderPlanes);

    // Camera culling permutes the active occluders. Keep that order private to this tree.
    alignas(16) vec4_t occluderPlanes[325];
    for (int i = 0; i < 5 * dpvsGlob.numOccluders; ++i)
        occluderPlanes[i] = dpvsGlob.occluderPlanes[i];
    return R_AddAabbTreeSurfacesInFrustum_r(cell->aabbTree, &clip, 1, dpvsGlob.numOccluders, occluderPlanes);
}

// 14073ED30  gfx_d3d/r_workercmds.cpp 00A68670 with R_AddCellStaticSurfacesInFrustumCmd (00A7DCF0) inlined
int r_dpvs_staticCallback(jqBatch *batch)
{
    const DpvsCellCmd *cmd = R_WorkerInput<DpvsCellCmd>(batch);
    unsigned int viewIndex = cmd->viewIndex;
    g_smodelVisData = store_worldDpvsStatic->smodelVisData[viewIndex];
    g_surfaceVisData = store_worldDpvsStatic->surfaceVisData[viewIndex];
    if (cmd->type == 1) {
        const DpvsCachedCell *cached = &dpvsGlob.cachedCells[cmd->cachedCellIndex];
        const DpvsPlane *frustumPlanes = cmd->planes;
        const GfxCell *cell = nullptr;
        int currCellIndex = -1;
        for (int remaining = cmd->cachedCellCount; remaining; --remaining, ++cached) {
            if (currCellIndex != static_cast<int>(cached->cellIndex)) {
                currCellIndex = cached->cellIndex;
                cell = &cmd->cell[currCellIndex];
            }
            DpvsPlanes planes = {cached->frustumPlaneCount ? frustumPlanes : &dpvsGlob.childPlanes[cached->planeIndex],
                                 static_cast<int>(cached->planeCount)};
            R_AddCellStaticSurfacesInFrustum(cell, &planes, viewIndex);
        }
    } else {
        DpvsPlanes planes = {cmd->planes, cmd->planeCount};
        R_AddCellStaticSurfacesInFrustum(cmd->cell, &planes, viewIndex);
    }
    return R_FinishWorkerBatch(batch, 0);
}
#endif
