// gfx_d3d/r_scene.cpp, Store build (t6mp_msstore; ZM and SP share the source)
#define T6_SOURCE "gfx_d3d/r_scene.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"
#include "gfx_d3d/r_dpvs_store.h"
#include "gfx_d3d/r_worker_batch_store.h"
#include "gfx_d3d/r_rendercmds.h"

static_assert(offsetof(GfxBackEndData, surfsBuffer) == 0 && offsetof(StoreBspSurfNode, material) == 0x30 &&
              offsetof(StoreBspSurfNode, primaryLightIndex) == 0x3A, "Store brush surface");
static_assert(offsetof(Material, gameFlags) == 8 && offsetof(Material, drawSurf) == 0x10 &&
              offsetof(Material, cameraRegion) == 0x58, "Store brush material");

static const BModelSurface *R_BrushSurfaces(unsigned int surfId)
{
    return reinterpret_cast<const BModelSurface *>(&frontEndDataOut->surfsBuffer[surfId * 4]);
}

// 1407023E0  CoDMPServer_PC 00A11860
void R_AddBModelSurfacesCamera(BModelDrawInfo *__restrict info, const GfxBrushModel *__restrict bmodel,
                               GfxDrawSurf **drawSurfs, GfxDrawSurf **lastDrawSurfs,
                               unsigned int probe, unsigned int mask, bool sunShadow)
{
    unsigned int surfId = info->surfId;
    if (!bmodel->surfaceCount)
        return;
    const BModelSurface *surfaces = R_BrushSurfaces(surfId);
    for (unsigned int i = 0; i < bmodel->surfaceCount; ++i, surfId += sizeof(BModelSurface) / 4) {
        const StoreBspSurfNode *surf = surfaces[i].surf;
        const Material *material = surf->material;
        unsigned int region = material->cameraRegion;
        if (region == 10)
            continue;
        if (!sunShadow && region == 0)
            region = 6; // lit opaque -> light map opaque
        // B1201: the capacity check is separate from the atomic reservation.
        if (drawSurfs[region] >= lastDrawSurfs[region])
            return;
        GfxDrawSurf *out = __atomic_fetch_add(&drawSurfs[region], sizeof(GfxDrawSurf), __ATOMIC_SEQ_CST);
        out->packed = (material->drawSurf & 0xFF500FFF00000000ull) | (5ull << 52)
                    | (static_cast<unsigned long long>(surf->primaryLightIndex) << 44)
                    | ((mask & 3u) << 30) | ((probe & 31u) << 25)
                    | (static_cast<unsigned int>(surf->lightmapIndex) << 16) | (surfId & 0xFFFFu);
    }
}

// 140702510  CoDMPServer_PC 00A11AD0. Store specializes the technique check
// to technique 1 and does not read the techType argument.
GfxDrawSurf *R_AddBModelSurfaces(BModelDrawInfo *__restrict info, const GfxBrushModel *__restrict bmodel,
                                unsigned char techType, unsigned int primaryLightIndex,
                                GfxDrawSurf *__restrict out, GfxDrawSurf *__restrict end)
{
    (void)techType;
    unsigned int surfId = info->surfId;
    const unsigned int count = bmodel->surfaceCount;
    if (!count)
        return out;
    const BModelSurface *surfaces = R_BrushSurfaces(surfId);
    for (unsigned int i = 0; i < count && out < end; ++i, surfId += sizeof(BModelSurface) / 4) {
        const StoreBspSurfNode *surf = surfaces[i].surf;
        const Material *material = surf->material;
        if (!(material->gameFlags & 0x40) || !material->techniqueSet->techniques[1])
            continue;
        if (primaryLightIndex != 0xFF && surf->primaryLightIndex != primaryLightIndex)
            continue;
        out->packed = (material->drawSurf & 0xFF5FFFFFFFFF0000ull) | (5ull << 52) | (surfId & 0xFFFFu);
        ++out;
    }
    return out;
}



extern jqModule r_draw_depthModule, r_draw_litModule, r_draw_lit_bspModule, r_draw_lit_static_modelModule;
void R_AddDrawCalls();

// 14070C520  CoDMPServer_PC 00A1F260
int r_add_draw_callsCallback(jqBatch *batch)
{
    if (jqPoll(&r_draw_depthModule.Group) || jqPoll(&r_draw_litModule.Group) ||
        jqPoll(&r_draw_lit_bspModule.Group) || jqPoll(&r_draw_lit_static_modelModule.Group))
        return 1;
    R_AddDrawCalls();
    return R_FinishWorkerBatch(batch, 0);
}

