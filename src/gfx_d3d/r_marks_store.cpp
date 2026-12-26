// gfx_d3d/r_marks.cpp, Store builds
#define T6_SOURCE "gfx_d3d/r_marks.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"
#include "gfx_d3d/r_marks_store.h"
#include "gfx_d3d/r_model_skin_store.h"
#include "t6_static.h"

// CoDMPServer_PC 00A693D0, inlined by Store.
static bool R_Mark_MaterialAllowsMarks(const Material *material, const Material *mark)
{
    if (material->sortKey == 24 || (material->gameFlags & 4))
        return false;
    unsigned int required = mark->info.surfaceTypeBits;
    return (material->info.surfaceTypeBits & required) == required;
}

// 140741630  CoDMPServer_PC 00A69450
int R_AllowMarks(int surfIndex, void *markMaterialAsVoid)
{
    return R_Mark_MaterialAllowsMarks(store_world->dpvs.surfaces[surfIndex].material,
                                     static_cast<const Material *>(markMaterialAsVoid));
}

// 1404909E0  CoDMPServer_PC 00982F90, CoDMP_X360 82CB5D80.
// The constant-return body is shared with other Store predicates.
int R_AllowSmodelMarks(int)
{
    return 1;
}

static bool R_MarkBoundsOverlap(const vec3_t &mins, const vec3_t &maxs, const vec3_t &boxMins, const vec3_t &boxMaxs)
{
    for (int i = 0; i < 3; ++i) {
        if (!(boxMaxs[i] - mins[i] >= 0.0f) || !(maxs[i] - boxMins[i] >= 0.0f))
            return false;
    }
    return true;
}

static GfxAabbTree *R_MarkTreeChildren(GfxAabbTree *tree)
{
    return reinterpret_cast<GfxAabbTree *>(reinterpret_cast<unsigned char *>(tree) + tree->childrenOffset);
}

// 140741670  CoDMPServer_PC 00A69480. B1219: Store specializes the mark
// query for a fixed limit of 256 surfaces, ignoring the list size argument.
void R_AABBTreeBoxSurfaces_r(GfxAabbTree *tree, const vec3_t &mins, const vec3_t &maxs,
                              int (*allowSurf)(int, void *), void *callbackContext, StoreBspSurfNode **surfList,
                              unsigned int, unsigned int *surfCount)
{
    if (!R_MarkBoundsOverlap(mins, maxs, tree->mins, tree->maxs))
        return;
    if (tree->childCount) {
        GfxAabbTree *children = R_MarkTreeChildren(tree);
        for (unsigned int i = 0; i < tree->childCount; ++i)
            R_AABBTreeBoxSurfaces_r(children + i, mins, maxs, allowSurf, callbackContext, surfList, 256, surfCount);
        return;
    }

    const unsigned short *indices = store_world->dpvs.sortedSurfIndex;
    for (unsigned int i = 0; i < tree->surfaceCount && *surfCount < 256; ++i) {
        unsigned int index = indices[tree->startSurfIndex + i];
        if (!allowSurf(index, callbackContext))
            continue;
        StoreBspSurfNode *surface = &store_world->dpvs.surfaces[index];
        if (R_MarkBoundsOverlap(mins, maxs, reinterpret_cast<const vec3_t &>(surface->bounds[0]),
                                reinterpret_cast<const vec3_t &>(surface->bounds[1])))
            surfList[(*surfCount)++] = surface;
    }
}

// Inlined R_AddStaticModelToList (00A69AA0). A model can occur in multiple leaves.
static void R_AddStaticModelToList(unsigned short index, unsigned short *list, int *count)
{
    for (int i = 0; i < *count; ++i)
        if (list[i] == index)
            return;
    list[(*count)++] = index;
}

// 140741940  CoDMPServer_PC 00A69AD0. B1219: this path caps the result at 32 models.
void R_AABBTreeBoxStaticModels_r(GfxAabbTree *tree, const vec3_t &mins, const vec3_t &maxs, int (*)(int),
                                  unsigned short *smodelList, int, int *smodelCount)
{
    if (!R_MarkBoundsOverlap(mins, maxs, tree->mins, tree->maxs))
        return;
    if (tree->childCount) {
        GfxAabbTree *children = R_MarkTreeChildren(tree);
        for (unsigned int i = 0; i < tree->childCount; ++i)
            R_AABBTreeBoxStaticModels_r(children + i, mins, maxs, R_AllowSmodelMarks, smodelList, 32, smodelCount);
        return;
    }

    const GfxStaticModelInst *instances = store_world->dpvs.smodelInsts;
    for (unsigned int i = 0; i < tree->smodelIndexCount && *smodelCount < 32; ++i) {
        unsigned short index = tree->smodelIndexes[i];
        if (!R_AllowSmodelMarks(index))
            continue;
        const GfxStaticModelInst &instance = instances[index];
        if (R_MarkBoundsOverlap(mins, maxs, instance.mins, instance.maxs))
            R_AddStaticModelToList(index, smodelList, smodelCount);
    }
}

