// gfx_d3d/r_dpvs.cpp, Store builds
#define T6_SOURCE "gfx_d3d/r_dpvs.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_worker_batch_store.h"
#include "gfx_d3d/r_dpvs_store.h"
#include "t6_static.h"

// 1405BA9A0  CoDMPServer_PC 008F04C0, gfx_d3d/r_dpvs.h:523
int R_CullBoxDpvs(const vec3_t &min, const vec3_t &max, const DpvsPlane *planes, int planeCount)
{
    for (int i = 0; i < planeCount; ++i) {
        const float *p = planes[i].coeffs;
        float distance = p[3];
        for (int j = 0; j < 3; ++j)
            distance += p[j] * (p[j] >= 0.0f ? max.v[j] : min.v[j]);
        if (!(distance > 0.0f))
            return 1;
    }
    return 0;
}

// 1406F60E0  The sphere counterpart to the server's R_CullBoxDpvs.
// Tangency counts as culled. Preserve the order of the two partial sums.
int Store_CullSphereDpvs(const vec3_t &center, float radius, const DpvsPlane *planes, int planeCount)
{
    for (int i = 0; i < planeCount; ++i) {
        const float *p = planes[i].coeffs;
        float xy = center.y * p[1] + center.x * p[0];
        float zw = (radius + p[3]) + center.z * p[2];
        if (!(xy + zw > 0.0f))
            return 1;
    }
    return 0;
}

// 1406F8260  CoDMPServer_PC 00A04170
int R_CellForPoint(const vec3_t &origin)
{
    const StoreGfxWorldDpvsPlanes &dpvs = store_world->dpvsPlanes;
    const unsigned short *node = dpvs.nodes;
    for (;;) {
        int planeIndex = node[0] - (dpvs.cellCount + 1);
        if (planeIndex < 0)
            return node[0] - 1;
        const cplane_s &plane = dpvs.planes[planeIndex];
        float side = origin.y * plane.normal[1] + origin.x * plane.normal[0]
                   + origin.z * plane.normal[2] - plane.dist;
        node += side > 0.0f ? 2 : node[1];
    }
}

static float R_ProbeDistanceSq(const vec3_t &origin, const GfxReflectionProbe &probe)
{
    float x = origin.x - probe.origin[0];
    float y = origin.y - probe.origin[1];
    float z = origin.z - probe.origin[2];
    return y * y + x * x + z * z;
}

// 1406F85A0  CoDMPServer_PC 00A04560
unsigned int R_FindNearestReflectionProbeInCell(int cellIndex, const vec3_t &origin)
{
    const GfxCell &cell = store_world->cells[cellIndex];
    unsigned int best = 0;
    float nearest = __FLT_MAX__;
    for (unsigned int i = 0; i < cell.reflectionProbeCount; ++i) {
        unsigned int index = cell.reflectionProbes[i];
        float distance = R_ProbeDistanceSq(origin, g_worldDraw->reflectionProbes[index]);
        if (distance < nearest) {
            best = index;
            nearest = distance;
        }
    }
    return best;
}

static bool R_ProbeVolumeContains(const GfxReflectionProbeVolumeData &volume, const vec3_t &origin)
{
    for (const auto &plane : volume.volumePlanes) {
        float xy = origin.y * plane[1] + origin.x * plane[0];
        float zw = origin.z * plane[2] + plane[3];
        if (!(xy + zw >= 1.0f))
            return false;
    }
    return true;
}

// 1406F8880  CoDMPServer_PC 00A04AC0, R_FindNearestReflectionProbe inlined
unsigned int R_CalcReflectionProbeIndex(const vec3_t &origin)
{
    const GfxReflectionProbe *probes = g_worldDraw->reflectionProbes;
    const unsigned int count = g_worldDraw->reflectionProbeCount;
    for (unsigned int i = 1; i < count; ++i) {
        for (unsigned int j = 0; j < probes[i].probeVolumeCount; ++j) {
            if (R_ProbeVolumeContains(probes[i].probeVolumes[j], origin))
                return i;
        }
    }
    int cell = R_CellForPoint(origin);
    if (cell != -1)
        return R_FindNearestReflectionProbeInCell(cell, origin);

    unsigned int best = 0;
    float nearest = __FLT_MAX__;
    // B1200: the fallback increments a byte against the full 32-bit count.
    for (unsigned char i = 1; i < count; ++i) {
        if (probes[i].probeVolumeCount)
            continue;
        float distance = R_ProbeDistanceSq(origin, probes[i]);
        // COMISS/JNC also accepts unordered distances in the fallback.
        if (!(distance >= nearest)) {
            best = i;
            nearest = distance;
        }
    }
    return best;
}

int BoxInPlanes(const vec4_t *planes, unsigned int numPlanes, const vec3_t &mins, const vec3_t &maxs);
int SphereInPlanes(const vec4_t *planes, unsigned int numPlanes, const vec3_t &center, float radius);

// 1404DB8E0 groups the contributions from each side separately. A reversed
// bound can contribute on both sides, and an unordered delta contributes zero.
static float R_LightBoxDistanceSq(const float *origin, const vec3_t &mins, const vec3_t &maxs)
{
    float below[3], above[3];
    for (int i = 0; i < 3; ++i) {
        float low = mins[i] - origin[i];
        float high = origin[i] - maxs[i];
        below[i] = low >= 0.0f ? low * low : 0.0f;
        above[i] = high >= 0.0f ? high * high : 0.0f;
    }
    return (above[1] + above[2] + above[0]) + (below[2] + below[0] + below[1]);
}

// 1406F8A30  CoDMPServer_PC 00A04B60
unsigned int R_GetLightingMask_Box(const GfxLight *lights, int count, const vec4_t *planes,
                                   const vec3_t &mins, const vec3_t &maxs)
{
    unsigned int mask = 0;
    for (int i = 0; i < count && mask != 3; ++i) {
        const GfxLight &light = lights[i];
        if (R_LightBoxDistanceSq(light.origin, mins, maxs) > light.radius * light.radius)
            continue;
        if (light.type == 5)
            mask |= 1;
        else if (BoxInPlanes(planes, 6, mins, maxs))
            mask |= 2;
    }
    return mask;
}