// 14070C5A0  gfx_d3d/r_scene.cpp (Xbox 360 client MAP: R_InitScene 82C55D00)
// Each of the 50 draw surface stages gets its list in the scene and the list's size; the stages and lists are the
// server PDB's GfxScene. The cached shadowable lights start out invalid.
#define T6_SCENE_STAGE(stage,list) \
    scene.drawSurfs[stage]=scene.list; \
    scene.maxDrawSurfCount[stage]=static_cast<int>(sizeof(scene.list)/sizeof(scene.list[0]))
void R_InitScene()
{
    T6_SCENE_STAGE(0,bspDrawSurfs);
    T6_SCENE_STAGE(1,smodelDrawSurfsLight);
    T6_SCENE_STAGE(2,entDrawSurfsLight);
    T6_SCENE_STAGE(3,bspDrawSurfsLightMap);
    T6_SCENE_STAGE(4,smodelDrawSurfsLightMapOpaque);
    T6_SCENE_STAGE(5,entDrawSurfsLightMapOpaque);
    T6_SCENE_STAGE(6,depthHackCameraDrawSurfs);
    T6_SCENE_STAGE(7,bspDrawSurfsLitTrans);
    T6_SCENE_STAGE(8,smodelDrawSurfsLitTrans);
    T6_SCENE_STAGE(9,entDrawSurfsLitTrans);
    T6_SCENE_STAGE(10,smodelDrawSurfsLitQuasiOpaque);
    T6_SCENE_STAGE(11,entDrawSurfsLitQuasiOpaque);
    T6_SCENE_STAGE(12,fxDrawSurfsLight);
    T6_SCENE_STAGE(13,fxDrawSurfsLightAuto);
    T6_SCENE_STAGE(14,fxDrawSurfsLightDecal);
    T6_SCENE_STAGE(15,codemeshDrawSurfsLight);
    T6_SCENE_STAGE(16,bspDrawSurfsEmissiveOpaque);
    T6_SCENE_STAGE(17,smodelDrawSurfsEmissiveOpaque);
    T6_SCENE_STAGE(18,entDrawSurfsEmissiveOpaque);
    T6_SCENE_STAGE(19,bspDrawSurfsEmissiveTrans);
    T6_SCENE_STAGE(20,smodelDrawSurfsEmissiveTrans);
    T6_SCENE_STAGE(21,entDrawSurfsEmissiveTrans);
    T6_SCENE_STAGE(22,smodelDrawSurfsEmissiveFX);
    T6_SCENE_STAGE(23,entDrawSurfsEmissiveFX);
    T6_SCENE_STAGE(24,fxDrawSurfsEmissive);
    T6_SCENE_STAGE(25,fxDrawSurfsEmissiveAuto);
    T6_SCENE_STAGE(26,fxDrawSurfsEmissiveDecal);
    T6_SCENE_STAGE(27,fxDrawSurfsEmissiveViewmodel);
    T6_SCENE_STAGE(28,fxDrawSurfsEmissiveSuperflare);
    T6_SCENE_STAGE(29,bspSunShadowDrawSurfs0);
    T6_SCENE_STAGE(30,smodelSunShadowDrawSurfs0);
    T6_SCENE_STAGE(31,entSunShadowDrawSurfs0);
    T6_SCENE_STAGE(32,codemeshSunShadowDrawSurfs0);
    T6_SCENE_STAGE(33,bspSunShadowDrawSurfs1);
    T6_SCENE_STAGE(34,smodelSunShadowDrawSurfs1);
    T6_SCENE_STAGE(35,entSunShadowDrawSurfs1);
    T6_SCENE_STAGE(36,codemeshSunShadowDrawSurfs1);
    T6_SCENE_STAGE(37,bspSpotShadowDrawSurfs0);
    T6_SCENE_STAGE(38,smodelSpotShadowDrawSurfs0);
    T6_SCENE_STAGE(39,entSpotShadowDrawSurfs0);
    T6_SCENE_STAGE(40,bspSpotShadowDrawSurfs1);
    T6_SCENE_STAGE(41,smodelSpotShadowDrawSurfs1);
    T6_SCENE_STAGE(42,entSpotShadowDrawSurfs1);
    T6_SCENE_STAGE(43,bspSpotShadowDrawSurfs2);
    T6_SCENE_STAGE(44,smodelSpotShadowDrawSurfs2);
    T6_SCENE_STAGE(45,entSpotShadowDrawSurfs2);
    T6_SCENE_STAGE(46,bspSpotShadowDrawSurfs3);
    T6_SCENE_STAGE(47,smodelSpotShadowDrawSurfs3);
    T6_SCENE_STAGE(48,entSpotShadowDrawSurfs3);
    T6_SCENE_STAGE(49,entDrawSurfsSonar);
    scene.invalidateShadowableLightCache=true;
}
#undef T6_SCENE_STAGE

