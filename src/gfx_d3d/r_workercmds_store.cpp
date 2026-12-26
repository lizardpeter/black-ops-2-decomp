// gfx_d3d/r_workercmds.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_workercmds.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_worker_batch_store.h"
#include "gfx_d3d/r_add_bsp_store.h"
#include "gfx_d3d/r_dpvs_store.h"
#include "gfx_d3d/r_rendercmds.h"
#include "xanim/xanim_store.h"

struct FxGenerateVertsCmd;
void R_SkinXModelCmd(void *data);
void R_AddCellDynBrushSurfacesInFrustumCmd(void *data);
void FX_GenerateVerts(FxGenerateVertsCmd *cmd);
int fx_marks_drawCallback_Implementation(jqBatch *batch, void *data);

// FxCmd, FxSystem and FxSystemShared from the server PDB, with only the
// members the Store update callbacks access mapped at their x64 offsets.
struct FxSystemShared
{
    unsigned char pad[0x18];
    volatile int firstActiveEffect;
    volatile int firstNewEffect;
};
static_assert(offsetof(FxSystemShared, firstActiveEffect) == 0x18 &&
              offsetof(FxSystemShared, firstNewEffect) == 0x1C, "Store FxSystemShared");

struct FxSystem
{
    unsigned char pad[0x3AC];
    int fxSpawnWorkersOnHold;
    FxSystemShared *shared;
};
static_assert(offsetof(FxSystem, fxSpawnWorkersOnHold) == 0x3AC && offsetof(FxSystem, shared) == 0x3B0, "Store FxSystem");

struct FxCmd
{
    FxSystem *system;
    unsigned char pad[0x14];
    int updateEffectBegin;
    int updateEffectEnd;
};
static_assert(offsetof(FxCmd, system) == 0 && offsetof(FxCmd, updateEffectBegin) == 0x1C &&
              offsetof(FxCmd, updateEffectEnd) == 0x20, "Store FxCmd");

enum FxUpdateEffectType
{
    UPDATE_EFFECT_INDEPENDENT = 0,
    UPDATE_EFFECT_BOLTED = 1,
    UPDATE_EFFECT_NONSPRITE = 2,
    UPDATE_EFFECT_PORTALLED = 3
};

extern jqModule fx_update_spotModule;
void FX_UpdateBatch(FxSystem *, FxSystem *, int, int, FxUpdateEffectType);

extern jqModule fx_update_remainingModule, fx_update_nonspriteModule, fx_update_portalledModule;
void R_ProcessCmd_FxPostUpdate(FxCmd *cmd);

static int R_RunEffectUpdate(jqBatch *batch, FxCmd *cmd, FxUpdateEffectType type)
{
    FxSystem *system = cmd->system;
    int begin = cmd->updateEffectBegin;
    int end = cmd->updateEffectEnd;
    if (begin == 0 && end == 0) {
        begin = system->shared->firstActiveEffect;
        end = system->shared->firstNewEffect;
    }
    // LTCG drops the second system argument. Store 140252A40 overwrites
    // EDX before reading it, leaving the begin/end indices in R8D/R9D.
    FX_UpdateBatch(system, nullptr, begin, end, type);
    return R_FinishWorkerBatch(batch, 0);
}

struct SceneEntCmd
{
    const GfxViewInfo *viewInfo;
    const GfxSunShadow *sunShadow;
    int sceneStage;
    bool sceneCalculatedSunShadow;
};
static_assert(offsetof(SceneEntCmd, viewInfo) == 0 && offsetof(SceneEntCmd, sceneStage) == 0x10 &&
              offsetof(SceneEntCmd, sceneCalculatedSunShadow) == 0x14,
              "Store SceneEntCmd");
static_assert(offsetof(GfxViewInfo, localClientNum) == 0x198 && offsetof(GfxViewInfo, visibleLights) == 0x1B0 &&
              offsetof(GfxViewInfo, visibleLightCount) == 0x730 && offsetof(GfxViewInfo, noLodCullOut) == 0x984,
              "Store static model view");