// 1406F8B00  CoDMPServer_PC 00A04CB0
unsigned int R_GetLightingMask_Sphere(const GfxLight *lights, int count, const vec4_t *planes,
                                      const vec3_t &center, float radius)
{
    unsigned int mask = 0;
    for (int i = 0; i < count && mask != 3; ++i) {
        const GfxLight &light = lights[i];
        float x = center.x - light.origin[0];
        float y = center.y - light.origin[1];
        float z = center.z - light.origin[2];
        float reach = radius + light.radius;
        if (y * y + x * x + z * z > reach * reach)
            continue;
        if (light.type == 5)
            mask |= 1;
        else if (SphereInPlanes(planes, 6, center, radius))
            mask |= 2;
    }
    return mask;
}

struct AddSceneEntSurfsCmd
{
    const GfxLight *visibleLights;
    int visibleLightCount;
    vec4_t *dynamicSpotLightPlanes;
    const GfxViewParms *viewParms;
    GfxDrawSurf **drawSurfs;
    GfxDrawSurf **lastDrawSurfs;
    void *sceneEnts;
    unsigned char *sceneEntVisData;
    unsigned char *sceneEntVisDataSunShadow0;
    unsigned char *sceneEntVisDataSunShadow1;
    unsigned int sceneEntStart;
    unsigned int sceneEntCount;
    bool isExtraCamera;
    bool sonarUseThermalMaterial;
    bool lightmapOnlyEntSurfs;
};
static_assert(offsetof(AddSceneEntSurfsCmd, visibleLightCount) == 8 &&
              offsetof(AddSceneEntSurfsCmd, dynamicSpotLightPlanes) == 0x10 &&
              offsetof(AddSceneEntSurfsCmd, drawSurfs) == 0x20 &&
              offsetof(AddSceneEntSurfsCmd, lastDrawSurfs) == 0x28 &&
              offsetof(AddSceneEntSurfsCmd, sceneEnts) == 0x30 &&
              offsetof(AddSceneEntSurfsCmd, sceneEntVisData) == 0x38 &&
              offsetof(AddSceneEntSurfsCmd, sceneEntVisDataSunShadow0) == 0x40 &&
              offsetof(AddSceneEntSurfsCmd, sceneEntVisDataSunShadow1) == 0x48 &&
              offsetof(AddSceneEntSurfsCmd, sceneEntStart) == 0x50 &&
              offsetof(AddSceneEntSurfsCmd, sceneEntCount) == 0x54 &&
              offsetof(AddSceneEntSurfsCmd, isExtraCamera) == 0x58 &&
              offsetof(AddSceneEntSurfsCmd, lightmapOnlyEntSurfs) == 0x5A, "Store AddSceneEntSurfsCmd");

struct GfxSceneBrush
{
    BModelDrawInfo info;
    unsigned short entnum;
    const GfxBrushModel *bmodel;
    GfxPlacement placement;
    const void *brushConstantSet;
    unsigned char reflectionProbeIndex;
};
struct GfxSceneGlassBrush
{
    GfxPlacement placement;
    const GfxBrushModel *bmodel;
    Material *altStreamingMaterial;
    BModelDrawInfo info;
    unsigned char reflectionProbeIndex;
};
static_assert(offsetof(GfxSceneBrush, info) == 0 && offsetof(GfxSceneBrush, bmodel) == 8 &&
              offsetof(GfxSceneBrush, placement) == 0x10 && offsetof(GfxSceneBrush, reflectionProbeIndex) == 0x38 &&
              sizeof(GfxSceneBrush) == 0x40, "Store GfxSceneBrush");
static_assert(offsetof(GfxSceneGlassBrush, placement) == 0 && offsetof(GfxSceneGlassBrush, bmodel) == 0x20 &&
              offsetof(GfxSceneGlassBrush, info) == 0x30 && offsetof(GfxSceneGlassBrush, reflectionProbeIndex) == 0x32 &&
              sizeof(GfxSceneGlassBrush) == 0x38, "Store GfxSceneGlassBrush");

void R_AddBModelSurfacesCamera(BModelDrawInfo *__restrict info, const GfxBrushModel *__restrict bmodel,
                               GfxDrawSurf **drawSurfs, GfxDrawSurf **lastDrawSurfs,
                               unsigned int probe, unsigned int mask, bool sunShadow);

static bool R_SceneEntHasSunShadow(const AddSceneEntSurfsCmd *cmd, unsigned int index)
{
    return !cmd->lightmapOnlyEntSurfs || cmd->isExtraCamera ||
           (cmd->sceneEntVisDataSunShadow0[index] & 1) || (cmd->sceneEntVisDataSunShadow1[index] & 1);
}

template<typename Brush>
static int R_AddWorkerBrushSurfs(jqBatch *batch)
{
    AddSceneEntSurfsCmd *cmd = R_WorkerInput<AddSceneEntSurfsCmd>(batch);
    Brush *brushes = static_cast<Brush *>(cmd->sceneEnts);
    const vec4_t *planes = cmd->dynamicSpotLightPlanes;
    for (unsigned int i = 0; i < cmd->sceneEntCount; ++i) {
        unsigned int index = cmd->sceneEntStart + i;
        if (!(cmd->sceneEntVisData[index] & 1))
            continue;
        Brush &brush = brushes[index];
        const GfxBrushModel *model = brush.bmodel;
        const GfxBrushModelWritable &bounds = model->writable;
        unsigned int mask = R_GetLightingMask_Box(cmd->visibleLights, cmd->visibleLightCount, planes,
                                                 reinterpret_cast<const vec3_t &>(bounds.mins),
                                                 reinterpret_cast<const vec3_t &>(bounds.maxs));
        unsigned int probe = R_CalcReflectionProbeIndex(reinterpret_cast<const vec3_t &>(brush.placement.origin));
        brush.reflectionProbeIndex = static_cast<unsigned char>(probe);
        R_AddBModelSurfacesCamera(&brush.info, model, cmd->drawSurfs, cmd->lastDrawSurfs, probe, mask,
                                  R_SceneEntHasSunShadow(cmd, cmd->sceneEntStart + i));
    }
    return R_FinishWorkerBatch(batch, 0);
}