// Store specializes both frustum queries for a spotlight, with six planes,
// its shadow predicate and a 1024-element list. Keep the PDB argument slots
// because the output pointers still arrive in the original stack positions.
// B1217: additional shadow casters are silently omitted once the list fills.
static bool R_InLightFrustum(const vec3_t &mins, const vec3_t &maxs, const vec4_t *planes,
                             const vec3_t &boxMins, const vec3_t &boxMaxs)
{
    return R_MarkBoundsOverlap(mins, maxs, boxMins, boxMaxs) && BoxInPlanes(planes, 6, boxMins, boxMaxs);
}

// 140741C40  CoDMPServer_PC 00A69D60
void R_AABBTreeFrustumSurfaces_r(GfxAabbTree *tree, const vec3_t &mins, const vec3_t &maxs, const vec4_t *planes,
                                  unsigned int, int (*)(int), StoreBspSurfNode **surfList, int, int *surfCount)
{
    if (!R_InLightFrustum(mins, maxs, planes, tree->mins, tree->maxs))
        return;
    if (tree->childCount) {
        GfxAabbTree *children = R_MarkTreeChildren(tree);
        for (unsigned int i = 0; i < tree->childCount; ++i)
            R_AABBTreeFrustumSurfaces_r(children + i, mins, maxs, planes, 6, R_AllowBspSpotLightShadows,
                                         surfList, 1024, surfCount);
        return;
    }

    const unsigned short *indices = store_world->dpvs.sortedSurfIndex;
    for (unsigned int i = 0; i < tree->surfaceCount && *surfCount < 1024; ++i) {
        unsigned int index = indices[tree->startSurfIndex + i];
        if (!R_AllowBspSpotLightShadows(index))
            continue;
        StoreBspSurfNode *surface = &store_world->dpvs.surfaces[index];
        if (R_InLightFrustum(mins, maxs, planes, reinterpret_cast<const vec3_t &>(surface->bounds[0]),
                             reinterpret_cast<const vec3_t &>(surface->bounds[1])))
            surfList[(*surfCount)++] = surface;
    }
}

// 140741F60  CoDMPServer_PC 00A6A060
void R_AABBTreeFrustumStaticModels_r(GfxAabbTree *tree, const vec3_t &mins, const vec3_t &maxs, const vec4_t *planes,
                                      unsigned int, int (*)(int), unsigned short *smodelList, int, int *smodelCount)
{
    if (!R_InLightFrustum(mins, maxs, planes, tree->mins, tree->maxs))
        return;
    if (tree->childCount) {
        GfxAabbTree *children = R_MarkTreeChildren(tree);
        for (unsigned int i = 0; i < tree->childCount; ++i)
            R_AABBTreeFrustumStaticModels_r(children + i, mins, maxs, planes, 6, R_AllowStaticModelSpotLight,
                                             smodelList, 1024, smodelCount);
        return;
    }

    const GfxStaticModelInst *instances = store_world->dpvs.smodelInsts;
    for (unsigned int i = 0; i < tree->smodelIndexCount && *smodelCount < 1024; ++i) {
        unsigned short index = tree->smodelIndexes[i];
        if (!R_AllowStaticModelSpotLight(index))
            continue;
        const GfxStaticModelInst &instance = instances[index];
        if (!R_InLightFrustum(mins, maxs, planes, instance.mins, instance.maxs))
            continue;

        R_AddStaticModelToList(index, smodelList, smodelCount);
    }
}

// Internal nodes store a plane index biased past the cell leaves. The left
// child immediately follows the node and the right offset counts halfwords.
template <typename VisitCell>
static void R_VisitBoxCells(mnode_t *node, const vec3_t &mins, const vec3_t &maxs, unsigned char *cellBits,
                            const VisitCell &visit)
{
    int firstPlane = store_world->dpvsPlanes.cellCount + 1;
    while (node->cellIndex >= firstPlane) {
        const cplane_s *plane = &store_world->dpvsPlanes.planes[node->cellIndex - firstPlane];
        int side = BoxOnPlaneSide(mins, maxs, plane);
        if (side == 1) {
            ++node;
        } else {
            if (side != 2)
                R_VisitBoxCells(node + 1, mins, maxs, cellBits, visit);
            node = reinterpret_cast<mnode_t *>(reinterpret_cast<unsigned short *>(node) + node->rightChildOffset);
        }
    }
    if (!node->cellIndex)
        return;
    unsigned int index = node->cellIndex - 1;
    unsigned char mask = static_cast<unsigned char>(1u << (index & 7));
    if (!(cellBits[index >> 3] & mask)) {
        cellBits[index >> 3] |= mask;
        visit(store_world->cells[index].aabbTree);
    }
}

// 1407422C0  CoDMPServer_PC 00A6A3E0. Store specializes this call to
// R_MarkFragments_WorldBrushes' one-element predicate and surface list.
void R_BoxSurfaces_r(mnode_t *node, const vec3_t &mins, const vec3_t &maxs, int (**)(int, void *),
                      void *callbackContext, StoreBspSurfNode ***surfLists, unsigned int,
                      unsigned int *surfCounts, unsigned int, unsigned char *cellBits)
{
    T6_STATIC int (*allowSurf[1])(int, void *) T6_AT("R_MarkFragments_WorldBrushes", "allowSurf");
    R_VisitBoxCells(node, mins, maxs, cellBits, [&](GfxAabbTree *tree) {
        R_AABBTreeBoxSurfaces_r(tree, mins, maxs, allowSurf[0], callbackContext, surfLists[0], 256, surfCounts);
    });
}