extern "C" void qsort(void *base,size_t num,size_t width,int (*compare)(const void *,const void *));

// 140707E50  gfx_d3d/r_scene.cpp:6877 (CoDMPServer_PC 00A1F1C0)
// What a view can see: the cells its portals show, cached and sorted for the surface jobs that then start, and with
// recalculateShadows the sun shadow's two partitions around the view. The Store inlines R_DpvsGetVisibleCells and
// R_SunShadowMaps. dpvsGlob keeps pointing at the view's matrices.
void R_SetupVisibilityEarly(const GfxViewParms *viewParmsDpvs,unsigned int renderCullFlags,int recalculateShadows)
{
    R_SetupWorldSurfacesDpvs(viewParmsDpvs,renderCullFlags);
    // R_DpvsGetVisibleCells
    const unsigned int base=dpvsGlob.numCachedCells;
    dpvsGlob.cacheCells=true;
    dpvsGlob.cachedCellBase[0]=base;
    R_AddWorldSurfacesPortalWalk(viewParmsDpvs->bspCellIndex);
    const unsigned int count=dpvsGlob.numCachedCells-dpvsGlob.cachedCellBase[0];
    dpvsGlob.cacheCells=false;
    dpvsGlob.cachedCellCount[0]=count;
    for(unsigned int i=0;i<count;++i){
        const DpvsCachedCell *cell=&dpvsGlob.cachedCells[base+i];
        dpvsGlob.cellToCachedCellMap[cell->cellIndex]=cell;
    }
    qsort(&dpvsGlob.cachedCells[dpvsGlob.cachedCellBase[0]],dpvsGlob.cachedCellCount[0],sizeof(DpvsCachedCell),DpvsCachedCell::Compare);
    dpvsGlob.cellsCached=true;
    R_StartCachedDpvsBatches(0,1);
    if(recalculateShadows!=0){
        if(store_rg_sunShadowmapScale==0.0f||store_rg_sunShadowmapScale!=store_rg_sunShadowmapScale)
            R_SetupSunShadowGlobals();
        R_SetupSunShadowMaps(viewParmsDpvs,&frontEndDataOut->sunShadow);
        for(unsigned int partition=1;partition<=2;++partition)  // R_SunShadowMaps
            R_AddSunShadowSurfacesFrustumOnly(partition);
        R_FinishSunShadowMaps(1);
    }
}

extern "C" {
extern const dvar_t *store_r_filmUseTweaks;
extern const dvar_t *store_r_filmTweakEnable;
extern const dvar_t *store_r_bloomTweaks;
extern const dvar_t *store_vc_RS;
extern const dvar_t *store_vc_RE;
extern const dvar_t *store_vc_SMR;
extern const dvar_t *store_vc_SMG;
extern const dvar_t *store_vc_SMB;
extern const dvar_t *store_vc_MMR;
extern const dvar_t *store_vc_MMG;
extern const dvar_t *store_vc_MMB;
extern const dvar_t *store_vc_HMR;
extern const dvar_t *store_vc_HMG;
extern const dvar_t *store_vc_HMB;
extern const dvar_t *store_vc_FGM;
extern const dvar_t *store_vc_FSM;
extern const dvar_t *store_vc_FBM;
extern const dvar_t *store_vc_LIB;
extern const dvar_t *store_vc_LIG;
extern const dvar_t *store_vc_LIW;
extern const dvar_t *store_vc_LOB;
extern const dvar_t *store_vc_LOW;
extern const dvar_t *store_vc_RGBH;
extern const dvar_t *store_vc_RGBL;
extern const dvar_t *store_vc_YH;
extern const dvar_t *store_vc_YL;
extern const dvar_t *store_r_skyTransition;
extern const dvar_t *store_r_shaderDebugA;
extern const dvar_t *store_r_shaderDebugB;
extern const dvar_t *store_r_shaderDebugC;
extern const dvar_t *store_r_reviveFX_debug;
extern const dvar_t *store_r_reviveFX_edgeColorTemp;
extern const dvar_t *store_r_reviveFX_edgeSaturation;
extern const dvar_t *store_r_reviveFX_edgeScale;
extern const dvar_t *store_r_reviveFX_edgeContrast;
extern const dvar_t *store_r_reviveFX_edgeOffset;
extern const dvar_t *store_r_reviveFX_edgeMaskAdjust;
extern const dvar_t *store_r_reviveFX_edgeAmount;
extern const dvar_t *store_r_poisonFX_debug_enable;
extern const dvar_t *store_r_poisonFX_pulse;
extern const dvar_t *store_r_poisonFX_blurMin;
extern const dvar_t *store_r_poisonFX_blurMax;
}