struct XModelRigidCullInfoContext;
void R_AddDObjSurfacesCamera(GfxSceneEntity *__restrict sceneEnt, unsigned int lightingHandle,
                             unsigned int primaryLightIndex, GfxDrawSurf **drawSurfs, GfxDrawSurf **lastDrawSurfs,
                             unsigned int visLightsMask, bool isExtraCamera, bool isVisibleForSunShadow,
                             const GfxViewParms *viewParms, XModelRigidCullInfoContext *context,
                             bool sonarUseThermalMaterial);
void R_AddXModelSurfacesCamera(XModelDrawInfo *__restrict info, const XModel *__restrict model, vec3_t &origin,
                               unsigned int gfxEntIndex, unsigned int lightingHandle, unsigned int primaryLightIndex,
                               int depthHack, GfxDrawSurf **drawSurfs, GfxDrawSurf **lastDrawSurfs,
                               unsigned int reflectionProbeIndex, unsigned int constantSetIndex,
                               unsigned int visLightsMask, bool isVisibleForSunShadow);
extern void *store_142C402E0;  // The sky box model, registered from GfxWorld::skyBoxModel at 140739952.

// 1406F8BD0  CoDMPServer_PC 00A0D230, R_AddSceneEntSurfs_SceneDObjs (00A04DC0) inlined
int r_sceneents_dobjCallback(jqBatch *batch)
{
    AddSceneEntSurfsCmd *cmd = R_WorkerInput<AddSceneEntSurfsCmd>(batch);
    GfxSceneEntity *sceneEnts = static_cast<GfxSceneEntity *>(cmd->sceneEnts);
    const vec4_t *planes = cmd->dynamicSpotLightPlanes;
    for (unsigned int i = 0; i < cmd->sceneEntCount; ++i) {
        unsigned int index = cmd->sceneEntStart + i;
        GfxSceneEntity &ent = sceneEnts[index];
        if (!(cmd->sceneEntVisData[index] & 1)) {
            *ent.info.cachedLightingHandle = 0;
            continue;
        }
        GfxLightingInfo lighting;
        if (!R_AllocModelLighting(ent.lightingOrigin, ent.lightingOriginToleranceSq, ent.useHeroLighting != 0,
                                  ent.info.cachedLightingHandle, &lighting)) {
            cmd->sceneEntVisData[cmd->sceneEntStart + i] = 0;
            continue;
        }
        unsigned int mask = R_GetLightingMask_Box(cmd->visibleLights, cmd->visibleLightCount, planes,
                                                  ent.cull.mins, ent.cull.maxs);
        ent.reflectionProbeIndex = lighting.reflectionProbeIndex;
        ent.primaryLightIndex = lighting.primaryLightIndex;
        // LTCG drops isExtraCamera, viewParms and cullInfoContext at this call.
        R_AddDObjSurfacesCamera(&ent, lighting.lightingHandle, lighting.primaryLightIndex, cmd->drawSurfs,
                                 cmd->lastDrawSurfs, mask, false, R_SceneEntHasSunShadow(cmd, cmd->sceneEntStart + i),
                                 nullptr, nullptr, cmd->sonarUseThermalMaterial);
    }
    return R_FinishWorkerBatch(batch, 0);
}

// 1406F8D90  CoDMPServer_PC 00A04FF0
void R_AddSceneEntSurfs_SceneModels(AddSceneEntSurfsCmd *cmd)
{
    const void *skyBoxModel = store_142C402E0;
    GfxSceneModel *sceneEnts = static_cast<GfxSceneModel *>(cmd->sceneEnts);
    const vec4_t *planes = cmd->dynamicSpotLightPlanes;
    for (unsigned int i = 0; i < cmd->sceneEntCount; ++i) {
        unsigned int index = cmd->sceneEntStart + i;
        GfxSceneModel &ent = sceneEnts[index];
        if (!(cmd->sceneEntVisData[index] & 1)) {
            *ent.cachedLightingHandle = 0;
            continue;
        }
        GfxLightingInfo lighting;
        if (!R_AllocModelLighting(ent.lightingOrigin, ent.lightingOriginToleranceSq, ent.useHeroLighting != 0,
                                  ent.cachedLightingHandle, &lighting)) {
            cmd->sceneEntVisData[cmd->sceneEntStart + i] = 0;
            continue;
        }
        vec3_t origin;
        memcpy(origin.v, ent.placement.base.origin, sizeof(origin));
        const XModel *model = ent.model;
        unsigned int mask = 0;
        if (model != skyBoxModel)
            mask = R_GetLightingMask_Sphere(cmd->visibleLights, cmd->visibleLightCount, planes, origin, ent.radius);
        ent.reflectionProbeIndex = lighting.reflectionProbeIndex;
        ent.primaryLightIndex = lighting.primaryLightIndex;
        // Store no longer uses the origin or depthHack arguments in the camera submission.
        R_AddXModelSurfacesCamera(&ent.info, model, origin, ent.gfxEntIndex, lighting.lightingHandle,
                                   lighting.primaryLightIndex, 0, cmd->drawSurfs, cmd->lastDrawSurfs,
                                   lighting.reflectionProbeIndex, ent.modelShaderConstantSetIndex, mask,
                                   R_SceneEntHasSunShadow(cmd, cmd->sceneEntStart + i));
    }
}

void R_AddSceneEntSurfs_SceneDynEnts(AddSceneEntSurfsCmd *cmd);

// 1406F8F30  CoDMPServer_PC 00A0D280
int r_sceneents_modelCallback(jqBatch *batch)
{
    R_AddSceneEntSurfs_SceneModels(R_WorkerInput<AddSceneEntSurfsCmd>(batch));
    return R_FinishWorkerBatch(batch, 0);
}

