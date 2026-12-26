// gfx_d3d/rb_postfx.cpp, Store MP and Zombies
#define T6_SOURCE "gfx_d3d/rb_postfx.cpp"
#if defined(T6_STORE) && !defined(T6_STORE_SP)
#include "gfx_d3d/rb_postfx_local.h"

extern "C" {
extern const dvar_t *store_r_flameScaler;
extern const dvar_t *store_r_poisonFX_pulse;
extern const dvar_t *store_r_poisonFX_dvisionX;
}

// Three effects share the atlas dimensions, elapsed fraction and distortion constants.
static void Store_CompositeFx(const GfxViewInfo *viewInfo,const GfxCompositeFx &fx,const Material *material,bool flame)
{
    const int columns=material->textureAtlasColumnCount;
    const int rows=material->textureAtlasRowCount;
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,80,static_cast<float>(columns),static_cast<float>(rows),
                             static_cast<float>(rows*columns),fx.frameRate);
    float elapsed=0.0f;
    if(fx.duration!=0){
        const unsigned int remaining=static_cast<unsigned int>(fx.startMSec)-fx.currentTime+fx.duration;
        const float fraction=1.0f-static_cast<float>(static_cast<int>(remaining))/static_cast<float>(fx.duration);
        if(fraction>0.0f) elapsed=fraction<1.0f?fraction:1.0f;
    }
    if(flame){
        // B0491: 1 lets the clock run. Every other ordered value overrides it, including 0 for a missing dvar.
        const float scaler=Store_DvarFloatOrZero(store_r_flameScaler);
        if(scaler<1.0f||scaler>1.0f){
            elapsed=1.0f-Store_DvarFloatOrZero(store_r_flameScaler);
        }
    }
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,84,elapsed,0.0f,0.0f,0.0f);
    const float scaleY=fx.distortionScale[1];
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,78,fx.distortionScale[0],scaleY,
                             scaleY>0.0f?1.0f/scaleY:0.0f,fx.distortionMagnitude);
    RB_Filter(material,viewInfo);
}

// 140760070  Xbox 360 MAP: RB_FlameFX 82CD2EE0
void RB_FlameFX(const GfxViewInfo *viewInfo)
{
    gfxCmdBufSourceState.input.codeImages[8]=store_renderTargets[7].image;
    Store_SetPassTarget(2);
    const GfxPostFxInfo *const postFx=static_cast<const GfxPostFxInfo *>(viewInfo->postFxInfo);
    Store_CompositeFx(viewInfo,postFx->flameFx,rgp.permapAssets.flameThrowerFXMaterial,true);
}

// 140760360  Xbox 360 MAP: RB_ElectrifiedFX 82CD30D0
void RB_ElectrifiedFX(const GfxViewInfo *viewInfo)
{
    gfxCmdBufSourceState.input.codeImages[8]=store_renderTargets[7].image;
    Store_SetPassTarget(2);
    const GfxPostFxInfo *const postFx=static_cast<const GfxPostFxInfo *>(viewInfo->postFxInfo);
    Store_CompositeFx(viewInfo,postFx->electrifiedFx,rgp.permapAssets.electrifiedFXMaterial,false);
}

// 1407605A0  Xbox 360 MAP: RB_TransportedFX 82CD3290
void RB_TransportedFX(const GfxViewInfo *viewInfo)
{
    gfxCmdBufSourceState.input.codeImages[8]=store_renderTargets[7].image;
    Store_SetPassTarget(4);
    const GfxPostFxInfo *const postFx=static_cast<const GfxPostFxInfo *>(viewInfo->postFxInfo);
    Store_CompositeFx(viewInfo,postFx->transportedFx,rgp.permapAssets.transportedFXMaterial,false);
}

// 14075F5A0  Xbox 360 MAP: RB_PoisonFX 82CD2658
void RB_PoisonFX(const GfxViewInfo *viewInfo)
{
    Store_SetPassTarget(2);
    const GfxPostFxInfo *const postFx=static_cast<const GfxPostFxInfo *>(viewInfo->postFxInfo);
    const float pulse=Store_DvarFloatOrZero(store_r_poisonFX_pulse)-1.0f;
    const float t=pulse>0.0f?pulse:0.0f;
    const float fast=(3.0f-(t+t))*(t*t);
    const float slow=1.0f-fast;
    const float time=viewInfo->sceneDef.floatTime;
    const float xFast=time*0.62831855f;
    const float xSlow=time*0.31415927f;
    const float x=(sinf(xFast+xFast)*0.2f*fast+sinf(xSlow+xSlow)*0.2f*slow)*postFx->poisonFx.curAmount;
    const float yFast=time*0.74357224f;
    const float ySlow=time*0.37178612f;
    const float y=(sinf(yFast+yFast+1.5707964f)*-0.15f*fast+
                   sinf(ySlow+ySlow+1.5707964f)*-0.15f*slow)*postFx->poisonFx.curAmount;
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,107,x,y,0.5f/(1.0f-x),0.5f/(1.0f-y));

    const float offset=Store_DvarFloatOrZero(store_r_poisonFX_dvisionX);
    const float sceneTime=viewInfo->sceneDef.floatTime;
    const float quarter=sceneTime*0.25f;
    const float half=sceneTime*0.5f;
    const float slowPulse=(static_cast<int>(quarter)&1)?0.0f:sinf(quarter*3.1415927f)*3.25f;
    const float fastPulse=(static_cast<int>(half)&1)?0.0f:sinf(half*3.1415927f)*3.75f;
    const float angle=sceneTime*0.2617994f;
    const float pixels=cosf(angle+angle)*1.25f+(slow*slowPulse+fastPulse*fast+offset);
    const GfxQuadMeshData *const mesh=static_cast<const GfxQuadMeshData *>(viewInfo->fullSceneViewMesh);
    const float shift=(pixels/mesh->width)*postFx->poisonFx.curAmount; // B0492: unchecked width
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,108,shift+0.5f,0.5f,0.5f-shift,0.5f);
    RB_Filter(rgp.poisonFXMaterial,viewInfo);
}
#endif