// 140705C90  CoDMPServer_PC 00A15D50, CONST_SRC_CODE_SKY_TRANSITION.
// The Store specialization does not take the server's viewInfo argument.
void R_SetSkyConstants(GfxCmdBufInput *input)
{
    float debugC = Dvar_GetFloat(store_r_shaderDebugC);
    float debugB = static_cast<float>(Dvar_GetInt(store_r_shaderDebugB));
    float debugA = static_cast<float>(Dvar_GetInt(store_r_shaderDebugA));
    float *sky = input->consts[59];
    sky[0] = Dvar_GetFloat(store_r_skyTransition);
    sky[1] = debugA;
    sky[2] = debugB;
    sky[3] = debugC;
}

struct GfxSceneParms {
    unsigned char pad0[0x90];
    unsigned char film[0x110];  // GfxFilm
    GfxBloom bloom;
    unsigned char pad230[0x2C];
    GfxReviveFx reviveFx;
    unsigned char pad294[0xE20 - 0x294];
    GfxPoison poisonFx;
};
static_assert(offsetof(GfxSceneParms, reviveFx) == 0x25C && offsetof(GfxSceneParms, poisonFx) == 0xE20,
              "Store scene effects");
static_assert(offsetof(GfxViewInfo, sceneDef.floatTime) == 0x184 && offsetof(GfxViewInfo, postFxInfo) == 0x780 &&
              offsetof(GfxPoison, curAmount) == 4, "Store view effect inputs");

template <unsigned int N>
static void R_CopySceneVector(const dvar_t *dvar, float (&out)[N])
{
    for (unsigned int i = 0; i < N; ++i)
        out[i] = dvar ? dvar->current.vector[i] : 0.0f;
}

// 140704D10  CoDMPServer_PC 00A14810
void R_SetReviveFx(GfxViewInfo *viewInfo, const GfxSceneParms *sceneParms)
{
    GfxReviveFx &fx = static_cast<GfxPostFxInfo *>(viewInfo->postFxInfo)->reviveFx;
    if (!Dvar_GetBool(store_r_reviveFX_debug)) {
        fx = sceneParms->reviveFx;
        return;
    }
    fx.enabled = true;
    fx.reviveEdgeColorTemp = Dvar_GetFloat(store_r_reviveFX_edgeColorTemp);
    fx.reviveEdgeSaturation = Dvar_GetFloat(store_r_reviveFX_edgeSaturation);
    R_CopySceneVector(store_r_reviveFX_edgeScale, fx.reviveEdgeScale);
    R_CopySceneVector(store_r_reviveFX_edgeContrast, fx.reviveEdgeContrast);
    R_CopySceneVector(store_r_reviveFX_edgeOffset, fx.reviveEdgeOffset);
    fx.reviveEdgeMaskAdjust = Dvar_GetFloat(store_r_reviveFX_edgeMaskAdjust);
    fx.reviveEdgeAmount = Dvar_GetFloat(store_r_reviveFX_edgeAmount);
}

// 140704F60  CoDMPServer_PC 00A14CA0
void R_SetPoisonFx(GfxViewInfo *viewInfo, const GfxSceneParms *sceneParms)
{
    GfxPostFxInfo *post = static_cast<GfxPostFxInfo *>(viewInfo->postFxInfo);
    post->poisonFx = sceneParms->poisonFx;
    if (Dvar_GetBool(store_r_poisonFX_debug_enable))
        post->poisonFx.curAmount = 1.0f;
    else if (!(post->poisonFx.curAmount > 0.0f))
        return;

    float pulse = Dvar_GetFloat(store_r_poisonFX_pulse) - 1.0f;
    // B1229: the smoothstep input has no upper clamp.
    float t = pulse > 0.0f ? pulse : 0.0f;
    float blend = t * ((3.0f - t * 2.0f) * t);
    float base = Dvar_GetFloat(store_r_poisonFX_blurMin);
    float range = Dvar_GetFloat(store_r_poisonFX_blurMax) - base;
    float time = viewInfo->sceneDef.floatTime;
    float blur0 = (sinf(time * 1.3089969158172607f) + 1.0f) * 0.5f * range + base;
    float blur1 = (sinf(time * 2.6179938316345215f) + 1.0f) * 0.5f * range + base;
    post->blurRadius = (blur0 * (1.0f - blend) + blur1 * blend) * post->poisonFx.curAmount;
}