// 1406F92D0  CoDMPServer_PC 00A0D2D0
int r_sceneents_dynentCallback(jqBatch *batch)
{
    R_AddSceneEntSurfs_SceneDynEnts(R_WorkerInput<AddSceneEntSurfsCmd>(batch));
    return R_FinishWorkerBatch(batch, 0);
}

// 1406F9320  CoDMPServer_PC 00A0D320
int r_sceneents_brushCallback(jqBatch *batch)
{
    return R_AddWorkerBrushSurfs<GfxSceneBrush>(batch);
}

// 1406F9460  CoDMPServer_PC 00A0D370
int r_sceneents_glassbrushCallback(jqBatch *batch)
{
    return R_AddWorkerBrushSurfs<GfxSceneGlassBrush>(batch);
}

// The endpoints and the interior loop use different addition orders in Store.
static float R_PortalDepth(const vec3_t &v, bool endpoint)
{
    const float *p = dpvsGlob.nearPlane.coeffs;
    float xy = p[1] * v.y + p[0] * v.x;
    return endpoint ? (xy + p[2] * v.z) + p[3] : xy + (p[2] * v.z + p[3]);
}

// 1406FCB10  CoDMPServer_PC 00A09470
void R_EnqueuePortal(GfxPortal *portal)
{
    if (dpvsGlob.queuedCount >= 256)
        Com_Error(ERR_DROP, "More than %i queued portals", 256);
    portal->writable.isQueued = true;
    const vec3_t *vertices = portal->vertices;
    int last = portal->vertexCount - 1;
    float firstDist = R_PortalDepth(vertices[0], true);
    float lastDist = R_PortalDepth(vertices[last], true);
    bool forward = firstDist > lastDist;
    float dist = forward ? firstDist : lastDist;
    for (int i = 1; i < last; ++i) {
        float next = R_PortalDepth(vertices[forward ? i : last - i], false);
        if (dist > next)
            break;
        dist = next;
    }

    PortalHeapNode *queue = dpvsGlob.portalQueue;
    int slot = dpvsGlob.queuedCount;
    while (slot > 0) {
        int parent = (slot - 1) / 2;
        if (dist >= queue[parent].dist)
            break;
        queue[slot] = queue[parent];
        slot = parent;
    }
    queue[slot].portal = portal;
    queue[slot].dist = dist;
    ++dpvsGlob.queuedCount;
}

// 1406FCD00  CoDMPServer_PC 00A095F0
GfxPortal *R_NextQueuedPortal()
{
    PortalHeapNode *queue = dpvsGlob.portalQueue;
    GfxPortal *portal = queue[0].portal;
    portal->writable.isQueued = false;
    int last = --dpvsGlob.queuedCount;
    int slot = 0;
    for (int child = 1; child <= last; child = 2 * slot + 1) {
        if (child < last && queue[child].dist > queue[child + 1].dist)
            ++child;
        if (queue[child].dist >= queue[last].dist)
            break;
        queue[slot] = queue[child];
        slot = child;
    }
    queue[slot] = queue[last];
    return portal;
}

unsigned int Com_ConvexHull(vec2_t *points, unsigned int count, vec2_t *hull);

// 1406FCDF0  CoDMPServer_PC 00A096C0
void R_AddVertToPortalHullPoints(GfxPortal *portal, const vec3_t &vert)
{
    GfxPortalWritable &state = portal->writable;
    if (!state.hullPoints) {
        GfxHullPointsPool *pool = dpvsGlob.nextFreeHullPoints;
        if (!pool)
            Com_Error(ERR_DROP, "more than %i queued portals", 256);
        dpvsGlob.nextFreeHullPoints = pool->nextFree;
        state.hullPoints = pool->points;
        state.hullPointCount = 0;
    } else if (state.hullPointCount == 64) {
        vec2_t hull[64];
        int count = static_cast<int>(Com_ConvexHull(state.hullPoints, 64, hull));
        if (count >= 64)
            Com_Error(ERR_DROP, "More than %i points on a clipped portal's convex hull\n", 64);
        state.hullPointCount = static_cast<unsigned char>(count);
        memcpy(state.hullPoints, hull, state.hullPointCount * sizeof(vec2_t));
    }
    for (int i = 0; i < 2; ++i) {
        const vec3_t &axis = portal->hullAxis[i];
        state.hullPoints[state.hullPointCount].v[i] = axis.y * vert.y + axis.x * vert.x + axis.z * vert.z;
    }
    ++state.hullPointCount;
}

// 1406FCF20  Store combines the ancestor and facing checks in the server's
// R_GetFurtherCellList_r (00A09A60) with R_PortalBehindAnyPlane (00A04240).
bool Store_ShouldSkipPortal(const GfxPortal *portal, const DpvsPlane *planes, unsigned int count)
{
    if (portal->writable.isAncestor)
        return true;
    const vec4_t &view = dpvsGlob.viewOrg;
    const float *p = portal->plane.coeffs;
    if ((view.w * p[3] + view.z * p[2]) + (view.y * p[1] + view.x * p[0]) > 0.125f)
        return true;
    for (unsigned int i = 0; i < count; ++i) {
        const float *plane = planes[i].coeffs;
        bool inFront = false;
        for (unsigned int j = 0; j < portal->vertexCount; ++j) {
            const vec3_t &v = portal->vertices[j];
            float xy = plane[1] * v.y + plane[0] * v.x;
            if (xy + (plane[2] * v.z + plane[3]) > 0.0f) {
                inFront = true;
                break;
            }
        }
        if (!inFront)
            return true;
    }
    return false;
}

