#pragma once
#include "gfx_d3d/r_store_local.h"

// The worker command pointer starts at byte 0x34, so it need not be pointer-aligned.
static bool R_WorkerUsesExternalInput(const jqBatch *batch)
{
    const jqWorkerCmd *worker;
    memcpy(&worker, batch->ParamData, sizeof(worker));
    return worker->dataSize > 0xD0u;
}

template<typename T>
static T *R_WorkerInput(jqBatch *batch)
{
    return R_WorkerUsesExternalInput(batch) ? static_cast<T *>(batch->Input)
                                            : reinterpret_cast<T *>(&batch->ParamData[3]);
}

// A nonzero result reschedules the job. On completion the executable reloads
// both the worker command and the external buffer from the batch.
static int R_FinishWorkerBatch(jqBatch *batch, int result)
{
    if (!result && R_WorkerUsesExternalInput(batch))
        jqFreeBatchData(batch->Input);
    return result;
}

struct DObj;
struct XModel;
struct cpose_t;

struct GfxSceneEntityCull {
    volatile unsigned int state;
    vec3_t mins;
    vec3_t maxs;
    unsigned char pad1C[0x2C];
};
union GfxSceneEntityInfo {
    const cpose_t *pose;
    // The pose starts with lightingHandle. The lighting worker uses its address
    // directly as the server's cachedLightingHandle (00A04DC0).
    unsigned short *cachedLightingHandle;
};
struct GfxSceneEntity {
    vec3_t lightingOrigin;
    GfxScaledPlacement placement;
    float radius;
    GfxSceneEntityCull cull;
    const DObj *obj;
    GfxSceneEntityInfo info;
    float lightingOriginToleranceSq;
    float invScaleSq;
    unsigned short gfxEntIndex;
    unsigned short gfxEntIndex2;
    unsigned short entnum;
    unsigned char primaryLightIndex;
    unsigned char reflectionProbeIndex;
    unsigned char altXModelIndex;
    unsigned char entShaderConstantSetIndex;
    unsigned char useHeroLighting;
};
static_assert(offsetof(GfxSceneEntity, cull) == 0x30 && offsetof(GfxSceneEntityCull, state) == 0 &&
              offsetof(GfxSceneEntityCull, mins) == 4 && offsetof(GfxSceneEntityCull, maxs) == 0x10 &&
              offsetof(GfxSceneEntity, info) == 0x80 && offsetof(GfxSceneEntity, lightingOriginToleranceSq) == 0x88 &&
              offsetof(GfxSceneEntity, primaryLightIndex) == 0x96 && offsetof(GfxSceneEntity, useHeroLighting) == 0x9A &&
              sizeof(GfxSceneEntity) == 0xA0, "Store GfxSceneEntity");

union XModelDrawInfo {
    unsigned int packed;
};
struct GfxSceneModel {
    XModelDrawInfo info;
    const XModel *model;
    const DObj *obj;
    const cpose_t *pose;
    GfxScaledPlacement placement;
    float lightingOriginToleranceSq;
    float invScaleSq;
    float radius;
    vec3_t lightingOrigin;
    unsigned short *cachedLightingHandle;
    unsigned short gfxEntIndex;
    unsigned short entnum;
    unsigned char modelShaderConstantSetIndex;
    unsigned char primaryLightIndex;
    unsigned char reflectionProbeIndex;
    unsigned char useHeroLighting;
    unsigned char noLodCullOut;
};
static_assert(offsetof(GfxSceneModel, info) == 0 && offsetof(GfxSceneModel, obj) == 0x10 &&
              offsetof(GfxSceneModel, pose) == 0x18 && offsetof(GfxSceneModel, placement) == 0x20 &&
              offsetof(GfxSceneModel, lightingOriginToleranceSq) == 0x40 && offsetof(GfxSceneModel, radius) == 0x48 &&
              offsetof(GfxSceneModel, lightingOrigin) == 0x4C && offsetof(GfxSceneModel, cachedLightingHandle) == 0x58 &&
              offsetof(GfxSceneModel, gfxEntIndex) == 0x60 && offsetof(GfxSceneModel, modelShaderConstantSetIndex) == 0x64 &&
              offsetof(GfxSceneModel, noLodCullOut) == 0x68 && sizeof(GfxSceneModel) == 0x70, "Store GfxSceneModel");
