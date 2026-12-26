#pragma once
#include "gfx_d3d/r_dpvs_store.h"

struct mnode_t {
    unsigned short cellIndex;
    unsigned short rightChildOffset;
};
static_assert(offsetof(mnode_t, rightChildOffset) == 2 && sizeof(mnode_t) == 4, "Store mnode_t");

int BoxInPlanes(const vec4_t *planes, unsigned int numPlanes, const vec3_t &mins, const vec3_t &maxs);
int BoxOnPlaneSide(const vec3_t &mins, const vec3_t &maxs, const cplane_s *plane);
int R_AllowBspSpotLightShadows(int surfIndex);
int R_AllowStaticModelSpotLight(int smodelIndex);

void R_AABBTreeFrustumSurfaces_r(GfxAabbTree *tree, const vec3_t &mins, const vec3_t &maxs, const vec4_t *planes,
                                  unsigned int numPlanes, int (*allowSurf)(int), StoreBspSurfNode **surfList,
                                  int surfListSize, int *surfCount);
void R_AABBTreeFrustumStaticModels_r(GfxAabbTree *tree, const vec3_t &mins, const vec3_t &maxs, const vec4_t *planes,
                                      unsigned int numPlanes, int (*allowSModel)(int), unsigned short *smodelList,
                                      int smodelListSize, int *smodelCount);
void R_FrustumSurfaces_r(mnode_t *node, const vec3_t &mins, const vec3_t &maxs, const vec4_t *planes,
                          unsigned int numPlanes, int (*allowSurf)(int), StoreBspSurfNode **surfList,
                          int surfListSize, int *surfCount, unsigned char *cellBits);
void R_FrustumStaticModels_r(mnode_t *node, const vec3_t &mins, const vec3_t &maxs, const vec4_t *planes,
                              unsigned int numPlanes, int (*allowSModel)(int), unsigned short *smodelList,
                              int smodelListSize, int *smodelCount, unsigned char *cellBits);

struct FxMarkTri;
struct FxMarkPoint;
struct DObj;
struct cpose_t;
struct GfxBrushModel;

struct FxWorldMarkPoint {
    vec3_t xyz;
    vec3_t vertWeights;
};
static_assert(offsetof(FxWorldMarkPoint, vertWeights) == 12 && sizeof(FxWorldMarkPoint) == 24, "FxWorldMarkPoint");

struct MarkClipPlaneSet {
    vec4_t planes[11];
    int planeCount;
};
static_assert(offsetof(MarkClipPlaneSet, planeCount) == 0xB0 && sizeof(MarkClipPlaneSet) == 0xB4, "MarkClipPlaneSet");

enum MarkFragmentsAgainstEnum {
    MARK_FRAGMENTS_AGAINST_BRUSHES,
    MARK_FRAGMENTS_AGAINST_MODELS
};

struct MarkInfoCollidedDObj {
    DObj *dObj;
    cpose_t *pose;
    unsigned short entnum;
};

struct MarkInfoCollidedBModel {
    GfxBrushModel *brushModel;
    cpose_t *pose;
    unsigned short entnum;
};

struct MarkInfo {
    vec3_t origin;
    vec3_t localOrigin;
    vec3_t localTexCoordAxis;
    vec3_t axis[3];
    float radius;
    Material *material;
    int maxTris;
    FxMarkTri *tris;
    int maxPoints;
    FxMarkPoint *points;
    vec3_t mins;
    vec3_t maxs;
    MarkClipPlaneSet clipPlanes;
    vec3_t viewOffset;
    bool markHasLightmap;
    bool markHasReflection;
    MarkFragmentsAgainstEnum markAgainst;
    unsigned short smodelsCollided[32];
    int smodelCollidedCount;
    MarkInfoCollidedDObj sceneDObjsCollided[32];
    int sceneDObjCollidedCount;
    MarkInfoCollidedBModel sceneBModelsCollided[32];
    int sceneBModelCollidedCount;
    MarkInfoCollidedDObj viewmodelDObjsCollided[1];
    int viewmodelDObjsCollidedCount;
    int usedTriCount;
    int usedPointCount;
    void (*callback)(void *, int, FxMarkTri *, int, FxMarkPoint *, const vec3_t &, const vec3_t &);
    void *callbackContext;
};
static_assert(offsetof(MarkInfo, axis) == 0x24 && offsetof(MarkInfo, radius) == 0x48 &&
              offsetof(MarkInfo, material) == 0x50 && offsetof(MarkInfo, mins) == 0x78 &&
              offsetof(MarkInfo, maxs) == 0x84 && offsetof(MarkInfo, clipPlanes) == 0x90, "MarkInfo projection");