// 1406F8320  CoDMPServer_PC 00A042C0
const vec3_t *R_ChopPortalWinding(const vec3_t *vertsIn, int *vertCount, const DpvsPlane *plane, vec3_t *vertsOut)
{
    enum Side : unsigned char { FRONT, BACK, ON };
    Side sideForVert[129];
    float distForVert[129];
    int front = 0;
    int back = 0;
    int count = *vertCount;
    for (int i = 0; i < count; ++i) {
        const vec3_t &v = vertsIn[i];
        const float *p = plane->coeffs;
        // Offset the plane before applying the tolerance on either side.
        float dist = (p[0] * v.x + p[1] * v.y) + (p[2] * v.z + p[3]) - 0.001f;
        distForVert[i] = dist;
        if (!(dist >= -0.001f)) {
            sideForVert[i] = BACK;
            ++back;
        } else if (dist > 0.001f) {
            sideForVert[i] = FRONT;
            ++front;
        } else {
            sideForVert[i] = ON;
        }
    }
    if (!front) {
        *vertCount = 0;
        return nullptr;
    }
    if (!back)
        return vertsIn;

    sideForVert[count] = sideForVert[0];
    distForVert[count] = distForVert[0];
    int newVertCount = 0;
    // B1202: the output limit is tested once per edge, before either emission.
    for (int i = 0; i < count && newVertCount < 128; ++i) {
        const vec3_t &v = vertsIn[i];
        Side side = sideForVert[i];
        if (side != BACK)
            vertsOut[newVertCount++] = v;
        if (side == ON || sideForVert[i + 1] == ON || side == sideForVert[i + 1])
            continue;
        float fraction = distForVert[i] / (distForVert[i] - distForVert[i + 1]);
        const vec3_t &next = vertsIn[(i + 1) % count];
        vec3_t &intersection = vertsOut[newVertCount++];
        for (int j = 0; j < 3; ++j)
            intersection.v[j] = (next.v[j] - v.v[j]) * fraction + v.v[j];
    }
    *vertCount = newVertCount;
    return vertsOut;
}

// CoDMPServer_PC 00A097D0, inlined into all three Store walks.
static int R_ChopPortal(const GfxPortal *portal, const DpvsPlane *parentPlane, const DpvsPlane *planes,
                        int planeCount, vec3_t (*v)[128], const vec3_t **finalVerts)
{
    // Each clip either keeps the current pointer or writes into the other buffer.
    int n = portal->vertexCount;
    const vec3_t *verts = R_ChopPortalWinding(portal->vertices, &n, parentPlane, v[0]);
    if (n && dpvsGlob.farPlaneEnabled)
        verts = R_ChopPortalWinding(verts, &n, &dpvsGlob.farPlane, v[verts == v[0]]);
    for (int k = 0; n && k < planeCount; ++k)
        verts = R_ChopPortalWinding(verts, &n, &planes[k], v[verts == v[0]]);
    *finalVerts = verts;
    return n;
}

// 1406FD010  CoDMPServer_PC 00A09A60
int R_GetFurtherCellList_r(const GfxCell *cell, const DpvsPlane *parentPlane, const DpvsPlane *planes,
                           int planeCount, vec3_t (*v)[128], const GfxCell **list, int count)
{
    for (int i = 0; i < cell->portalCount; ++i) {
        const GfxPortal *portal = &cell->portals[i];
        int j = 0;
        while (j < count && list[j] != portal->cell)
            ++j;
        if (j < count || Store_ShouldSkipPortal(portal, planes, planeCount))
            continue;

        const vec3_t *verts;
        if (R_ChopPortal(portal, parentPlane, planes, planeCount, v, &verts)) {
            list[count++] = portal->cell;
            count = R_GetFurtherCellList_r(portal->cell, parentPlane, planes, planeCount, v, list, count);
        }
    }
    return count;
}

T6_STATIC T6_THREAD unsigned int g_viewIndex T6_AT("", "g_viewIndex");

// The same worker submission routine already identified at the UI refresh call site.
extern "C" void Store_UI_NotifyFlag(const void *worker, unsigned char *data);
extern const jqWorkerCmd store_r_dpvs_staticCmd;
extern const jqWorkerCmd store_r_dpvs_sceneentCmd;
extern const jqWorkerCmd store_r_dpvs_dynmodelCmd;
extern const jqWorkerCmd store_r_dpvs_dynbrushCmd;

// 1406FC8D0  CoDMPServer_PC 00A09390, with R_CacheCell, R_AddCellSurfacesInFrustumDelayed
// and R_AddDpvsDynamicBatch inlined.
void R_AddCellSurfaces(int cellIndex, const DpvsPlane *planes, int planeCount, int frustumPlaneCount,
                       DpvsDynamicCellCmd *dpvsDynamicBatch)
{
    if (dpvsGlob.cacheCells) {
        // B1203: further visits are dropped silently once the cache is full.
        if (dpvsGlob.numCachedCells >= 512)
            return;
        DpvsCachedCell &cachedCell = dpvsGlob.cachedCells[dpvsGlob.numCachedCells++];
        int planeIndex = frustumPlaneCount ? 0 : static_cast<int>(planes - dpvsGlob.childPlanes);
        if (!frustumPlaneCount) {
            int end = planeIndex + planeCount;
            int old = static_cast<int>(dpvsGlob.numCachedPlanes);
            dpvsGlob.numCachedPlanes = static_cast<unsigned short>(end >= old ? end : old);
        }
        cachedCell.cellIndex = cellIndex;
        cachedCell.planeIndex = planeIndex;
        cachedCell.planeCount = planeCount;
        cachedCell.frustumPlaneCount = frustumPlaneCount;
        return;
    }

    const GfxCell *cell = &store_world->cells[cellIndex];
    DpvsCellCmd staticCmd;
    staticCmd.type = 0;
    staticCmd.viewIndex = static_cast<unsigned char>(g_viewIndex);
    staticCmd.planeCount = static_cast<unsigned char>(planeCount);
    staticCmd.frustumPlaneCount = static_cast<unsigned char>(frustumPlaneCount);
    staticCmd.planes = planes;
    staticCmd.cell = cell;
    Store_UI_NotifyFlag(&store_r_dpvs_staticCmd, reinterpret_cast<unsigned char *>(&staticCmd));

    int index = static_cast<int>(cell - store_world->cells);
    DpvsDynamicCellCmd_Individual &item = dpvsDynamicBatch->batches[dpvsDynamicBatch->numBatches++];
    item.planes = planes;
    item.cellIndex = index;
    item.viewIndex = static_cast<unsigned short>(g_viewIndex);
    item.planeCount = static_cast<unsigned char>(planeCount);
    item.frustumPlaneCount = static_cast<unsigned char>(frustumPlaneCount);

    DpvsCellCmd cmd;
    cmd.type = 0;
    cmd.viewIndex = static_cast<unsigned char>(g_viewIndex);
    cmd.planeCount = static_cast<unsigned char>(planeCount);
    cmd.frustumPlaneCount = static_cast<unsigned char>(frustumPlaneCount);
    cmd.planes = planes;
    cmd.cellIndex = static_cast<unsigned short>(index);
    cmd.cachedCellIndex = 0;
    cmd.cachedCellCount = 0;
    Store_UI_NotifyFlag(&store_r_dpvs_sceneentCmd, reinterpret_cast<unsigned char *>(&cmd));
    if (dpvsDynamicBatch->numBatches == 6) {
        Store_UI_NotifyFlag(&store_r_dpvs_dynmodelCmd, reinterpret_cast<unsigned char *>(dpvsDynamicBatch));
        Store_UI_NotifyFlag(&store_r_dpvs_dynbrushCmd, reinterpret_cast<unsigned char *>(dpvsDynamicBatch));
        dpvsDynamicBatch->numBatches = 0;
    }
}