static_assert(offsetof(GfxBackEndData, shadowableLightCount) == 0x4D5F10, "Store shadowable light count");

extern jqModule r_dpvs_staticModule;
// Store LTCG drops the trailing view parameters and the dynamic light counts.
void R_AddAllStaticModelSurfacesCamera(int viewIndex, int viewInfoIndex, int teleported,
                                       const GfxLight *visibleLights, int visibleLightCount,
                                       int noLodCullOut, bool hasSunShadowVisData);
void R_AddAllStaticModelSurfacesRangeSunShadow(int viewIndex, unsigned int partition, unsigned int limit);
void R_GetBspLightSurfs(const GfxLight *visibleLights);
void R_GetStaticModelLightSurfs(int viewIndex, const GfxLight *visibleLights);

extern const dvar_t *store_r_lightmapOnlyBspSurfs;

// 14073E170  CoDMPServer_PC 00A68370, 00A67B30. Store inlines R_AddAllBspDrawSurfacesCamera.
int r_add_bspCallback(jqBatch *batch)
{
    SceneEntCmd *cmd = R_WorkerInput<SceneEntCmd>(batch);
    if (jqPoll(&r_dpvs_staticModule.Group))
        return 1;
    const GfxViewInfo *view = cmd->viewInfo;
    BspSurfRegions regions;
    if (cmd->sceneStage == 0) {
        BspSurfRegionSetupInfo litRegionsSetup[] = {{BSP_SURF_REGION_LIT, 0, 0x1200},
                                                    {BSP_SURF_REGION_LIGHT_MAP, 3, 0xE00}};
        R_InitBspDrawSurfRegions(&regions, litRegionsSetup, 2);
        bool test = cmd->sceneCalculatedSunShadow && Dvar_GetBool(store_r_lightmapOnlyBspSurfs);
        // Store never reads the fourth argument (R9) of the range helper.
        R_AddAllBspDrawSurfacesRangeCamera(store_worldDpvsStatic->litSurfsBegin, store_worldDpvsStatic->litSurfsEnd,
                                           &regions, LOCAL_CLIENT_0, view->visibleLights, view->visibleLightCount,
                                           test ? SUNSHADOWLIST_TEST_ENABLE : SUNSHADOWLIST_TEST_DISABLE);
    } else if (cmd->sceneStage == 1) {
        BspSurfRegionSetupInfo litTransRegionsSetup = {BSP_SURF_REGION_LIT, 7, 0x200};
        R_InitBspDrawSurfRegions(&regions, &litTransRegionsSetup, 1);
        R_AddAllBspDrawSurfacesRangeCamera(store_worldDpvsStatic->litTransSurfsBegin,
                                           store_worldDpvsStatic->litTransSurfsEnd, &regions, LOCAL_CLIENT_0,
                                           view->visibleLights, view->visibleLightCount, SUNSHADOWLIST_TEST_DISABLE);
    } else if (cmd->sceneStage == 2) {
        R_AddAllBspDrawSurfacesCameraNonlit(store_worldDpvsStatic->emissiveOpaqueSurfsBegin,
                                           store_worldDpvsStatic->emissiveOpaqueSurfsEnd, 16, 0x400);
    } else {
        R_AddAllBspDrawSurfacesCameraNonlit(store_worldDpvsStatic->emissiveTransSurfsBegin,
                                           store_worldDpvsStatic->emissiveTransSurfsEnd, 19, 0x400);
    }
    R_SortAllBspSurfacesCamera(cmd->sceneStage);
    return R_FinishWorkerBatch(batch, 0);
}