// 140742440  CoDMPServer_PC 00A6A520
void R_BoxStaticModels_r(mnode_t *node, const vec3_t &mins, const vec3_t &maxs, int (*)(int),
                          unsigned short *smodelList, int, int *smodelCount, unsigned char *cellBits)
{
    R_VisitBoxCells(node, mins, maxs, cellBits, [&](GfxAabbTree *tree) {
        R_AABBTreeBoxStaticModels_r(tree, mins, maxs, R_AllowSmodelMarks, smodelList, 32, smodelCount);
    });
}

// 140742590  CoDMPServer_PC 00A6A610
void R_FrustumSurfaces_r(mnode_t *node, const vec3_t &mins, const vec3_t &maxs, const vec4_t *planes,
                          unsigned int, int (*)(int), StoreBspSurfNode **surfList, int, int *surfCount,
                          unsigned char *cellBits)
{
    R_VisitBoxCells(node, mins, maxs, cellBits, [&](GfxAabbTree *tree) {
        R_AABBTreeFrustumSurfaces_r(tree, mins, maxs, planes, 6, R_AllowBspSpotLightShadows, surfList, 1024, surfCount);
    });
}

// 1407426F0  CoDMPServer_PC 00A6A720
void R_FrustumStaticModels_r(mnode_t *node, const vec3_t &mins, const vec3_t &maxs, const vec4_t *planes,
                              unsigned int, int (*)(int), unsigned short *smodelList, int, int *smodelCount,
                              unsigned char *cellBits)
{
    R_VisitBoxCells(node, mins, maxs, cellBits, [&](GfxAabbTree *tree) {
        R_AABBTreeFrustumStaticModels_r(tree, mins, maxs, planes, 6, R_AllowStaticModelSpotLight, smodelList, 1024,
                                         smodelCount);
    });
}

template <typename Point>
static int R_ChopMarkPoints(int inPointCount, const Point *inPoints, Point *outPoints, const vec4_t &plane)
{
    enum { FRONT, BACK, ON };
    int counts[3] = {};
    int sides[15];
    float dists[15];
    for (int i = 0; i < inPointCount; ++i) {
        const vec3_t &v = inPoints[i].xyz;
        float d = plane.v[0] * v[0] + plane.v[1] * v[1] + plane.v[2] * v[2] - plane.v[3];
        dists[i] = d;
        sides[i] = d > 0.5f ? FRONT : d >= -0.5f ? ON : BACK;
        ++counts[sides[i]];
    }
    // B1220: polygons entirely within the epsilon band are discarded.
    if (!counts[FRONT])
        return 0;
    if (!counts[BACK]) {
        memcpy(outPoints, inPoints, inPointCount * sizeof(*outPoints));
        return inPointCount;
    }

    sides[inPointCount] = sides[0];
    dists[inPointCount] = dists[0];
    int outCount = 0;
    for (int i = 0; i < inPointCount; ++i) {
        const Point &a = inPoints[i];
        if (sides[i] != BACK)
            outPoints[outCount++] = a;
        if (sides[i] == ON || sides[i + 1] == ON || sides[i] == sides[i + 1])
            continue;

        const Point &b = inPoints[(i + 1) % inPointCount];
        Point &mid = outPoints[outCount++];
        float frac = dists[i] / (dists[i] - dists[i + 1]);
        for (int k = 0; k < 3; ++k) {
            mid.xyz[k] = a.xyz[k] + (b.xyz[k] - a.xyz[k]) * frac;
            mid.vertWeights[k] = a.vertWeights[k] + (b.vertWeights[k] - a.vertWeights[k]) * frac;
        }
    }
    return outCount;
}

// 140740C90  CoDMPServer_PC 00A68C60
int R_ChopPolyBehindPlane(int inPointCount, const FxModelMarkPoint *inPoints, FxModelMarkPoint *outPoints,
                          const vec4_t &plane)
{
    return R_ChopMarkPoints(inPointCount, inPoints, outPoints, plane);
}

// 140741160  CoDMPServer_PC 00A69010. Store specializes epsilon to 0.5.
int R_ChopWorldPolyBehindPlane(int inPointCount, const FxWorldMarkPoint *inPoints, FxWorldMarkPoint *outPoints,
                                const vec4_t &plane)
{
    return R_ChopMarkPoints(inPointCount, inPoints, outPoints, plane);
}

// 140742850  CoDMPServer_PC 00A6AE00
void R_GetMarkFragmentClipPlanes(const vec3_t &origin, const vec3_t *axis, float radius, MarkClipPlaneSet *set)
{
    for (int i = 0; i < 6; ++i) {
        vec4_t &p = set->planes[i];
        for (int j = 0; j < 3; ++j)
            p.v[j] = (i & 1) ? -axis[i / 2][j] : axis[i / 2][j];
        p.v[3] = p.v[1] * origin[1] + p.v[0] * origin[0] + p.v[2] * origin[2] - radius;
    }
    set->planeCount = 6;
}