static_assert(offsetof(MarkInfo, viewOffset) == 0x144 && offsetof(MarkInfo, markHasLightmap) == 0x150 &&
              offsetof(MarkInfo, markHasReflection) == 0x151 && offsetof(MarkInfo, markAgainst) == 0x154 &&
              offsetof(MarkInfo, smodelsCollided) == 0x158 && offsetof(MarkInfo, smodelCollidedCount) == 0x198 &&
              offsetof(MarkInfo, sceneDObjCollidedCount) == 0x4A0 && offsetof(MarkInfo, sceneBModelCollidedCount) == 0x7A8 &&
              offsetof(MarkInfo, viewmodelDObjsCollidedCount) == 0x7C8 && sizeof(MarkInfo) == 0x7E8, "MarkInfo collisions");

struct FxModelMarkPoint {
    vec3_t xyz;
    vec3_t vertWeights;
};
static_assert(offsetof(FxModelMarkPoint, vertWeights) == 12 && sizeof(FxModelMarkPoint) == 24, "FxModelMarkPoint");

struct GfxMarkContext {
    unsigned char lmapIndex;
    unsigned char primaryLightIndex;
    unsigned char reflectionProbeIndex;
    unsigned char modelTypeAndSurf;
    unsigned short modelIndex;
};

struct FxMarkPoint {
    vec3_t xyz;
    vec2_t lmapCoord;
    vec3_t normal;
};

struct FxMarkTri {
    unsigned short indices[3];
    GfxMarkContext context;
};

struct MarkModelCoreContext {
    MarkInfo *markInfo;
    GfxMarkContext *markContext;
    vec3_t markOrigin;
    vec3_t markDir;
    const MarkClipPlaneSet *clipPlanes;
    const vec3_t *transformMatrix;
    const vec3_t *transformNormalMatrix;
};
static_assert(offsetof(FxMarkPoint, lmapCoord) == 0xC && offsetof(FxMarkPoint, normal) == 0x14 &&
              sizeof(FxMarkPoint) == 0x20, "FxMarkPoint");
static_assert(offsetof(FxMarkTri, context) == 6 && sizeof(FxMarkTri) == 12, "FxMarkTri");
static_assert(offsetof(MarkModelCoreContext, markDir) == 0x1C && offsetof(MarkModelCoreContext, clipPlanes) == 0x28 &&
              offsetof(MarkModelCoreContext, transformMatrix) == 0x30 &&
              offsetof(MarkModelCoreContext, transformNormalMatrix) == 0x38, "MarkModelCoreContext");
static_assert(offsetof(MarkInfo, maxTris) == 0x58 && offsetof(MarkInfo, tris) == 0x60 &&
              offsetof(MarkInfo, maxPoints) == 0x68 && offsetof(MarkInfo, points) == 0x70 &&
              offsetof(MarkInfo, usedTriCount) == 0x7CC && offsetof(MarkInfo, usedPointCount) == 0x7D0, "MarkInfo output");

// Store world stream 0 packs both the normal and the lightmap coordinates.
// The PDB GfxWorldVertex uses unpacked lightmap coordinates.
struct StoreMarkWorldVertex {
    vec3_t xyz;
    unsigned char padC[12];
    unsigned char normal[4];
    unsigned char pad1C[4];
    unsigned short lmapCoord[2];
};
static_assert(offsetof(StoreMarkWorldVertex, normal) == 0x18 && offsetof(StoreMarkWorldVertex, lmapCoord) == 0x20 &&
              sizeof(StoreMarkWorldVertex) == 0x24, "Store world mark vertex");
static_assert(offsetof(GfxWorldDraw, indices) == 0x70 && offsetof(srfTriangles_t, triCount) == 0x2A &&
              offsetof(srfTriangles_t, baseIndex) == 0x2C && offsetof(StoreBspSurfNode, primaryLightIndex) == 0x3A,
              "Store world mark surface");
static_assert(offsetof(GfxMarkContext, lmapIndex) == 0 && offsetof(GfxMarkContext, primaryLightIndex) == 1 &&
              offsetof(GfxMarkContext, reflectionProbeIndex) == 2, "GfxMarkContext lights");

// PDB cpose_t fields read by the renderer. The Store addresses are relative
// to the pose pointer in MarkInfoCollidedBModel, not the entity base.
struct StoreMarkPose {
    unsigned char pad0[0x40];
    vec3_t origin;
    vec3_t angles;
};
static_assert(offsetof(StoreMarkPose, origin) == 0x40 && offsetof(StoreMarkPose, angles) == 0x4C, "Store mark pose");
static_assert(offsetof(MarkInfo, sceneBModelsCollided) == 0x4A8 && sizeof(MarkInfoCollidedBModel) == 24 &&
              offsetof(MarkInfoCollidedBModel, pose) == 8 && offsetof(MarkInfoCollidedBModel, entnum) == 16 &&
              offsetof(GfxBrushModel, startSurfIndex) == 0x3C, "Store brush mark context");