// 14073E380  CoDMPServer_PC 00A683B0, 00A67BB0. The two sun partitions
// each share a delayed command buffer across both lit draw ranges.
int r_add_bsp_sunCallback(jqBatch *batch)
{
    if (jqPoll(&r_dpvs_staticModule.Group))
        return 1;
    for (unsigned int partition = 0; partition < 2; ++partition) {
        unsigned int stage = 29 + 4 * partition;
        GfxBspDrawSurfData data;
        R_InitBspDrawSurf(&data, scene.drawSurfs[stage], partition ? 8192 : 4096);
        R_AddAllBspDrawSurfacesRangeSunShadow(&data, partition, store_world->dpvs.litSurfsBegin,
                                              store_world->dpvs.litSurfsEnd);
        R_AddAllBspDrawSurfacesRangeSunShadow(&data, partition, store_world->dpvs.emissiveOpaqueSurfsBegin,
                                              store_world->dpvs.emissiveOpaqueSurfsEnd);
        R_EndDelayedCmdBuf(&data.delayedCmdBuf);
        scene.drawSurfCount[stage] = static_cast<int>(data.drawSurfList.current - scene.drawSurfs[stage]);
    }
    if (Dvar_GetBool(store_r_sortDrawSurfsBsp)) {
        R_SortDrawSurfs(scene.drawSurfs[29], scene.drawSurfCount[29]);
        R_SortDrawSurfs(scene.drawSurfs[33], scene.drawSurfCount[33]);
    }
    return R_FinishWorkerBatch(batch, 0);
}

// 14073E580  CoDMPServer_PC 00A683F0, 00A67C20
int r_add_staticmodelCallback(jqBatch *batch)
{
    SceneEntCmd *cmd = R_WorkerInput<SceneEntCmd>(batch);
    if (jqPoll(&r_dpvs_staticModule.Group))
        return 1;
    const GfxViewInfo *view = cmd->viewInfo;
    // Store 14073A9C0 no longer uses the server's teleported argument in R8D.
    R_AddAllStaticModelSurfacesCamera(view->localClientNum, view->viewInfoIndex, 0, view->visibleLights,
                                      view->visibleLightCount, view->noLodCullOut, cmd->sceneCalculatedSunShadow);
    R_SortAllStaticModelSurfacesCamera();
    return R_FinishWorkerBatch(batch, 0);
}

// 14073E630  CoDMPServer_PC 00A68430, 00A67CB0
int r_add_staticmodel_sunCallback(jqBatch *batch)
{
    SceneEntCmd *cmd = R_WorkerInput<SceneEntCmd>(batch);
    if (jqPoll(&r_dpvs_staticModule.Group))
        return 1;
    int viewIndex = cmd->viewInfo->localClientNum;
    R_AddAllStaticModelSurfacesRangeSunShadow(viewIndex, 0, 0x1000);
    R_AddAllStaticModelSurfacesRangeSunShadow(viewIndex, 1, 0x2000);
    if (Dvar_GetBool(r_sortDrawSurfsStaticModel)) {
        R_SortDrawSurfs(scene.drawSurfs[30], scene.drawSurfCount[30]);
        R_SortDrawSurfs(scene.drawSurfs[34], scene.drawSurfCount[34]);
    }
    return R_FinishWorkerBatch(batch, 0);
}

// 14073E710  CoDMPServer_PC 00A68470, 00A67D20
int r_add_bsp_dlightCallback(jqBatch *batch)
{
    SceneEntCmd *cmd = R_WorkerInput<SceneEntCmd>(batch);
    if (jqPoll(&r_dpvs_staticModule.Group))
        return 1;
    R_GetBspLightSurfs(cmd->viewInfo->visibleLights);
    return R_FinishWorkerBatch(batch, 0);
}