struct GfxExposureVolume {
    unsigned int control;
    float exposure;
    float luminanceIncreaseScale;
    float luminanceDecreaseScale;
    float featherRange;
    float featherAdjust;
};
struct GfxVolumePlane {
    vec4_t plane;
};
static_assert(sizeof(GfxExposureVolume) == 24 && offsetof(GfxExposureVolume, exposure) == 4 &&
              sizeof(GfxVolumePlane) == 16 && offsetof(GfxWorld, sunParse.initWorldSun[0].exposure) == 0xD8,
              "Store exposure parameters");

// 140703FD0  CoDMPServer_PC 00A13640
int R_CheckExposureVolumes(vec3_t &origin, float &feather)
{
    for (unsigned int i = 0; i < store_world->exposureVolumeCount; ++i) {
        unsigned int control = store_world->exposureVolumes[i].control;
        unsigned int firstPlane = control >> 16;
        unsigned int planeCount = ((control >> 8) & 255) + 1;
        unsigned int j;
        for (j = 0; j < planeCount; ++j) {
            const float *p = store_world->exposureVolumePlanes[firstPlane + j].plane.v;
            float d = (p[1] * origin[1] + p[0] * origin[0]) + (p[2] * origin[2] + p[3]);
            if (d > 0.0f)
                break;
            // B1230: accepted planes of rejected volumes still affect feather.
            feather = feather < d ? feather : d;
        }
        if (j == planeCount)
            return static_cast<int>(i);
    }
    return -1;
}

// Store refdef_t fields used by the exposure, world fog and LUT volume initializers.
struct refdef_t {
    unsigned char pad0[0x34];
    vec3_t vieworg;
    unsigned char pad40[0x28];
    int frametime;
    unsigned char pad6C[0x16E04 - 0x6C];
    int playerTeleported;
    unsigned char pad16E08[0x10];
    float exposure;
    float linearExposure;
    unsigned short exposureMode;
    unsigned short worldFogMode;
    vec3_t worldFogVolumeEntryPosition;
    short newWorldFogVolumeId;
    short oldWorldFogVolumeId;
    int worldFogVolumeTimeStamp;
    unsigned char pad16E38[0x88];
    short worldFogModifierVolumeId;
    int worldFogModifierTimeStamp;
    float worldFogModifierTimeScale;
    float worldFogModifierScaleD;
    float worldFogModifierScaleH;
    vec4_t worldFogModifierColorA;
    unsigned char pad16EE4[0x18];
    vec3_t worldFogVolumeLastViewOrg;
    unsigned short lutBankMask;
    short lutScriptIndex;
    short newLutVolumeId;
    short oldLutVolumeId;
    int lutVolumeTimeStamp;
    float lutBlendWeights[32];
};
static_assert(offsetof(refdef_t, vieworg) == 0x34 && offsetof(refdef_t, exposure) == 0x16E18 &&
              offsetof(refdef_t, worldFogMode) == 0x16E22 && offsetof(refdef_t, newWorldFogVolumeId) == 0x16E30 &&
              offsetof(refdef_t, worldFogModifierVolumeId) == 0x16EC0 &&
              offsetof(refdef_t, worldFogModifierColorA) == 0x16ED4 &&
              offsetof(refdef_t, worldFogVolumeLastViewOrg) == 0x16EFC && offsetof(refdef_t, lutBlendWeights) == 0x16F14,
              "Store refdef modifier volume state");

// 1407040D0  CoDMPServer_PC 00A13980
void R_InitModifierVolumes(refdef_t *refdef)
{
    float feather = 0.0f;  // Only the returned volume index is used here.
    int id = R_CheckExposureVolumes(refdef->vieworg, feather);
    refdef->exposure = id == -1 ? store_world->sunParse.initWorldSun[0].exposure : store_world->exposureVolumes[id].exposure;
    refdef->worldFogVolumeTimeStamp = 0;
    refdef->worldFogModifierVolumeId = -1;
    refdef->worldFogMode = 1;
    refdef->worldFogModifierTimeStamp = 0;
    refdef->newWorldFogVolumeId = -1;
    refdef->oldWorldFogVolumeId = -1;
    refdef->worldFogModifierTimeScale = 1.0f;
    refdef->worldFogModifierScaleD = 1.0f;
    refdef->worldFogModifierScaleH = 1.0f;
    for (int i = 0; i < 4; ++i)
        refdef->worldFogModifierColorA.v[i] = 1.0f;
    refdef->worldFogVolumeLastViewOrg = refdef->vieworg;
    refdef->lutBankMask = 1;
    refdef->lutScriptIndex = -1;
    refdef->newLutVolumeId = -1;
    refdef->oldLutVolumeId = -1;
    refdef->lutVolumeTimeStamp = 0;
    refdef->lutBlendWeights[0] = 1.0f;
    for (int i = 1; i < 32; ++i)
        refdef->lutBlendWeights[i] = 0.0f;
}