// 1406FD230  CoDMPServer_PC 00A09C80. SP passes a null dynamic batch to R_AddCellSurfaces.
void R_VisitAllFurtherCells(const GfxCell *cell, const DpvsPlane *parentPlane, const DpvsPlane *planes,
                            int planeCount, int frustumPlaneCount, DpvsDynamicCellCmd *dpvsDynamicBatch)
{
    const GfxCell *cellList[256];
    vec3_t v[2][128];
    int cellCount = R_GetFurtherCellList_r(cell, parentPlane, planes, planeCount, v, cellList, 0);
#ifdef T6_STORE_SP
    dpvsDynamicBatch = nullptr;
#endif
    for (int i = 0; i < cellCount; ++i) {
        unsigned int index = static_cast<unsigned int>(cellList[i] - store_world->cells);
        if (!dpvsGlob.cellForceInvisible[index]) {
            R_AddCellSurfaces(index, planes, planeCount, frustumPlaneCount, dpvsDynamicBatch);
            dpvsGlob.cellVisible[index] = !dpvsGlob.cellForceInvisible[index];
        }
    }
}

// CoDMPServer_PC 00A09E40, inlined in both walks.
static void R_SetAncestorListStatus(GfxPortal *portal, bool isAncestor)
{
    for (; portal; portal = portal->writable.queuedParent)
        portal->writable.isAncestor = isAncestor;
}

// Both walks accumulate clipped vertices even if the portal is already queued.
// With no parent plane the shadow walk uses the original winding.
static void R_QueuePortalWinding(GfxPortal *portal, GfxPortal *parentPortal, const DpvsPlane *parentPlane,
                                 const DpvsPlane *planes, int planeCount, unsigned int recursionDepth)
{
    vec3_t v[2][128];
    const vec3_t *verts = portal->vertices;
    int n = portal->vertexCount;
    if (parentPlane) {
        n = R_ChopPortal(portal, parentPlane, planes, planeCount, v, &verts);
        if (!n)
            return;
    }
    for (int i = 0; i < n; ++i)
        R_AddVertToPortalHullPoints(portal, verts[i]);

    GfxPortalWritable &state = portal->writable;
    if (!state.isQueued) {
        state.recursionDepth = static_cast<unsigned char>(recursionDepth);
        state.queuedParent = parentPortal;
        R_EnqueuePortal(portal);
    } else {
        if (state.recursionDepth >= static_cast<int>(recursionDepth))
            state.recursionDepth = static_cast<unsigned char>(recursionDepth);
        if (state.queuedParent != parentPortal)
            state.queuedParent = nullptr;
    }
}

// The eye is in the portal plane's tolerance band. Drop the dominant axis,
// preserving the winding's orientation, and test the eye against every edge.
static bool R_EyeInsidePortal(const GfxPortal *portal)
{
    const float *p = portal->plane.coeffs;
    float x = p[0] * p[0];
    float y = p[1] * p[1];
    float z = p[2] * p[2];
    int axis = z >= x && z >= y ? 2 : y >= x && y >= z ? 1 : 0;
    int u = (axis + (p[axis] > 0.0f ? 1 : 2)) % 3;
    int v = 3 - axis - u;
    const vec4_t &view = dpvsGlob.viewOrg;
    for (int i = 0; i < portal->vertexCount; ++i) {
        const float *curr = portal->vertices[i].v;
        const float *prev = portal->vertices[i ? i - 1 : portal->vertexCount - 1].v;
        float side = (curr[v] - prev[v]) * (view.v[u] - prev[u]) + (prev[u] - curr[u]) * (view.v[v] - prev[v]);
        if (!(side >= 0.0f))
            return false;
    }
    return true;
}