// 140744A30  CoDMPServer_PC 00A6C290
void R_MarkFragments_Begin(MarkInfo *info, MarkFragmentsAgainstEnum markAgainst, const vec3_t &origin,
                            const vec3_t *axis, float radius, const vec3_t &viewOffset, Material *material)
{
    info->origin = origin;
    for (int i = 0; i < 3; ++i)
        info->axis[i] = axis[i];
    info->viewOffset = viewOffset;
    info->material = material;
    info->radius = radius;
    info->markHasLightmap = (material->gameFlags & 2) != 0;
    info->markHasReflection = (material->gameFlags & 16) != 0;
    info->markAgainst = markAgainst;
    for (int i = 0; i < 3; ++i) {
        float extent = (__builtin_fabsf(info->axis[1][i]) + __builtin_fabsf(info->axis[0][i]) +
                        __builtin_fabsf(info->axis[2][i])) * radius;
        info->mins[i] = info->origin[i] - extent;
        info->maxs[i] = info->origin[i] + extent;
    }
    R_GetMarkFragmentClipPlanes(info->origin, info->axis, radius, &info->clipPlanes);
    if (markAgainst == MARK_FRAGMENTS_AGAINST_BRUSHES) {
        info->sceneBModelCollidedCount = 0;
        return;
    }

    unsigned char cellBits[32];
    memset(cellBits, 0, store_world->cellBitsCount);
    int count = 0;
    R_BoxStaticModels_r(reinterpret_cast<mnode_t *>(store_world->dpvsPlanes.nodes), info->mins, info->maxs,
                        R_AllowSmodelMarks, info->smodelsCollided, 32, &count, cellBits);
    info->smodelCollidedCount = count;
    info->sceneDObjCollidedCount = 0;
    info->viewmodelDObjsCollidedCount = 0;
}
// 140742A20  CoDMP_X360 82CB7BB0. No normal output in the Store calls.
bool R_MarkFragment_IsTriangleRejected(const vec3_t &markDir, const vec3_t &p0, const vec3_t &p1, const vec3_t &p2)
{
    vec3_t a, b;
    for (int i = 0; i < 3; ++i) {
        a[i] = p0[i] - p1[i];
        b[i] = p2[i] - p1[i];
    }
    float x = b[2] * a[1] - b[1] * a[2];
    float y = b[0] * a[2] - b[2] * a[0];
    float z = b[1] * a[0] - b[0] * a[1];
    float dot = y * markDir[1] + x * markDir[0] + z * markDir[2];
    return !(dot >= 0.0f) || !(dot * dot >= (y * y + x * x + z * z) * 0.25f);
}

// 140743260  CoDMPServer_PC 00A6B840
void R_Mark_TransformClipPlanes(const MarkClipPlaneSet *src, vec3_t *matrix, MarkClipPlaneSet *dest)
{
    dest->planeCount = src->planeCount;
    for (int i = 0; i != src->planeCount; ++i) {
        const float *p = src->planes[i].v;
        float *out = dest->planes[i].v;
        for (int j = 0; j < 3; ++j)
            out[j] = p[1] * matrix[j][1] + p[0] * matrix[j][0] + p[2] * matrix[j][2];
        out[3] = p[3] - (p[1] * matrix[3][1] + p[0] * matrix[3][0] + p[2] * matrix[3][2]);
    }
}

static vec3_t R_UnpackMarkNormal(const unsigned char *data)
{
    unsigned int packed;
    memcpy(&packed, data, sizeof(packed));
    vec3_t normal;
    for (int i = 0; i < 3; ++i) {
        int bits = (packed >> (10 * i)) & 1023;
        normal[i] = float((bits ^ 512) - 512) * (1.0f / 511.0f);
    }
    return normal;
}

// 140745170 <1>, 140745920 <0>. CoDMPServer_PC 00A6C520 and 00A6CC00.
template <int transform>
int R_AddMarkFragment(FxModelMarkPoint clipPoints[][14], const MarkClipPlaneSet *clipPlanes,
                      const GfxMarkContext *markContext, int baseIndex, int maxTris, FxMarkTri *tris, int maxPoints,
                      const unsigned char **triNormals, const vec3_t *transformNormalMatrix, FxMarkPoint *points)
{
    int pingPong = 0;
    int count = 3;
    for (int i = 0; i < clipPlanes->planeCount; ++i) {
        count = R_ChopPolyBehindPlane(count, clipPoints[pingPong], clipPoints[pingPong ^ 1], clipPlanes->planes[i]);
        pingPong ^= 1;
        if (!count)
            return 0;
    }

    // B1221: Store checks index count against the remaining triangle count.
    if (count > maxPoints || 3 * (count - 2) > maxTris)
        return -1;

    vec3_t normal[3];
    for (int i = 0; i < 3; ++i) {
        vec3_t n = R_UnpackMarkNormal(triNormals[i]);
        if (transform) {
            for (int j = 0; j < 3; ++j)
                normal[i][j] = n[0] * transformNormalMatrix[0][j] + n[1] * transformNormalMatrix[1][j] +
                               n[2] * transformNormalMatrix[2][j];
        } else {
            normal[i] = n;
        }
    }
    for (int i = 0; i < count; ++i) {
        const FxModelMarkPoint &p = clipPoints[pingPong][i];
        points[i].xyz = p.xyz;
        points[i].lmapCoord = {};
        const vec3_t &w = p.vertWeights;
        for (int j = 0; j < 3; ++j)
            points[i].normal[j] = normal[0][j] * w[0] + normal[1][j] * w[1] + normal[2][j] * w[2];
    }
    for (int i = 2; i < count; ++i) {
        FxMarkTri &tri = tris[i - 2];
        tri.indices[0] = baseIndex + i - 1;
        tri.indices[1] = baseIndex + i;
        tri.indices[2] = baseIndex;
        tri.context = *markContext;
    }
    return count;
}