// 14073E790  CoDMPServer_PC 00A684B0, 00A67D90
int r_add_smodels_dlightCallback(jqBatch *batch)
{
    SceneEntCmd *cmd = R_WorkerInput<SceneEntCmd>(batch);
    if (jqPoll(&r_dpvs_staticModule.Group))
        return 1;
    const GfxViewInfo *view = cmd->viewInfo;
    const GfxLight *lights = view->visibleLights;
    R_GetStaticModelLightSurfs(view->localClientNum, lights);
    if (lights->type == 2) {
        // B0920: Store assumes a shadowable light is available here.
        unsigned int last = frontEndDataOut->shadowableLightCount - 1u;
        unsigned int index = frontEndDataOut->shadowableLights[last].spotShadowIndex;
        if (index != ~0u) {
            unsigned int stage = 38u + 3u * index;
            R_SortDrawSurfs(scene.drawSurfs[stage], scene.drawSurfCount[stage]);
        }
    }
    return R_FinishWorkerBatch(batch, 0);
}

// 14073E860  CoDMPServer_PC 00A684F0
int r_model_skinCallback(jqBatch *batch)
{
    R_SkinXModelCmd(R_WorkerInput<void>(batch));
    return R_FinishWorkerBatch(batch, 0);
}

static DrawLitWorkerCmd *R_DrawLitWorkerInput(jqBatch *batch)
{
    DrawLitWorkerCmd *cmd = R_WorkerInput<DrawLitWorkerCmd>(batch);
    va("%s %u/%u", s_drawListNames[cmd->drawListType],
       static_cast<unsigned int>(cmd->cmdBufPartitionIndex) + 1u,
       static_cast<unsigned int>(cmd->cmdBufPartitionCount));
    return cmd;
}

// 14073E8B0  CoDMPServer_PC 00A68530
int r_draw_litCallback(jqBatch *batch)
{
    R_DrawLitCmd(R_DrawLitWorkerInput(batch));
    return R_FinishWorkerBatch(batch, 0);
}

// 14073E930  CoDMPServer_PC 00A68570
int r_draw_lit_bspCallback(jqBatch *batch)
{
    R_DrawLitBspCmd(R_DrawLitWorkerInput(batch));
    return R_FinishWorkerBatch(batch, 0);
}

// 14073EA00  gfx_d3d/r_workercmds.cpp:429 (CoDMPServer_PC 00A685B0)
int r_draw_lit_static_modelCallback(jqBatch *batch,DrawLitWorkerCmd *inData)
{
    (void)batch;
    DrawLitWorkerCmd *cmd=inData;
    unsigned char drawListType=cmd->drawListType;
    va("%s %u/%u",s_drawListNames[drawListType],static_cast<unsigned int>(cmd->cmdBufPartitionIndex)+1u,static_cast<unsigned int>(cmd->cmdBufPartitionCount));
    GfxCmdBuf *cmdBuf=&cmd->workerData->cmdBuf[cmd->cmdBufType];
    GfxViewInfo *viewInfo=cmd->viewInfo;
    T6_COM_CALL(cmdBuf->device,7,void(WINAPI *)(ID3D11DeviceContext *,unsigned int,unsigned int,ID3D11Buffer *const *),0u,4u,DX(constBuffer));
    T6_COM_CALL(cmdBuf->device,16,void(WINAPI *)(ID3D11DeviceContext *,unsigned int,unsigned int,ID3D11Buffer *const *),0u,4u,DX(constBuffer));
    T6_COM_CALL(cmdBuf->device,24,void(WINAPI *)(ID3D11DeviceContext *,unsigned int),4u);
    GfxViewInfo localViewInfo;
    GfxDrawSurfListInfo localDrawLists[29];
    if(cmd->cmdBufPartitionCount>1){
        memcpy(&localViewInfo,viewInfo,sizeof(GfxViewInfo));
        localViewInfo.drawList=localDrawLists;
        memcpy(localDrawLists,viewInfo->drawList,sizeof(localDrawLists));
        Store_AdjustDrawSurfListToPartition(&localDrawLists[drawListType],cmd->cmdBufPartitionIndex,cmd->cmdBufPartitionCount);
        viewInfo=&localViewInfo;
    }
    if(drawListType==1||drawListType==4||drawListType==8||drawListType==11){
        R_DrawLitStaticModel(viewInfo,cmdBuf,drawListType);
    }
    Store_FinishDeferredCmdBuf(cmdBuf);
    return 0;
}