static_assert(offsetof(GfxSceneParms, bloom) == 0x1A0 && offsetof(GfxSceneParms, film) == 0x90 &&
              offsetof(GfxPostFxInfo, filmEnabled) == 0x24 && offsetof(GfxPostFxInfo, flameFx) == 0x134,
              "Store film and bloom");

// 1407059D0  CoDMPServer_PC 00A153B0
void R_SetBloomInfo(GfxViewInfo *viewInfo, const GfxSceneParms *sceneParms)
{
    GfxBloom &bloom = static_cast<GfxPostFxInfo *>(viewInfo->postFxInfo)->bloom;
    if (!Dvar_GetBool(store_r_bloomTweaks)) {
        bloom = sceneParms->bloom;
        return;
    }
    R_CopySceneVector(store_vc_LIB, bloom.visBloomLevelsRGBYInB);
    R_CopySceneVector(store_vc_LIG, bloom.visBloomLevelsRGBYInG);
    R_CopySceneVector(store_vc_LIW, bloom.visBloomLevelsRGBYInW);
    R_CopySceneVector(store_vc_LOB, bloom.visBloomLevelsRGBYOutB);
    R_CopySceneVector(store_vc_LOW, bloom.visBloomLevelsRGBYOutW);
    R_CopySceneVector(store_vc_RGBH, bloom.visBloomRGBHi);
    R_CopySceneVector(store_vc_RGBL, bloom.visBloomRGBLo);
    R_CopySceneVector(store_vc_YH, bloom.visBloomYHi);
    R_CopySceneVector(store_vc_YL, bloom.visBloomYLo);
}

struct GfxLutVolume {
    vec3_t mins;
    unsigned int control;
    vec3_t maxs;
    float lutTransitionTime;
    unsigned int lutIndex;
};
static_assert(sizeof(GfxLutVolume) == 0x24 && offsetof(GfxLutVolume, control) == 0xC &&
              offsetof(GfxLutVolume, lutTransitionTime) == 0x1C && offsetof(GfxLutVolume, lutIndex) == 0x20,
              "Store LUT volume");
static_assert(offsetof(refdef_t, frametime) == 0x68 && offsetof(refdef_t, playerTeleported) == 0x16E04 &&
              offsetof(refdef_t, lutBankMask) == 0x16F08 && offsetof(GfxViewInfo, lutScriptIndex) == 0xC5E,
              "Store LUT state");

// Inlined in R_SetFilmInfo in Store. CoDMPServer_PC 00A14E60.
static short R_TestLutVolumes(const float *origin, unsigned short bankMask)
{
    for (unsigned int i = 0; i < store_world->lutVolumeCount; ++i) {
        unsigned int control = store_world->lutVolumes[i].control;
        if (!(control & bankMask))
            continue;
        unsigned int firstPlane = control >> 16;
        unsigned int planeCount = ((control >> 8) & 255) + 1;
        unsigned int j;
        for (j = 0; j < planeCount; ++j) {
            const float *p = store_world->lutVolumePlanes[firstPlane + j].plane.v;
            float d = (p[1] * origin[1] + p[0] * origin[0]) + (p[2] * origin[2] + p[3]);
            if (d > 0.0f)
                break;
        }
        if (j == planeCount)
            return static_cast<short>(i);
    }
    return -1;
}

static short R_LutIndex(short volume)
{
    return volume == -1 ? 0 : static_cast<short>(store_world->lutVolumes[volume].lutIndex & 31);
}