// 140744CA0 <1>, 140744FC0 <0>. CoDMPServer_PC 00A6D2D0 and 00A6D490.
// Both Store variants inline R_MarkFragment_DoTriangle.
template <int transform>
bool R_MarkModelCoreCallback(void *contextAsVoid, const unsigned char **triVerts0, const unsigned char **triVerts1)
{
    MarkModelCoreContext *ctx = static_cast<MarkModelCoreContext *>(contextAsVoid);
    FxModelMarkPoint clipPoints[2][14];
    for (int i = 0; i < 3; ++i) {
        vec3_t v;
        memcpy(&v, triVerts0[i], sizeof(v));
        FxModelMarkPoint &p = clipPoints[0][i];
        if (transform) {
            const vec3_t *m = ctx->transformMatrix;
            for (int j = 0; j < 3; ++j)
                p.xyz[j] = (m[0][j] * v[0] + m[1][j] * v[1]) + (m[2][j] * v[2] + m[3][j]);
        } else {
            p.xyz = v;
        }
        p.vertWeights = {};
        p.vertWeights[i] = 1.0f;
    }
    if (R_MarkFragment_IsTriangleRejected(ctx->markDir, clipPoints[0][0].xyz, clipPoints[0][1].xyz, clipPoints[0][2].xyz))
        return true;

    MarkInfo *info = ctx->markInfo;
    int count = R_AddMarkFragment<transform>(clipPoints, ctx->clipPlanes, ctx->markContext, info->usedPointCount,
                                            info->maxTris - info->usedTriCount, info->tris + info->usedTriCount,
                                            info->maxPoints - info->usedPointCount, triVerts1, ctx->transformNormalMatrix,
                                            info->points + info->usedPointCount);
    if (count == -1)
        return false;
    if (count) {
        info->usedPointCount += count;
        info->usedTriCount += count - 2;
    }
    return true;
}

template bool R_MarkModelCoreCallback<1>(void *, const unsigned char **, const unsigned char **);
template bool R_MarkModelCoreCallback<0>(void *, const unsigned char **, const unsigned char **);

extern "C" unsigned char *store_worldVertexData0; // 142C3EA10, GfxWorldDraw::vd0.data

// 140742B20  CoDMPServer_PC 00A6AFE0
bool R_MarkFragments_BrushSurface(MarkInfo *info, GfxMarkContext *context, const MarkClipPlaneSet *clipPlanes,
                                  const vec3_t &markDir, const StoreBspSurfNode *surface, bool *added)
{
    context->lmapIndex = surface->lightmapIndex;
    if (info->markHasLightmap != (context->lmapIndex != 31))
        return true;
    context->primaryLightIndex = surface->primaryLightIndex;
    context->reflectionProbeIndex = surface->reflectionProbeIndex;
    if (info->markHasReflection != (context->reflectionProbeIndex != 0))
        return true;

    const unsigned short *indices = g_worldDraw->indices + surface->tris.baseIndex;
    for (int triIndex = 0; triIndex < surface->tris.triCount; ++triIndex, indices += 3) {
        const auto *verts = reinterpret_cast<const StoreMarkWorldVertex *>(
            store_worldVertexData0 + surface->tris.vertexDataOffset0);
        if (R_MarkFragment_IsTriangleRejected(markDir, verts[indices[0]].xyz, verts[indices[1]].xyz, verts[indices[2]].xyz))
            continue;

        FxWorldMarkPoint clipPoints[2][14];
        for (int i = 0; i < 3; ++i) {
            clipPoints[0][i].xyz = verts[indices[i]].xyz;
            clipPoints[0][i].vertWeights = {};
            clipPoints[0][i].vertWeights[i] = 1.0f;
        }
        int pingPong = 0;
        int count = 3;
        for (int i = 0; i < clipPlanes->planeCount && count; ++i) {
            count = R_ChopWorldPolyBehindPlane(count, clipPoints[pingPong], clipPoints[pingPong ^ 1], clipPlanes->planes[i]);
            pingPong ^= 1;
        }
        if (!count)
            continue;
        // B1221: same index-count limit as R_AddMarkFragment.
        if (count > info->maxPoints - info->usedPointCount || 3 * (count - 2) > info->maxTris - info->usedTriCount)
            return false;
        for (int i = 2; i < count; ++i) {
            FxMarkTri &tri = info->tris[info->usedTriCount + i - 2];
            tri.indices[0] = info->usedPointCount + i - 1;
            tri.indices[1] = info->usedPointCount + i;
            tri.indices[2] = info->usedPointCount;
            tri.context = *context;
        }

        vec2_t lmapCoord[3];
        vec3_t normal[3];
        for (int i = 0; i < 3; ++i) {
            const StoreMarkWorldVertex &v = verts[indices[i]];
            for (int j = 0; j < 2; ++j)
                lmapCoord[i].v[j] = v.lmapCoord[j] * (1.0f / 65535.0f);
            normal[i] = R_UnpackMarkNormal(v.normal);
        }
        for (int i = 0; i < count; ++i) {
            FxMarkPoint &out = info->points[info->usedPointCount + i];
            const FxWorldMarkPoint &p = clipPoints[pingPong][i];
            out.xyz = p.xyz;
            const vec3_t &w = p.vertWeights;
            for (int j = 0; j < 2; ++j)
                out.lmapCoord.v[j] = lmapCoord[1].v[j] * w[1] + lmapCoord[0].v[j] * w[0] + lmapCoord[2].v[j] * w[2];
            for (int j = 0; j < 3; ++j)
                out.normal[j] = normal[0][j] * w[0] + normal[1][j] * w[1] + normal[2][j] * w[2];
        }
        info->usedPointCount += count;
        info->usedTriCount += count - 2;
        *added = true;
    }
    return true;
}