// 14073EBE0  gfx_d3d/r_workercmds.cpp:445 (CoDMPServer_PC 00A685F0)
int r_draw_depthCallback(jqBatch *batch)
{
    const jqWorkerCmd *workerCmd=nullptr;
    memcpy(&workerCmd,&batch->ParamData[0],sizeof(workerCmd));
    DrawDepthWorkerCmd *cmd=(workerCmd->dataSize>0xd0u)?static_cast<DrawDepthWorkerCmd *>(batch->Input):reinterpret_cast<DrawDepthWorkerCmd *>(&batch->ParamData[3]);
    unsigned int cmdBufType=cmd->cmdBufType;
    const GfxViewInfo *viewInfo=cmd->viewInfo;
    GfxCmdBuf *cmdBuf=&cmd->workerData->cmdBuf[cmdBufType];
    T6_COM_CALL(cmdBuf->device,7,void(WINAPI *)(void *,unsigned int,unsigned int,ID3D11Buffer *const *),0u,4u,DX(constBuffer));
    T6_COM_CALL(cmdBuf->device,16,void(WINAPI *)(void *,unsigned int,unsigned int,ID3D11Buffer *const *),0u,4u,DX(constBuffer));
    T6_COM_CALL(cmdBuf->device,24,void(WINAPI *)(void *,unsigned int),4u);
    switch(cmdBufType){
    case 26u:
    case 27u:
        R_DrawSunShadowMap(viewInfo,cmdBufType-26u,cmdBuf);
        break;
    case 28u:
    case 29u:
    case 30u:
    case 31u:
        R_DrawSpotShadowMap(viewInfo,cmdBufType-28u,cmdBuf);
        break;
    case 32u:
        R_DepthPrepass(viewInfo,cmdBuf);
        break;
    default:
        break;
    }
    ID3D11DeviceContext *ctx=DX(cmdBuf)[cmdBuf->viewIndex].context[cmdBuf->deviceIndex];
    void **listSlot=&DX(cmdBuf)[cmdBuf->viewIndex].list[cmdBuf->deviceIndex];
    T6_COM_CALL(ctx,114,int(WINAPI *)(void *,int,void **),0,listSlot);
    const jqWorkerCmd *workerCmdAfter=nullptr;
    memcpy(&workerCmdAfter,&batch->ParamData[0],sizeof(workerCmdAfter));
    if(workerCmdAfter->dataSize>0xd0u){
        jqFreeBatchData(batch->Input);
    }
    return 0;
}


void R_AddCellSceneEntSurfacesInFrustum(unsigned int localClientNum, unsigned int cellIndex, const DpvsPlane *planes,
                                        int planeCount, int frustumPlaneCount, unsigned int viewIndex);

// 14073F0F0  CoDMPServer_PC 00A68710 with R_AddCellSceneEntSurfacesInFrustumCmd (00AAC760) inlined
int r_dpvs_sceneentCallback(jqBatch *batch)
{
    const DpvsCellCmd *cmd = R_WorkerInput<DpvsCellCmd>(batch);
    unsigned int localClientNum = scene.dpvs.localClientNum;
    const DpvsPlane *frustumPlanes = cmd->planes;
    if (cmd->type == 1) {
        const DpvsCachedCell *cached = &dpvsGlob.cachedCells[cmd->cachedCellIndex];
        for (int i = 0; i < cmd->cachedCellCount; ++i, ++cached) {
            const DpvsPlane *planes = cached->frustumPlaneCount ? frustumPlanes : &dpvsGlob.childPlanes[cached->planeIndex];
            R_AddCellSceneEntSurfacesInFrustum(localClientNum, cached->cellIndex, planes, cached->planeCount,
                                              cached->frustumPlaneCount, cmd->viewIndex);
        }
    } else {
        R_AddCellSceneEntSurfacesInFrustum(localClientNum, cmd->cellIndex, frustumPlanes, cmd->planeCount,
                                          cmd->frustumPlaneCount, cmd->viewIndex);
    }
    return R_FinishWorkerBatch(batch, 0);
}