// 1407051E0  CoDMPServer_PC 00A14F30
void R_SetFilmInfo(GfxViewInfo *viewInfo, const GfxSceneParms *sceneParms, refdef_t *refdef)
{
    GfxPostFxInfo *post = static_cast<GfxPostFxInfo *>(viewInfo->postFxInfo);
    if (!Dvar_GetBool(store_r_filmUseTweaks)) {
        memcpy(&post->filmEnabled, sceneParms->film, sizeof(sceneParms->film));
    } else {
        post->filmEnabled = Dvar_GetBool(store_r_filmTweakEnable);
        R_CopySceneVector(store_vc_RS, post->visColorRangeS);
        R_CopySceneVector(store_vc_RE, post->visColorRangeE);
        R_CopySceneVector(store_vc_SMR, post->visColorShadowMatrixR);
        R_CopySceneVector(store_vc_SMG, post->visColorShadowMatrixG);
        R_CopySceneVector(store_vc_SMB, post->visColorShadowMatrixB);
        R_CopySceneVector(store_vc_MMR, post->visColorMidtoneMatrixR);
        R_CopySceneVector(store_vc_MMG, post->visColorMidtoneMatrixG);
        R_CopySceneVector(store_vc_MMB, post->visColorMidtoneMatrixB);
        R_CopySceneVector(store_vc_HMR, post->visColorHilightMatrixR);
        R_CopySceneVector(store_vc_HMG, post->visColorHilightMatrixG);
        R_CopySceneVector(store_vc_HMB, post->visColorHilightMatrixB);
        R_CopySceneVector(store_vc_FGM, post->visColorFinalGamma);
        R_CopySceneVector(store_vc_FSM, post->visColorFinalSaturation);
        R_CopySceneVector(store_vc_FBM, post->visColorFinalBlend);
    }

    short id = R_TestLutVolumes(viewInfo->viewParms.origin, refdef->lutBankMask);
    float *weights = refdef->lutBlendWeights;
    if (refdef->playerTeleported) {
        refdef->oldLutVolumeId = id;
        refdef->newLutVolumeId = id;
        for (int i = 0; i < 32; ++i)
            weights[i] = 0.0f;
        weights[R_LutIndex(id)] = 1.0f;
    } else {
        if (refdef->newLutVolumeId != id) {
            refdef->oldLutVolumeId = refdef->newLutVolumeId;
            refdef->newLutVolumeId = id;
        }
        short transition = id == -1 ? refdef->oldLutVolumeId : id;
        float rate = transition == -1 ? 0.0f : store_world->lutVolumes[transition].lutTransitionTime;
        if (rate == 0.0f || rate != rate)
            rate = 0.256f;
        float delta = static_cast<float>(refdef->frametime) * rate;
        weights[R_LutIndex(id)] += delta + delta;
        for (int i = 0; i < 32; ++i) {
            float w = weights[i] - delta;
            weights[i] = !(w >= 0.0f) ? 0.0f : w < 1.0f ? w : 1.0f;
        }
    }

    short a = R_LutIndex(refdef->oldLutVolumeId);
    short b = R_LutIndex(refdef->newLutVolumeId);
    float blend = weights[a];
    float total = blend + weights[b];
    if (total > 0.0f) {
        float t = blend / total;
        blend = (3.0f - (t + t)) * (t * t);
    }
    post->lutBlendWeights[0] = blend;
    post->lutBlendWeights[1] = 1.0f - blend;
    post->lutA = a;
    post->lutB = b;
    viewInfo->lutScriptIndex = refdef->lutScriptIndex;
}

extern "C" {
extern const dvar_t *store_sm_sunShadowScale;
extern unsigned short store_sunShadowMapResolution;  // name made up, set to 1024 << quality at 14071D7BE
// Adjacent rg fields in PDB order, straddling store_rg_sunShadowmapScale.
extern int store_rg_sunShadowFull;
extern float store_rg_sunShadowmapScaleNum;
extern unsigned int store_rg_sunShadowSize;
extern float store_rg_sunShadowPartitionRatio;
}

// 140708170  CoDMPServer_PC 00A1AD10
void R_SetupSunShadowGlobals()
{
    store_rg_sunShadowFull = 1;
    float requested = Dvar_GetFloat(store_sm_sunShadowScale);
    unsigned int numerator = 1;
    unsigned int denominator = 1;
    float bestError = 1.0f;
    // Approximate the scale with a small fraction. A tie keeps the smaller denominator.
    for (unsigned int d = 1; d <= 10; ++d) {
        unsigned int n = static_cast<unsigned int>(Store_FloorToInt(static_cast<float>(d) * requested + 0.5f));
        float error = __builtin_fabsf(static_cast<float>(n) / static_cast<float>(d) - requested);
        if (!(error >= bestError)) {
            bestError = error;
            numerator = n;
            denominator = d;
        }
    }
    float scale = static_cast<float>(numerator) / static_cast<float>(denominator);
    store_rg_sunShadowmapScaleNum = static_cast<float>(numerator);
    store_rg_sunShadowmapScale = scale;
    // B1231: a missing dvar yields a zero scale, outside its registered range.
    store_rg_sunShadowPartitionRatio = 4.0f / scale;
    float size = static_cast<float>(store_sunShadowMapResolution) * scale;
    store_rg_sunShadowSize = static_cast<unsigned int>(-Store_FloorToInt(-size));
}