bool XSurfaceVisitTrianglesInAabb(const StoreXSurface *surface, unsigned int vertListIndex, const vec3_t &mins,
                                  const vec3_t &maxs, bool (*callback)(void *, const unsigned char **, const unsigned char **),
                                  void *context);

static_assert(offsetof(StoreXSurface, vertListCount) == 1 && offsetof(XModel, materialHandles) == 0x48 &&
              offsetof(GfxStaticModelDrawInst, model) == 0x38 && offsetof(GfxStaticModelDrawInst, primaryLightIndex) == 0x64,
              "Static model mark geometry");
static_assert(offsetof(GfxMarkContext, modelTypeAndSurf) == 3 && offsetof(GfxMarkContext, modelIndex) == 4 &&
              offsetof(MarkInfo, callback) == 0x7D8 && offsetof(MarkInfo, callbackContext) == 0x7E0, "Mark callback");

// 140743BA0  CoDMPServer_PC 00A6D630
bool R_MarkFragments_XModelSurface_Basic(MarkInfo *info, const StoreXSurface *surface, const vec3_t *modelAxis,
                                         const vec3_t &modelOrigin, float modelScale, GfxMarkContext *context)
{
    vec3_t surfTransform[4], delta, localMins, localMaxs;
    for (int i = 0; i < 3; ++i) {
        delta[i] = info->origin[i] - modelOrigin[i];
        for (int j = 0; j < 3; ++j)
            surfTransform[i][j] = modelAxis[i][j] * modelScale;
    }
    surfTransform[3] = modelOrigin;
    float invScale = 1.0f / modelScale;
    float radius = invScale * info->radius;
    for (int i = 0; i < 3; ++i) {
        const vec3_t &a = modelAxis[i];
        float center = (delta[1] * a[1] + delta[0] * a[0] + delta[2] * a[2]) * invScale;
        localMins[i] = center - radius;
        localMaxs[i] = center + radius;
    }
    MarkModelCoreContext core = {info, context, info->origin, info->axis[0], &info->clipPlanes, surfTransform, modelAxis};
    for (unsigned int i = 0; i != surface->vertListCount; ++i) {
        if (!XSurfaceVisitTrianglesInAabb(surface, i, localMins, localMaxs, R_MarkModelCoreCallback<1>, &core))
            return false;
    }
    return true;
}

// 140744580  CoDMPServer_PC 00A6E8E0, with R_MarkFragments_EntirelyRigidXModel inlined.
bool R_MarkFragments_StaticModels(MarkInfo *info)
{
    for (int i = 0; i != info->smodelCollidedCount; ++i) {
        unsigned short index = info->smodelsCollided[i];
        const GfxStaticModelDrawInst &inst = store_world->dpvs.smodelDrawInsts[index];
        GfxMarkContext context = {31, inst.primaryLightIndex, inst.reflectionProbeIndex, 0, index};
        vec3_t modelAxis[3], modelOrigin;
        for (int j = 0; j < 3; ++j) {
            modelOrigin[j] = inst.origin[j];
            for (int k = 0; k < 3; ++k)
                modelAxis[j][k] = Store_MaskFloat(inst.axis[j][k], g_keepXYZ.m128_u32[k]);
        }

        const XModel *model = inst.model;
        if (model->numsurfs) {
            const XModelLodInfo &lod = model->lodInfo[0];
            // B1222: only six bits remain for the surface within a static model.
            for (int s = 0; s < lod.numsurfs && s <= 63; ++s) {
                int surfIndex = lod.surfIndex + s;
                if (!R_Mark_MaterialAllowsMarks(model->materialHandles[surfIndex], info->material))
                    continue;
                context.modelTypeAndSurf = 0x40 | s;
                if (!R_MarkFragments_XModelSurface_Basic(info, model->surfs + surfIndex, modelAxis, modelOrigin,
                                                        inst.scale, &context))
                    return false;
            }
        }

        if (info->usedTriCount && info->usedPointCount)
            info->callback(info->callbackContext, info->usedTriCount, info->tris, info->usedPointCount, info->points,
                           info->origin, info->axis[1]);
        info->usedTriCount = 0;
        info->usedPointCount = 0;
    }
    return true;
}