// 14073F230  CoDMPServer_PC 00A68760
int r_dpvs_dynbrushCallback(jqBatch *batch)
{
    R_AddCellDynBrushSurfacesInFrustumCmd(R_WorkerInput<void>(batch));
    return R_FinishWorkerBatch(batch, 0);
}

// 14073F280  CoDMPServer_PC 00A687B0, FX_UpdateNonDependent inlined
int fx_updateCallback(jqBatch *batch)
{
    return R_RunEffectUpdate(batch, R_WorkerInput<FxCmd>(batch), UPDATE_EFFECT_INDEPENDENT);
}

// 14073F300  CoDMPServer_PC 00A68800, FX_UpdateRemaining inlined
int fx_update_remainingCallback(jqBatch *batch)
{
    FxCmd *cmd = R_WorkerInput<FxCmd>(batch);
    if (jqPoll(&fx_update_spotModule.Group))
        return 1;
    return R_RunEffectUpdate(batch, cmd, UPDATE_EFFECT_BOLTED);
}

// 14073F3A0  CoDMPServer_PC 00A68840, FX_UpdatePortalled inlined
int fx_update_portalledCallback(jqBatch *batch)
{
    return R_RunEffectUpdate(batch, R_WorkerInput<FxCmd>(batch), UPDATE_EFFECT_PORTALLED);
}

// 14073F420  CoDMPServer_PC 00A688B0, 00A68070
int fx_post_updateCallback(jqBatch *batch)
{
    FxCmd *cmd = R_WorkerInput<FxCmd>(batch);
    if (jqPoll(&fx_update_remainingModule.Group) || jqPoll(&fx_update_nonspriteModule.Group) ||
        jqPoll(&fx_update_portalledModule.Group)) {
        Sleep(0);
        return 1;
    }
    R_ProcessCmd_FxPostUpdate(cmd);
    return R_FinishWorkerBatch(batch, 0);
}

// 14073F4C0  CoDMPServer_PC 00A688F0
int fx_drawCallback(jqBatch *batch)
{
    FX_GenerateVerts(R_WorkerInput<FxGenerateVertsCmd>(batch));
    return R_FinishWorkerBatch(batch, 0);
}

// 14073F510  CoDMPServer_PC 00A68940, FX_UpdateNonSprite inlined
int fx_update_nonspriteCallback(jqBatch *batch)
{
    return R_RunEffectUpdate(batch, R_WorkerInput<FxCmd>(batch), UPDATE_EFFECT_NONSPRITE);
}

struct DObj;
struct DObjAnimMat;
DObjAnimMat *R_UpdateSceneEntBounds(GfxSceneEntity *sceneEnt, GfxSceneEntity **localSceneEnt,
                                    const DObj **obj, int wait);
unsigned int R_SkinSceneDObjModels(GfxSceneEntity *__restrict sceneEnt, const DObj *__restrict obj,
                                   DObjAnimMat *__restrict boneMatrix);

// 14073F630  CoDMPServer_PC 00A689D0, R_UpdateGfxEntityBoundsCmd inlined
int dobj_skelCallback(jqBatch *batch)
{
    GfxSceneEntity *localSceneEnt = nullptr;
    const DObj *obj = nullptr;
    R_UpdateSceneEntBounds(*R_WorkerInput<GfxSceneEntity *>(batch), &localSceneEnt, &obj, 0);
    return R_FinishWorkerBatch(batch, 0);
}