struct DrawSurfListInfoSetup {
    int drawlist;
    int baseTechType;
    int cameraView;
    int depthHackList;
    int occlusionReportsMode;
};
extern const DrawSurfListInfoSetup s_drawSurfListInfoSetup[23];
static_assert(sizeof(DrawSurfListInfoSetup) == 20 && offsetof(DrawSurfListInfoSetup, baseTechType) == 4 &&
              offsetof(DrawSurfListInfoSetup, cameraView) == 8 && sizeof(GfxDrawSurfListInfo) == 0x38 &&
              offsetof(GfxDrawSurfListInfo, occlusionReportsMode) == 0x28 &&
              offsetof(GfxDrawMethod, baseTechType) == 4 && offsetof(GfxDrawMethod, emissiveTechType) == 5,
              "Store draw list setup");

// 1407078A0  CoDMPServer_PC 00A1A3F0
void R_SetupDrawSurfListInfos(const int *const infolist, int count, GfxViewInfo *viewInfo, const GfxViewParms *viewParmsDraw)
{
    for (int i = 0; i < count; ++i) {
        const DrawSurfListInfoSetup &setup = s_drawSurfListInfoSetup[infolist[i]];
        GfxDrawSurfListInfo &info = viewInfo->drawList[setup.drawlist];
        memset(&info, 0, sizeof(info));
        switch (setup.baseTechType) {
        case -2: info.baseTechType = gfxDrawMethod.emissiveTechType; break;
        case -1: info.baseTechType = gfxDrawMethod.baseTechType; break;
        case 255: info.baseTechType = gfxDrawMethod.baseTechType == 4 ? 255 : gfxDrawMethod.baseTechType; break;
        default: info.baseTechType = static_cast<unsigned char>(setup.baseTechType); break;
        }
        info.viewInfo = viewInfo;
        info.disableAllShadowTech = viewInfo->isExtraCamera;
        for (int j = 0; j < 4; ++j)
            info.viewOrigin[j] = viewParmsDraw->origin[j];
        info.cameraView = setup.cameraView;
        info.occlusionReportsMode = 0;
    }
}

static_assert(offsetof(GfxBackEndData, drawSurfCount) == 0x4A6D9C, "Store backend draw count");

// 1407079C0  CoDMPServer_PC 00A1A540
void R_SplitAndMergeDrawLists(GfxViewInfo *viewInfo, unsigned int source, unsigned int sortkey,
                              unsigned int destination, GfxBackEndData *data)
{
    GfxDrawSurfListInfo &src = viewInfo->drawList[source];
    unsigned int count = src.drawSurfCount;
    // The Store build specializes the server sortkey argument to 56.
    (void)sortkey;
    while (count && (src.drawSurfs[count - 1] >> 58) >= 56)
        --count;
    unsigned int suffixCount = src.drawSurfCount - count;
    src.drawSurfCount = count;
    if (!suffixCount)
        return;

    GfxDrawSurfListInfo &dst = viewInfo->drawList[destination];
    const unsigned long long *suffix = src.drawSurfs + count;
    if (!dst.drawSurfCount) {
        dst.drawSurfs = suffix;
        dst.drawSurfCount = suffixCount;
        return;
    }

    // B1232: each copy has its own capacity check. Overflow drops that entire run.
    int first = data->drawSurfCount;
    auto append = [data](const unsigned long long *surfs, unsigned int n) {
        int end = data->drawSurfCount + static_cast<int>(n);
        if (end <= 0x8000) {
            memcpy(data->drawSurfs + data->drawSurfCount, surfs, n * sizeof(*surfs));
            data->drawSurfCount = end;
        }
    };
    append(suffix, suffixCount);
    append(dst.drawSurfs, dst.drawSurfCount);
    R_SortDrawSurfs(data->drawSurfs + first, data->drawSurfCount - first);
    dst.drawSurfs = data->drawSurfs + first;
    dst.drawSurfCount = data->drawSurfCount - first;
}

static_assert(offsetof(GfxScene, cachedShadowableLightIsUsed) == 0xDE300 &&
              offsetof(GfxBackEndData, viewInfoIndex) == 0x4BEA50, "Store cached shadowable lights");

// 140707D70  CoDMPServer_PC 00A1A900
void R_UpdateCachedLightUsage()
{
    for (int i = 0; i < 255; ++i)
        scene.cachedShadowableLightIsUsed[frontEndDataOut->viewInfoIndex][i] = scene.shadowableLightIsUsed[i];
    scene.invalidateShadowableLightCache = false;
}
#endif