// 1406FD360  CoDMPServer_PC 00A09E90
int R_VisitPortalsForCell(const GfxCell *cell, GfxPortal *parentPortal, const DpvsPlane *parentPlane,
                          DpvsPlane *planes, unsigned int maxPlaneCount, unsigned int planeCount, int frustumPlaneCount,
                          unsigned int recursionDepth, DpvsClipChildren clipChildren, DpvsDynamicCellCmd *dpvsDynamicBatch)
{
#ifdef T6_STORE_SP
    dpvsDynamicBatch = nullptr;
#endif
    unsigned int index = static_cast<unsigned int>(cell - store_world->cells);
    if (!dpvsGlob.cellForceInvisible[index]) {
        R_AddCellSurfaces(index, planes, planeCount, frustumPlaneCount, dpvsDynamicBatch);
        dpvsGlob.cellVisible[index] = !dpvsGlob.cellForceInvisible[index];
    }
    R_SetAncestorListStatus(parentPortal, true);
    int planesUsed = planeCount;
    if (clipChildren == DPVS_DONT_CLIP_CHILDREN) {
        R_VisitAllFurtherCells(cell, parentPlane, planes, planeCount, frustumPlaneCount, dpvsDynamicBatch);
    } else {
        for (int i = 0; i < cell->portalCount; ++i) {
            GfxPortal *portal = &cell->portals[i];
            if (Store_ShouldSkipPortal(portal, planes, planeCount))
                continue;
            if (dpvsGlob.numOccluders && TestOccluders(portal->bounds, dpvsGlob.numOccluders, dpvsGlob.occluderPlanes))
                continue;
            const float *p = portal->plane.coeffs;
            const vec4_t &view = dpvsGlob.viewOrg;
            float dist = (view.w * p[3] + p[2] * view.z) + (p[0] * view.x + p[1] * view.y);
            if (dist > -0.125f) {
                if (!R_EyeInsidePortal(portal))
                    continue;
                portal->writable.queuedParent = nullptr;
                if (planeCount < maxPlaneCount) {
                    planes[planeCount++] = *parentPlane;
                    int used = R_VisitPortalsForCell(portal->cell, portal, &portal->plane, planes, maxPlaneCount,
                                                     planeCount, frustumPlaneCount, portal->writable.recursionDepth + 1,
                                                     clipChildren, dpvsDynamicBatch);
                    if (used > planesUsed)
                        planesUsed = used;
                }
            } else {
                R_QueuePortalWinding(portal, parentPortal, parentPlane, planes, planeCount, recursionDepth);
            }
        }
    }
    R_SetAncestorListStatus(parentPortal, false);
    return planesUsed;
}

// 1406FE160  CoDMPServer_PC 00A0A930
void R_VisitPortalsForCellNoFrustum(const GfxCell *cell, GfxPortal *parentPortal, const DpvsPlane *parentPlane,
                                    const DpvsPlane *planes, int planeCount, unsigned int recursionDepth)
{
    unsigned int index = static_cast<unsigned int>(cell - store_world->cells);
    dpvsGlob.cellCasterBitsForCell[index >> 5] |= 1u << (index & 31);
    R_SetAncestorListStatus(parentPortal, true);
    for (int i = 0; i < cell->portalCount; ++i) {
        GfxPortal *portal = &cell->portals[i];
        if (!Store_ShouldSkipPortal(portal, planes, planeCount))
            R_QueuePortalWinding(portal, parentPortal, parentPlane, planes, planeCount, recursionDepth);
    }
    R_SetAncestorListStatus(parentPortal, false);
}

static void R_SetDpvsPlaneSides(DpvsPlane *plane)
{
    for (int i = 0; i < 3; ++i) {
        int bits;
        memcpy(&bits, &plane->coeffs[i], sizeof(bits));
        plane->side[i] = (bits > 0 ? 12 : 0) + 4 * i;
    }
}

// 1406F6D60  CoDMPServer_PC 00A02950
void R_FrustumClipPlanes(const GfxMatrix *viewProjMtx, const vec4_t *sidePlanes, int sidePlaneCount,
                         DpvsPlane *frustumPlanes)
{
    for (int i = 0; i < sidePlaneCount; ++i) {
        const float *p = sidePlanes[i].v;
        float *out = frustumPlanes[i].coeffs;
        for (int j = 0; j < 4; ++j) {
            const float *row = viewProjMtx->m[j];
            out[j] = (p[1] * row[1] + p[0] * row[0]) + (p[2] * row[2] + p[3] * row[3]);
        }
        // B1225: no zero-length guard before normalizing the plane.
        float inv = 1.0f / __builtin_sqrtf(out[1] * out[1] + out[0] * out[0] + out[2] * out[2]);
        for (int j = 0; j < 4; ++j)
            out[j] *= inv;
        R_SetDpvsPlaneSides(frustumPlanes + i);
    }
}

// 1406F6F70  CoDMPServer_PC 00A02D30
void R_ProjectPortal(int vertexCount, const vec3_t *winding, vec2_t &mins, vec2_t &maxs, DpvsClipChildren *clipChildren)
{
    mins.x = mins.y = 1.0f;
    maxs.x = maxs.y = -1.0f;
    vec2_t screenSpaceWinding[130];
    for (int i = 0; i < vertexCount; ++i) {
        const vec3_t &v = winding[i];
        const auto &m = dpvsGlob.viewProjMtx->m;
        auto project = [&](int k) {
            return (v.x * m[0][k] + v.y * m[1][k]) + (v.z * m[2][k] + m[3][k]);
        };
        float w = project(3);
        if (!(w >= 0.125f)) {
            mins.x = mins.y = -1.0f;
            maxs.x = maxs.y = 1.0f;
            *clipChildren = DPVS_CLIP_CHILDREN;
            return;
        }
        float invW = 1.0f / w;
        float x = project(0) * invW;
        float y = project(1) * invW;
        screenSpaceWinding[i].x = x;
        screenSpaceWinding[i].y = y;
        if (!(x >= mins.x))
            mins.x = x;
        if (x > maxs.x)
            maxs.x = x;
        if (!(y >= mins.y))
            mins.y = y;
        if (!(maxs.y >= y))
            maxs.y = y;
    }

    const float portalMinClipArea = 0.02f;
    *clipChildren = DPVS_DONT_CLIP_CHILDREN;
    if (vertexCount <= 0 || !((maxs.x - mins.x) * (maxs.y - mins.y) * 0.25f >= portalMinClipArea))
        return;
    screenSpaceWinding[vertexCount] = screenSpaceWinding[0];
    screenSpaceWinding[vertexCount + 1] = screenSpaceWinding[1];
    float area = 0;
    for (int i = 1; i <= vertexCount; ++i)
        area += screenSpaceWinding[i].x * (screenSpaceWinding[i + 1].y - screenSpaceWinding[i - 1].y);
    if (area * 0.125f >= portalMinClipArea)
        *clipChildren = DPVS_CLIP_CHILDREN;
}