// 14073F690  CoDMPServer_PC 00A68A20, R_SkinGfxEntityCmd and R_SkinSceneDObj inlined
int dobj_skinCallback(jqBatch *batch)
{
    GfxSceneEntity *sceneEnt = *R_WorkerInput<GfxSceneEntity *>(batch);
    GfxSceneEntity *localSceneEnt;
    const DObj *obj;
    DObjAnimMat *boneMatrix = R_UpdateSceneEntBounds(sceneEnt, &localSceneEnt, &obj, 0);
    if (boneMatrix && localSceneEnt->cull.state < 4) {
        // Claim the original entity, then publish the surface count to the local copy.
        unsigned int expected = 2;
        if (__atomic_compare_exchange_n(&sceneEnt->cull.state, &expected, 3u, false,
                                        __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) {
            localSceneEnt->cull.state = 4u + R_SkinSceneDObjModels(localSceneEnt, obj, boneMatrix);
        }
    }
    return R_FinishWorkerBatch(batch, 0);
}

struct SceneModelBatchCmd
{
    int nModels;
    GfxSceneModel *models[8];
};
static_assert(offsetof(SceneModelBatchCmd, nModels) == 0 && offsetof(SceneModelBatchCmd, models) == 8,
              "Store SceneModelBatchCmd");

int R_SkinSceneModel(XModelDrawInfo *__restrict drawInfo, const XModel *model, const DObj *obj,
                     const cpose_t *pose, const GfxPlacement *placement, float scale,
                     unsigned int gfxEntIndex, int noLodCullOut);

// 14073F740  CoDMPServer_PC 00A68A70
int model_skelCallback(jqBatch *batch)
{
    SceneModelBatchCmd *cmd = R_WorkerInput<SceneModelBatchCmd>(batch);
    for (int i = 0; i < cmd->nModels; ++i) {
        GfxSceneModel *model = cmd->models[i];
        const DObj *obj = model->obj;
        R_SkinSceneModel(&model->info, obj->numModels ? obj->models[0] : nullptr,
                         obj, model->pose, &model->placement.base, model->placement.scale,
                         model->gfxEntIndex, model->noLodCullOut);
    }
    return R_FinishWorkerBatch(batch, 0);
}

// 14073F810  CoDMPServer_PC 00A68AC0
int fx_marks_drawCallback(jqBatch *batch)
{
    return R_FinishWorkerBatch(batch, fx_marks_drawCallback_Implementation(batch, R_WorkerInput<void>(batch)));
}

struct FxSystemContainer
{
    FxSystem system;
};
static_assert(offsetof(FxSystemContainer, system) == 0, "Store FxSystemContainer");

struct FxSpawnEffectCmd
{
    unsigned char pad[0x30];
    int dobjHandle;
    int boneIndex;
    int markEntnum;
};
static_assert(offsetof(FxSpawnEffectCmd, dobjHandle) == 0x30 && offsetof(FxSpawnEffectCmd, boneIndex) == 0x34 &&
              offsetof(FxSpawnEffectCmd, markEntnum) == 0x38, "Store FxSpawnEffectCmd");

extern FxSystemContainer *fx_systemPool;
void FX_ProcessCmd_SpawnEffect(FxSpawnEffectCmd *cmd);

// 14073FCF0  CoDMPServer_PC 00A68B50, 00A68300. Unattached effects can
// still spawn while workers that need an entity are on hold.
int fx_spawnCallback(jqBatch *batch)
{
    FxSpawnEffectCmd *cmd = R_WorkerInput<FxSpawnEffectCmd>(batch);
    if (fx_systemPool->system.fxSpawnWorkersOnHold &&
        (cmd->dobjHandle != 0x7FF || cmd->boneIndex != 0x1FF || cmd->markEntnum != 0x3FF))
        return 1;
    FX_ProcessCmd_SpawnEffect(cmd);
    return R_FinishWorkerBatch(batch, 0);
}
#endif