void AnglesToAxis(const vec3_t &angles, vec3_t *const axis);

static vec3_t R_MarkLocalAxis(const vec3_t &axis, const vec3_t *matrix)
{
    vec3_t local;
    for (int i = 0; i < 3; ++i)
        local[i] = axis[0] * matrix[i][0] + axis[1] * matrix[i][1] + axis[2] * matrix[i][2];
    return local;
}

// 140743360  CoDMPServer_PC 00A6B940
bool R_MarkFragments_EntBrushes(MarkInfo *info)
{
    int collidedCount = info->sceneBModelCollidedCount;
    for (int i = 0; i != collidedCount; ++i) {
        const MarkInfoCollidedBModel &hit = info->sceneBModelsCollided[i];
        const auto *pose = reinterpret_cast<const StoreMarkPose *>(hit.pose);
        GfxMarkContext context = {0, 0, 0, 0x80, hit.entnum};
        vec3_t matrix[4];
        AnglesToAxis(pose->angles, matrix);
        matrix[3] = pose->origin;
        MarkClipPlaneSet clipPlanes;
        R_Mark_TransformClipPlanes(&info->clipPlanes, matrix, &clipPlanes);
        vec3_t markDir = R_MarkLocalAxis(info->axis[0], matrix);
        bool anyMarks = false;
        unsigned int start = hit.brushModel->startSurfIndex;
        unsigned int end = start + hit.brushModel->surfaceCount;
        for (unsigned int s = start; s != end; ++s) {
            const StoreBspSurfNode *surface = &store_world->dpvs.surfaces[s];
            if (R_Mark_MaterialAllowsMarks(surface->material, info->material) &&
                !R_MarkFragments_BrushSurface(info, &context, &clipPlanes, markDir, surface, &anyMarks))
                return false;
        }
        if (!anyMarks)
            continue;

        // The inverse translation and the rotated mark origin round separately.
        vec3_t transformedOrigin;
        for (int j = 0; j < 3; ++j) {
            const vec3_t &a = matrix[j];
            const vec3_t &o = info->origin;
            const vec3_t &t = matrix[3];
            float pos = o[2] * a[2] + o[0] * a[0] + o[1] * a[1];
            float offset = -t[2] * a[2] + -t[0] * a[0] + -t[1] * a[1];
            transformedOrigin[j] = pos + offset;
        }
        vec3_t transformedTexCoordAxis = R_MarkLocalAxis(info->axis[1], matrix);
        info->callback(info->callbackContext, info->usedTriCount, info->tris, info->usedPointCount, info->points,
                       transformedOrigin, transformedTexCoordAxis);
        info->usedTriCount = 0;
        info->usedPointCount = 0;
    }
    return true;
}

struct Glass {
    unsigned char pad0[0x18];
    unsigned int index;
    unsigned int brushModel;
    vec3_t origin;
    vec3_t angles;
};
static_assert(offsetof(Glass, index) == 0x18 && offsetof(Glass, brushModel) == 0x1C &&
              offsetof(Glass, origin) == 0x20 && offsetof(Glass, angles) == 0x2C, "Store glass placement");

struct GlassesClient {
    unsigned int AreaGlasses(const vec3_t &mins, const vec3_t &maxs, const Glass **glasses, unsigned int maxCount) const;
};
extern GlassesClient *clGlasses;

// 1407437E0  CoDMPServer_PC 00A6BDD0
bool R_MarkFragments_Glass(MarkInfo *info)
{
    if (!clGlasses)
        return true;

    // B1223: the area query is limited to eight panes.
    const Glass *glasses[8];
    unsigned int count = clGlasses->AreaGlasses(info->mins, info->maxs, glasses, 8);
    for (unsigned int i = 0; i < count; ++i) {
        const Glass *glass = glasses[i];
        GfxMarkContext context = {0, 0, 0, 0, static_cast<unsigned short>(glass->index)};
        vec3_t matrix[4];
        AnglesToAxis(glass->angles, matrix);
        matrix[3] = glass->origin;
        MarkClipPlaneSet clipPlanes;
        R_Mark_TransformClipPlanes(&info->clipPlanes, matrix, &clipPlanes);
        vec3_t markDir = R_MarkLocalAxis(info->axis[0], matrix);
        const GfxBrushModel &brush = store_world->models[glass->brushModel];
        bool anyMarks = false;
        for (unsigned int s = 0; s < brush.surfaceCount; ++s) {
            const StoreBspSurfNode *surface = &store_world->dpvs.surfaces[brush.startSurfIndex + s];
            if (R_Mark_MaterialAllowsMarks(surface->material, info->material) &&
                !R_MarkFragments_BrushSurface(info, &context, &clipPlanes, markDir, surface, &anyMarks))
                return false;
        }
        if (!anyMarks)
            continue;

        for (int j = 0; j < info->usedPointCount; ++j) {
            const vec3_t p = info->points[j].xyz;
            for (int k = 0; k < 3; ++k)
                info->points[j].xyz[k] = matrix[0][k] * p[0] + glass->origin[k] + matrix[1][k] * p[1] + matrix[2][k] * p[2];
        }
        info->callback(info->callbackContext, info->usedTriCount, info->tris, info->usedPointCount, info->points,
                       info->origin, info->axis[1]);
        info->usedTriCount = 0;
        info->usedPointCount = 0;
    }
    return true;
}