static vec3_t R_SideNormal(const vec3_t &a, const vec3_t &b)
{
    vec3_t n;
    n.x = a.y * b.z - a.z * b.y;
    n.y = a.z * b.x - a.x * b.z;
    n.z = a.x * b.y - a.y * b.x;
    float len = __builtin_sqrtf(n.y * n.y + n.x * n.x + n.z * n.z);
    float inv = 1.0f / (len > 0.0f ? len : 1.0f);
    n.x *= inv;
    n.y *= inv;
    n.z *= inv;
    return n;
}

// 1406F61D0  CoDMPServer_PC 00A01CF0
void R_GetSidePlaneNormals(const vec3_t *winding, unsigned int vertexCount, vec3_t *normals)
{
    if (!vertexCount)
        return;
    vec3_t view;
    memcpy(&view, dpvsGlob.viewOrg.v, sizeof(view));
    if (dpvsGlob.viewOrgIsDir) {
        unsigned int previous = vertexCount - 1;
        for (unsigned int i = 0; i < vertexCount; ++i) {
            vec3_t edge;
            for (int j = 0; j < 3; ++j)
                edge[j] = winding[i][j] - winding[previous][j];
            normals[previous] = R_SideNormal(view, edge);
            previous = i;
        }
    } else {
        vec3_t delta[129];
        for (unsigned int i = 0; i < vertexCount; ++i) {
            for (int j = 0; j < 3; ++j)
                delta[i][j] = winding[i][j] - view[j];
        }
        delta[vertexCount] = delta[0];
        for (unsigned int i = 0; i < vertexCount; ++i)
            normals[i] = R_SideNormal(delta[i + 1], delta[i]);
    }
}

enum DpvsForceBevels {
    DPVS_DONT_FORCE_BEVELS,
    DPVS_FORCE_BEVELS
};

// CoDMPServer_PC 00A031F0, inlined into R_AddBevelPlanes.
static vec3_t R_UnprojectPoint(float x, float y)
{
    const auto &m = dpvsGlob.invViewProjMtx->m;
    auto component = [&](int k) { return (x * m[0][k] + y * m[1][k]) + (m[2][k] + m[3][k]); };
    float invW = 1.0f / component(3);
    vec3_t point;
    for (int j = 0; j < 3; ++j)
        point[j] = component(j) * invW;
    return point;
}

// 1406F7260  CoDMPServer_PC 00A032D0
unsigned int R_AddBevelPlanes(DpvsPlane *planes, unsigned int vertexCount, const vec3_t *windingNormals,
                              const vec2_t &mins, const vec2_t &maxs, DpvsForceBevels forceBevels)
{
    vec3_t bevelVerts[4] = {R_UnprojectPoint(mins.x, maxs.y), R_UnprojectPoint(mins.x, mins.y),
                            R_UnprojectPoint(maxs.x, mins.y), R_UnprojectPoint(maxs.x, maxs.y)};
    vec3_t bevelNormals[4];
    R_GetSidePlaneNormals(bevelVerts, 4, bevelNormals);
    unsigned int count = 0;
    for (int i = 0; i < 4; ++i) {
        DpvsPlane &plane = planes[count];
        const vec3_t &n = bevelNormals[i];
        // Store writes the normal before testing for a redundant bevel.
        memcpy(plane.coeffs, &n, sizeof(n));
        if (!forceBevels) {
            unsigned int j;
            for (j = 0; j < vertexCount; ++j) {
                const vec3_t &other = windingNormals[j];
                if (n.y * other.y + n.x * other.x + n.z * other.z > 0.7f)
                    break;
            }
            if (j < vertexCount)
                continue;
        }
        const vec3_t &v = bevelVerts[i];
        plane.coeffs[3] = 0.001f - (n.x * v.x + n.y * v.y + n.z * v.z);
        R_SetDpvsPlaneSides(&plane);
        ++count;
    }
    return count;
}

// CoDMPServer_PC 00A02600, inlined into R_PortalClipPlanes. A convex winding
// lets the search stop when depth increases along the chosen edge sequence.
static float R_NearestPointOnWinding(unsigned int vertexCount, const vec3_t *winding)
{
    float depth = R_PortalDepth(winding[0], false);
    float last = R_PortalDepth(winding[vertexCount - 1], false);
    bool reverse = depth >= last;
    if (reverse)
        depth = last;
    for (unsigned int i = 1; i + 1 < vertexCount; ++i) {
        float next = R_PortalDepth(winding[reverse ? vertexCount - i - 1 : i], false);
        if (!(depth >= next))
            break;
        depth = next;
    }
    return depth;
}

// 1406F7A50  CoDMPServer_PC 00A03760
unsigned int R_PortalClipPlanes(DpvsPlane *planes, unsigned int vertexCount, const vec3_t *winding,
                               DpvsClipChildren *clipChildren)
{
    vec3_t normals[128];
    R_GetSidePlaneNormals(winding, vertexCount, normals);
    vec2_t mins, maxs;
    R_ProjectPortal(vertexCount, winding, mins, maxs, clipChildren);
    // B1226: above ten edges Store falls back to the four screen-space bevels.
    DpvsForceBevels force = vertexCount > 10 ? DPVS_FORCE_BEVELS : DPVS_DONT_FORCE_BEVELS;
    unsigned int count = R_AddBevelPlanes(planes, vertexCount, normals, mins, maxs, force);
    if (!force) {
        for (unsigned int i = 0; i < vertexCount; ++i) {
            const vec3_t &n = normals[i];
            if (!(n.x * n.x + n.y * n.y + n.z * n.z > 0.0f))
                continue;
            const vec3_t &v = winding[i];
            DpvsPlane &plane = planes[count++];
            memcpy(plane.coeffs, &n, sizeof(n));
            plane.coeffs[3] = 0.001f - (n.x * v.x + n.y * v.y + n.z * v.z);
            R_SetDpvsPlaneSides(&plane);
        }
    }
    DpvsPlane &nearPlane = planes[count++];
    nearPlane = dpvsGlob.nearPlane;
    float depth = R_NearestPointOnWinding(vertexCount, winding);
    if (depth > 0.0f)
        nearPlane.coeffs[3] -= depth;
    if (dpvsGlob.farPlaneEnabled)
        planes[count++] = dpvsGlob.farPlane;
    return count;
}
#endif
