// gfx_d3d/r_rendercmds.cpp, Store build (t6mp_msstore, t6zm_msstore): R_UpdateFrontEndDvarOptions, which R_BeginFrame
// (14071D9F0) calls each frame on the main thread to act on the renderer dvars changed since the last. The Vulkan
// renderer compiles it too (enhanced/gfx_vk/r_front_end_dvars.cpp), with its own release of a target's view.
#define T6_SOURCE "gfx_d3d/r_rendercmds.cpp"
#if defined(T6_STORE) && (!defined(T6_EXPLICIT) || defined(T6_RELEASE_TARGET_VIEW))
#include "gfx_d3d/r_store_local.h"
#include "gfx_d3d/r_image_memory.h"
#include "gfx_d3d/r_render_target_create.h"
#include <stdlib.h>

#ifndef T6_RELEASE_TARGET_VIEW
#define T6_RELEASE_TARGET_VIEW(view) IUnknown_Release(view)
#endif

extern const dvar_t *store_r_lightTweakAmbient;
extern const dvar_t *store_r_lightTweakSunLight;
extern const dvar_t *store_r_lightTweakAmbientColor;
extern const dvar_t *store_r_lightTweakSunColor;
extern const dvar_t *store_r_lightTweakSunDiffuseColor;
extern const dvar_t *store_r_lightTweakSunDirection;
extern const dvar_t *store_r_sun_from_dvars;
extern const dvar_t *store_r_highLodDist;
extern const dvar_t *store_r_mediumLodDist;
extern const dvar_t *store_r_lowLodDist;
extern const dvar_t *store_r_lowestLodDist;
extern const dvar_t *store_r_showMissingLightGrid;
extern const dvar_t *store_r_fullbright;
extern const dvar_t *store_r_debugPerformance;
extern const dvar_t *store_sm_sunQuality;
extern const dvar_t *store_sm_spotQuality;
extern const dvar_t *store_r_outdoorFeather;
extern const dvar_t *r_forceLod;
extern const dvar_t *r_debugShader;
void R_SyncRenderThread();
void R_UpdateLightsFromDvars();             // 1407393B0
void R_SetSunFromDvars(sunflare_t *sun);    // 140763B10
void R_SetDefaultLitTechTypes();                    // 140757D70, R_InitDrawMethod inlined around it

// R_CheckDvarModified, inlined
static bool CheckDvarModified(const dvar_t *dvar)
{
    if(dvar==nullptr||!dvar->modified)
        return false;
    const_cast<dvar_t *>(dvar)->modified=false;
    return true;
}

static bool Modified(const dvar_t *dvar) { return dvar!=nullptr&&dvar->modified; }

// R_SetTestLods reads the distances and, in the Store build, does nothing with them
static void ReadFloat(const dvar_t *dvar)
{
    if(dvar!=nullptr&&dvar->type!=DVAR_TYPE_FLOAT&&dvar->type!=DVAR_TYPE_INT)
        (void)atof(dvar->current.string);
}

// R_ResizeSunShadowmapRenderTarget_PC and R_ResizeSpotShadowmapRenderTarget_PC, inlined: the target made again at the
// quality's size. Its views go first, then its image, then the record is cleared.
static void ResizeShadowmap(StoreRenderTarget *target,int index,unsigned short width,unsigned short height)
{
    if(target->colorView!=nullptr)
        T6_RELEASE_TARGET_VIEW(target->colorView);
    if(target->depthView!=nullptr)
        T6_RELEASE_TARGET_VIEW(target->depthView);
    if(target->image!=nullptr)
        Image_Release(target->image);
    memset(target,0,sizeof(*target));
    Store_ImageSetupRenderTarget(index,width,height,0x28,0,target);
    Store_ImageTrackMemory(target->image,3,0x28,width,height,1);
}

// 14071D4D0 (ZM 14071B080)  gfx_d3d/r_rendercmds.cpp:2618
void R_UpdateFrontEndDvarOptions()
{
    if(store_world!=nullptr){
        // R_LightTweaksModified: each is asked, so each is cleared
        bool modified=CheckDvarModified(store_r_lightTweakAmbient);
        modified|=CheckDvarModified(store_r_lightTweakSunLight);
        modified|=CheckDvarModified(store_r_lightTweakAmbientColor);
        modified|=CheckDvarModified(store_r_lightTweakSunColor);
        modified|=CheckDvarModified(store_r_lightTweakSunDiffuseColor);
        modified|=CheckDvarModified(store_r_lightTweakSunDirection);
        if(modified)
            R_UpdateLightsFromDvars();
    }
    if(store_r_sun_from_dvars!=nullptr&&Dvar_GetBool(store_r_sun_from_dvars)&&store_world!=nullptr)
        R_SetSunFromDvars(&store_world->sun);
    const int forceLod=r_forceLod!=nullptr?Dvar_GetInt(r_forceLod):0;
    if(forceLod==(r_forceLod!=nullptr?r_forceLod->reset.integer:0)){
        ReadFloat(store_r_highLodDist);
        ReadFloat(store_r_mediumLodDist);
        ReadFloat(store_r_lowLodDist);
        ReadFloat(store_r_lowestLodDist);
    }
    if(CheckDvarModified(store_r_showMissingLightGrid)){
        R_SyncRenderThread();
        R_ResetModelLighting();
    }
    if(Modified(store_r_fullbright)||Modified(r_debugShader)||Modified(store_r_debugPerformance)){
        const_cast<dvar_t *>(store_r_fullbright)->modified=false;
        const_cast<dvar_t *>(r_debugShader)->modified=false;
        const_cast<dvar_t *>(store_r_debugPerformance)->modified=false;
        R_SyncRenderThread();
        gfxDrawMethod.drawScene=3;
        gfxDrawMethod.baseTechType=4;
        gfxDrawMethod.emissiveTechType=3;
        R_SetDefaultLitTechTypes();
    }
    if(Modified(store_sm_sunQuality)){
        R_SyncRenderThread();
        const_cast<dvar_t *>(store_sm_sunQuality)->modified=false;
        const unsigned short size=static_cast<unsigned short>(0x400u<<(Dvar_GetInt(store_sm_sunQuality)&31));
        DX(sunShadowPartition)=size;
        ResizeShadowmap(&store_renderTargets[15],0,size,static_cast<unsigned short>(size+size));
    }
    if(Modified(store_sm_spotQuality)){
        R_SyncRenderThread();
        const_cast<dvar_t *>(store_sm_spotQuality)->modified=false;
        const unsigned short size=static_cast<unsigned short>(0x200u<<(Dvar_GetInt(store_sm_spotQuality)&31));
        DX(spotShadowPartition)=size;
        ResizeShadowmap(&store_renderTargets[16],1,static_cast<unsigned short>(size+size),
            static_cast<unsigned short>(size+size));
    }
    if(CheckDvarModified(store_r_outdoorFeather)){
        const dvar_t *const dvar=store_r_outdoorFeather;
        const float feather=dvar->type==DVAR_TYPE_FLOAT?dvar->current.value:
            dvar->type==DVAR_TYPE_INT?static_cast<float>(dvar->current.integer):static_cast<float>(atof(dvar->current.string));
        for(float &lane:gfxCmdBufInput.consts[0x3a])
            lane=feather;
    }
    gfxCmdBufInput.codeImages[9]=store_renderTargets[6].image;
}
#endif