struct XSurfaceCollisionTree;
struct XRigidVertList {
    unsigned short boneOffset;
    unsigned short vertCount;
    unsigned short triOffset;
    unsigned short triCount;
    XSurfaceCollisionTree *collisionTree;
};
static_assert(offsetof(XRigidVertList, boneOffset) == 0 && sizeof(XRigidVertList) == 16, "Store rigid vertex list");
static_assert(offsetof(MarkInfo, localOrigin) == 0xC && offsetof(MarkInfo, localTexCoordAxis) == 0x18 &&
              offsetof(XModel, baseMat) == 0x38, "Store bone-local mark fields");

void MatrixMultiply43(const vec3_t *const in1, const vec3_t *const in2, vec3_t *const out);

static void R_MarkBoneTransform(const StoreAnimTransform *to, const StoreAnimTransform *from, vec3_t *transform)
{
    StoreSkinMatrix pose, inverse;
    Store_QuatToSkinMatrix(to, &pose);
    Store_QuatToInverseSkinMatrix(from, &inverse);
    vec3_t a[4], b[4];
    for (int i = 0; i < 3; ++i) {
        memcpy(a[i].v, inverse.axes[i].xyz, sizeof(vec3_t));
        memcpy(b[i].v, pose.axes[i].xyz, sizeof(vec3_t));
    }
    memcpy(a[3].v, inverse.origin.xyz, sizeof(vec3_t));
    memcpy(b[3].v, pose.origin.xyz, sizeof(vec3_t));
    MatrixMultiply43(a, b, transform);
}

// 140743DF0  CoDMPServer_PC 00A6D950
bool R_MarkFragments_AnimatedXModel_VertList(MarkInfo *info, int vertListIndex, const StoreAnimTransform *poseBone,
                                            const StoreAnimTransform *baseBone, GfxMarkContext *context,
                                            StoreXSurface *surface)
{
    StoreAnimTransform pose = *poseBone;
    vec3_t transform[4], inverse[4];
    R_MarkBoneTransform(&pose, baseBone, transform);
    MarkClipPlaneSet clipPlanes;
    R_Mark_TransformClipPlanes(&info->clipPlanes, transform, &clipPlanes);
    vec3_t markDir = R_MarkLocalAxis(info->axis[0], transform);

    R_MarkBoneTransform(baseBone, &pose, inverse);
    const vec3_t &o = info->origin;
    vec3_t localMins, localMaxs;
    for (int i = 0; i < 3; ++i) {
        info->localOrigin[i] = o[1] * inverse[1][i] + o[0] * inverse[0][i] + o[2] * inverse[2][i] + inverse[3][i];
        localMins[i] = info->localOrigin[i] - info->radius;
        localMaxs[i] = info->localOrigin[i] + info->radius;
    }
    MarkModelCoreContext core = {info, context, info->localOrigin, markDir, &clipPlanes, nullptr, nullptr};
    if (!XSurfaceVisitTrianglesInAabb(surface, vertListIndex, localMins, localMaxs, R_MarkModelCoreCallback<0>, &core))
        return false;
    if (info->usedPointCount)
        info->localTexCoordAxis = R_MarkLocalAxis(info->axis[1], transform);
    return true;
}

// 1407443A0  CoDMPServer_PC 00A6E3A0. Store drops the boneCount parameter's use.
bool R_MarkFragments_AnimatedXModel(MarkInfo *info, const XModel *model, const unsigned int *hidePartBits,
                                   int boneIndex, const StoreAnimTransform *boneMtxList, int, GfxMarkContext *context)
{
    if (!model->numsurfs)
        return true;
    const auto *baseMatList = static_cast<const StoreAnimTransform *>(model->baseMat);
    const XModelLodInfo &lod = model->lodInfo[0];
    for (int i = 0; i < lod.numsurfs; ++i) {
        int index = lod.surfIndex + i;
        StoreXSurface *surface = model->surfs + index;
        if (!R_Mark_MaterialAllowsMarks(model->materialHandles[index], info->material) || (surface->flags & 0x80))
            continue;
        unsigned int count = surface->vertListCount;
        for (unsigned int v = 0; v < count; ++v) {
            // B1224: the list's byte offset selects a bone with no boneCount check.
            int bone = surface->vertList[v].boneOffset >> 6;
            int part = boneIndex + bone;
            if (hidePartBits[part >> 5] & (0x80000000u >> (part & 31)))
                continue;
            context->lmapIndex = static_cast<unsigned char>(bone);
            if (!R_MarkFragments_AnimatedXModel_VertList(info, v, boneMtxList + bone, baseMatList + bone, context, surface))
                return false;
            if (info->usedTriCount && info->usedPointCount)
                info->callback(info->callbackContext, info->usedTriCount, info->tris, info->usedPointCount, info->points,
                               info->localOrigin, info->localTexCoordAxis);
            info->usedTriCount = 0;
            info->usedPointCount = 0;
        }
    }
    return true;
}
#endif
