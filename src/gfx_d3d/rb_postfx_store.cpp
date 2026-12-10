// gfx_d3d/rb_postfx.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// The functions are known from the Xbox 360 client's MAP (rb_postfx.obj).
#define T6_SOURCE "gfx_d3d/rb_postfx.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"
#include <math.h>

void RB_SetVisionSetColorCorrection(const GfxViewInfo *viewInfo);  // 14075AF50
extern const dvar_t *store_vc_LUT;
extern const dvar_t *store_exp_softclip;

// R_UpdateCodeConstant as the Store inlines it: the constant is rewritten, and its version moved on, unless it
// already holds the value. The test is ucomiss / jne, so a NaN in the stored value counts as equal.
static void Store_UpdateCodeConstant(GfxCmdBufSourceState *source,unsigned int constant,float x,float y,float z,float w)
{
    const float *const value=source->input.consts[constant];
    if(value[0]<x||value[0]>x||value[1]<y||value[1]>y||value[2]<z||value[2]>z||value[3]<w||value[3]>w){
        ++source->constVersions[constant];
        source->input.consts[constant][0]=x;
        source->input.consts[constant][1]=y;
        source->input.consts[constant][2]=z;
        source->input.consts[constant][3]=w;
    }
}

// With more than one GPU a target that was just bound is cleared the first time, so no frame depends on another GPU's
// copy of it (inlined after R_SetRenderTarget in these passes).
static void Store_ClearTargetOnceForMultiGpu(unsigned char target,ID3D11DeviceContext *const *deviceSlot)
{
    if(DX(gpuCount)>=2&&*reinterpret_cast<unsigned char *>(&store_renderTargets[target].tail)==0){
        float zeroColor[4]={0.0f,0.0f,0.0f,0.0f};
        ID3D11DeviceContext *const device=*deviceSlot;
        T6_COM_CALL(device,50,void(WINAPI *)(void *,void *,const float *),store_renderTargets[target].colorView,zeroColor);  // ClearRenderTargetView
        *reinterpret_cast<unsigned char *>(&store_renderTargets[target].tail)=1;
    }
}

// 14075BE80  gfx_d3d/rb_postfx.cpp (Xbox 360 client MAP: RB_CreateVisionLut 82CD1F78)
// Renders the frame's colour lookup table: two rows of the map's LUT atlas (film's lutA and lutB, or the script's or
// vc_LUT's choice), blended by film's weights into render target 45, which the final pass then samples. The
// soft-clip constants for that pass are set last.
void RB_CreateVisionLut(const GfxViewInfo *viewInfo)
{
    if(store_world->lutMaterial==nullptr){
        store_world->lutMaterial=rgp.createLut2dv;
    }
    RB_SetVisionSetColorCorrection(viewInfo);
    // the atlas holds one 32-pixel row per LUT
    const unsigned short lutCount=static_cast<unsigned short>(store_world->lutMaterial->textureTable[0].image->height>>5);
    const int lut=store_vc_LUT!=nullptr?Dvar_GetInt(store_vc_LUT):0;
    unsigned short first,second;
    if(lut!=0){
        if(lut<0){
            Store_UpdateCodeConstant(&gfxCmdBufSourceState,120,0.0f,0.0f,0.0f,1.0f);
        }
        const int index=lut<0?static_cast<int>(0u-static_cast<unsigned int>(lut)):lut;
        if(index>static_cast<int>(lutCount)){
            Dvar_SetIntFromSource(store_vc_LUT,lutCount,DVAR_SOURCE_INTERNAL);
        }
        first=second=static_cast<unsigned short>(index-1);
    }else{
        const GfxPostFxInfo *const postFx=static_cast<const GfxPostFxInfo *>(viewInfo->postFxInfo);
        first=static_cast<unsigned short>(postFx->lutA);
        second=static_cast<unsigned short>(postFx->lutB);
        if(viewInfo->lutScriptIndex>=0){
            first=second=static_cast<unsigned short>(viewInfo->lutScriptIndex);
        }
    }
    const int last=static_cast<int>(lutCount)-1;
    if(static_cast<int>(first)>last){
        first=static_cast<unsigned short>(last);
    }
    if(static_cast<int>(second)>last){
        second=static_cast<unsigned short>(last);
    }
    const float rowSize=1.0f/static_cast<float>(static_cast<int>(lutCount));
    const GfxPostFxInfo *const postFx=static_cast<const GfxPostFxInfo *>(viewInfo->postFxInfo);
    gfxCmdBufSourceState.input.consts[121][0]=postFx->lutBlendWeights[0];
    gfxCmdBufSourceState.input.consts[121][1]=postFx->lutBlendWeights[1];
    gfxCmdBufSourceState.input.consts[121][2]=postFx->lutBlendWeights[2];
    gfxCmdBufSourceState.input.consts[121][3]=postFx->lutBlendWeights[3];
    ++gfxCmdBufSourceState.constVersions[121];
    gfxCmdBufSourceState.input.consts[122][0]=rowSize;
    gfxCmdBufSourceState.input.consts[122][3]=0.0f;
    ++gfxCmdBufSourceState.constVersions[122];
    gfxCmdBufSourceState.input.consts[122][1]=static_cast<float>(static_cast<int>(first))*rowSize;
    gfxCmdBufSourceState.input.consts[122][2]=static_cast<float>(static_cast<int>(second))*rowSize;
    // R_SetRenderTargetSize and R_SetRenderTarget for the LUT's target
    gfxCmdBufSourceState.viewportBehavior=1;
    gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[45].width;
    gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[45].height;
    StoreCmdBufContext context=gfxCmdBufContext;
    R_SetRenderTarget(&context,45);
    Store_ClearTargetOnceForMultiGpu(45,&gfxCmdBufContext.state->prim.device);
    Material *const lutMaterial=store_world->lutMaterial;
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,85,0.0f,0.0f,1.0f,1.0f);
    RB_FullScreenColoredFilter(lutMaterial,0xFFFFFFFFu);
    float softClip=store_exp_softclip!=nullptr?Dvar_GetFloat(store_exp_softclip):0.0f;
    softClip=softClip>(1.0f/1024.0f)?softClip:(1.0f/1024.0f);
    const float scale=-1.442695f/softClip;
    const float linear=1.0f-softClip;
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,120,scale,-(scale*linear),softClip,linear);
}

// 1407607E0  gfx_d3d/rb_postfx.cpp (Xbox 360 client MAP: RB_GetSceneDepthOfFieldEquation 82CD35D8)
void RB_GetSceneDepthOfFieldEquation(float nearStart,float nearEnd,float farStart,float farEnd,float *equation,float zNear);
extern const dvar_t *store_r_txaa;

// The server PDB's GfxDepthOfField, at the start of GfxPostFxInfo
struct GfxDepthOfField {
    float viewModelStart;
    float viewModelEnd;
    float nearStart;
    float nearEnd;
    float farStart;
    float farEnd;
    float nearBlur;
    float farBlur;
    bool useAltMaterial;
};
static_assert(sizeof(GfxDepthOfField)==0x24,"GfxDepthOfField");

// 140760FA0  gfx_d3d/rb_postfx.cpp (name made up; PC only: the dof_hq materials have no console counterpart)
// The high quality depth of field: the circle of confusion from the scene's and the view model's focus distances
// into target 29, four halvings of it (targets 30 to 33), and the final blur into target 35. quality 1 is the plain
// final material, anything else the one with extra taps.
void RB_DepthOfFieldHQ(GfxViewInfo *viewInfo,int quality)
{
    const GfxPostFxInfo *const postFx=static_cast<const GfxPostFxInfo *>(viewInfo->postFxInfo);
    const GfxDepthOfField *const dof=reinterpret_cast<const GfxDepthOfField *>(postFx->dof);
    const unsigned short sourceWidth=store_renderTargets[28].width;
    float equation[4];
    RB_GetSceneDepthOfFieldEquation(dof->nearStart,dof->nearEnd,dof->farStart,dof->farEnd,equation,viewInfo->viewParms.zNear);
    // the view model's range: it starts no nearer than 0.1 and must end past its start, or 0 to 0.05 is used
    float viewModelStart=dof->viewModelStart;
    float viewModelEnd=dof->viewModelEnd;
    const float nearest=viewModelStart>=0.1f?viewModelStart:0.1f;
    if(!(viewModelEnd>nearest)){
        viewModelEnd=0.05f;
        viewModelStart=0.0f;
    }
    const float height=static_cast<float>(static_cast<int>(store_renderTargets[28].height));
    ++gfxCmdBufSourceState.constVersions[120];
    ++gfxCmdBufSourceState.constVersions[121];
    ++gfxCmdBufSourceState.constVersions[122];
    gfxCmdBufSourceState.input.consts[121][2]=0.0f;
    gfxCmdBufSourceState.input.consts[121][3]=0.0f;
    gfxCmdBufSourceState.input.consts[122][0]=0x1.99999ap-10f/(viewModelStart-viewModelEnd);  // 1 / 640
    gfxCmdBufSourceState.input.consts[120][0]=equation[0];
    gfxCmdBufSourceState.input.consts[120][1]=equation[1];
    gfxCmdBufSourceState.input.consts[120][2]=equation[2];
    gfxCmdBufSourceState.input.consts[120][3]=equation[3];
    gfxCmdBufSourceState.input.consts[122][1]=0.984375f;
    gfxCmdBufSourceState.input.consts[122][2]=viewModelEnd/(viewModelEnd-viewModelStart);
    // blur radii are in 480ths of the height, and no more than 16 pixels
    const float blurScale=height*0x1.111112p-9f;
    const float maxRadius=height*0x1.6c16c2p-7f;  // a 90th of the height
    const float nearRadius=dof->nearBlur*blurScale;
    const float farRadius=dof->farBlur*blurScale;
    gfxCmdBufSourceState.input.consts[122][3]=maxRadius<16.0f?maxRadius:16.0f;
    gfxCmdBufSourceState.input.consts[121][0]=nearRadius<16.0f?nearRadius:16.0f;
    gfxCmdBufSourceState.input.consts[121][1]=farRadius<16.0f?farRadius:16.0f;
    if(!(store_r_txaa!=nullptr&&Dvar_GetBool(store_r_txaa))){
        StoreCmdBufContext context=gfxCmdBufContext;
        R_Resolve(&context,store_renderTargets[7].image);
        gfxCmdBufSourceState.input.codeImages[10]=store_renderTargets[7].image;
    }
    gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[29].width;
    gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[29].height;
    gfxCmdBufSourceState.viewportBehavior=1;
    StoreCmdBufContext context=gfxCmdBufContext;
    R_SetRenderTarget(&context,29);
    gfxCmdBufSourceState.input.codeImages[28]=store_renderTargets[8].image;
    gfxCmdBufSourceState.input.codeImages[29]=store_renderTargets[26].image;
    gfxCmdBufSourceState.input.codeImages[30]=store_renderTargets[7].image;
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,85,0.0f,0.0f,1.0f,1.0f);
    RB_FullScreenColoredFilter(rgp.dofHqBlur,0xFFFFFFFFu);
    const float fullWidth=static_cast<float>(static_cast<int>(sourceWidth));
    float width=fullWidth;
    float passHeight=height;
    for(unsigned char pass=0;pass<4;++pass){
        const unsigned char target=static_cast<unsigned char>(30+pass);
        context=gfxCmdBufContext;
        gfxCmdBufSourceState.viewportBehavior=s_viewportBehaviorForRenderTarget[target];
        gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[target].width;
        gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[target].height;
        R_SetRenderTarget(&context,target);
        // always target 30's clear, whichever of the four is bound (bugs.tsv B0066)
        Store_ClearTargetOnceForMultiGpu(30,&gfxCmdBufContext.state->prim.device);
        ++gfxCmdBufSourceState.constVersions[107];
        gfxCmdBufSourceState.input.consts[107][2]=0.0f;
        gfxCmdBufSourceState.input.codeImages[28]=store_renderTargets[29+pass].image;
        gfxCmdBufSourceState.input.consts[107][0]=1.0f/width;
        gfxCmdBufSourceState.input.consts[107][1]=1.0f/passHeight;
        gfxCmdBufSourceState.input.consts[107][3]=1.0f/static_cast<float>(pass*2+2);
        Store_UpdateCodeConstant(&gfxCmdBufSourceState,85,0.0f,0.0f,1.0f,1.0f);
        RB_FullScreenColoredFilter(rgp.dofHqDownsample,0xFFFFFFFFu);
        width*=0.5f;
        passHeight*=0.5f;
    }
    gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[35].width;
    gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[35].height;
    gfxCmdBufSourceState.viewportBehavior=1;
    context=gfxCmdBufContext;
    R_SetRenderTarget(&context,35);
    Store_ClearTargetOnceForMultiGpu(35,&gfxCmdBufContext.state->prim.device);
    ++gfxCmdBufSourceState.constVersions[107];
    const Material *const finalMaterial=quality==1?rgp.dofHqFinal:rgp.dofHqFinalExtra;
    gfxCmdBufSourceState.input.codeImages[28]=store_renderTargets[28].image;
    gfxCmdBufSourceState.input.codeImageSamplerStates[28]=0x72;
    gfxCmdBufSourceState.input.consts[107][2]=0.0f;
    gfxCmdBufSourceState.input.consts[107][3]=0.0f;
    gfxCmdBufSourceState.input.consts[107][0]=1.0f/fullWidth;
    gfxCmdBufSourceState.input.consts[107][1]=1.0f/height;
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,85,0.0f,0.0f,1.0f,1.0f);
    RB_FullScreenColoredFilter(finalMaterial,0xFFFFFFFFu);
    viewInfo->sceneComposition.additionalPostFX&=~0x40u;
}

extern const dvar_t *store_r_ssao;
extern const dvar_t *store_r_ssaoBias;
extern const dvar_t *store_r_ssaoRadius;
extern const dvar_t *store_r_ssaoScale;
extern const dvar_t *store_r_ssaoIntensity;

// a float dvar, 0 without it (the getter is inlined with its null check)
static float Store_DvarFloatOrZero(const dvar_t *dvar)
{
    return dvar!=nullptr?Dvar_GetFloat(dvar):0.0f;
}

static void Store_SetPassTarget(unsigned char target)
{
    gfxCmdBufSourceState.viewportBehavior=s_viewportBehaviorForRenderTarget[target];
    gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[target].width;
    gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[target].height;
    StoreCmdBufContext context=gfxCmdBufContext;
    R_SetRenderTarget(&context,target);
}

// 14075D000  gfx_d3d/rb_postfx.cpp (name made up; PC only: the ssao materials have no console counterpart)
// Screen-space ambient occlusion when r_ssao is on: camera-space depth rebuilt from the resolved depth (target 47),
// five smaller copies of it (48 to 52), the occlusion estimate (53), a two-pass blur through 54, and the result
// multiplied into the scene's target.
void RB_SSAO(const GfxViewInfo *viewInfo)
{
    if(!(store_r_ssao!=nullptr&&Dvar_GetBool(store_r_ssao))){
        return;
    }
    StoreCmdBufContext context=gfxCmdBufContext;
    R_Resolve(&context,store_renderTargets[7].image);
    gfxCmdBufSourceState.input.codeImages[10]=store_renderTargets[7].image;
    Store_SetPassTarget(47);
    Store_ClearTargetOnceForMultiGpu(47,&gfxCmdBufState.prim.device);
    ++gfxCmdBufSourceState.constVersions[107];
    gfxCmdBufSourceState.input.consts[107][0]=viewInfo->viewParms.zNear;
    gfxCmdBufSourceState.input.consts[107][2]=1.0f;
    gfxCmdBufSourceState.input.consts[107][3]=0.0f;
    gfxCmdBufSourceState.input.consts[107][1]=-1.0f;
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,85,0.0f,0.0f,1.0f,1.0f);
    RB_FullScreenColoredFilter(rgp.ssaoReconstructMaterial,0xFFFFFFFFu);
    for(int level=0;level<5;++level){
        const unsigned char target=static_cast<unsigned char>(48+level);
        Store_SetPassTarget(target);
        Store_ClearTargetOnceForMultiGpu(target,&gfxCmdBufState.prim.device);
        ++gfxCmdBufSourceState.constVersions[107];
        gfxCmdBufSourceState.input.consts[107][0]=0.0f;
        gfxCmdBufSourceState.input.consts[107][1]=0.0f;
        gfxCmdBufSourceState.input.consts[107][2]=0.0f;
        gfxCmdBufSourceState.input.consts[107][3]=0.0f;
        gfxCmdBufSourceState.input.codeImages[13]=store_renderTargets[47+level].image;
        Store_UpdateCodeConstant(&gfxCmdBufSourceState,85,0.0f,0.0f,1.0f,1.0f);
        RB_FullScreenColoredFilter(rgp.ssaoMinifyMaterial,0xFFFFFFFFu);
    }
    Store_SetPassTarget(53);
    {
        // the bound target starts white (no occlusion)
        float white[4]={1.0f,1.0f,1.0f,1.0f};
        ID3D11DeviceContext *const device=gfxCmdBufState.prim.device;
        void *const view=store_renderTargets[gfxCmdBufState.renderTargetId].colorView;
        if(view!=nullptr){
            T6_COM_CALL(device,50,void(WINAPI *)(void *,void *,const float *),view,white);  // ClearRenderTargetView
        }
    }
    gfxCmdBufSourceState.input.codeImages[13]=store_renderTargets[46].image;
    const float bias=Store_DvarFloatOrZero(store_r_ssaoBias);
    const float radius=Store_DvarFloatOrZero(store_r_ssaoRadius);
    const float scale=Store_DvarFloatOrZero(store_r_ssaoScale);
    ++gfxCmdBufSourceState.constVersions[107];
    const float width=static_cast<float>(static_cast<int>(store_renderTargets[53].width));
    gfxCmdBufSourceState.input.consts[107][0]=scale;
    gfxCmdBufSourceState.input.consts[107][1]=radius;
    gfxCmdBufSourceState.input.consts[107][2]=bias;
    gfxCmdBufSourceState.input.consts[107][3]=0.0f;
    // what turns a pixel and its depth back into a camera-space position
    const GfxMatrix *const projection=&viewInfo->viewParms.projectionMatrix;
    ++gfxCmdBufSourceState.constVersions[108];
    const float height=static_cast<float>(static_cast<int>(store_renderTargets[53].height));
    gfxCmdBufSourceState.input.consts[108][3]=(projection->m[1][2]+1.0f)/projection->m[1][1];
    gfxCmdBufSourceState.input.consts[108][0]=-2.0f/(width*projection->m[0][0]);
    gfxCmdBufSourceState.input.consts[108][2]=(1.0f-projection->m[0][2])/projection->m[0][0];
    gfxCmdBufSourceState.input.consts[108][1]=-2.0f/(height*projection->m[1][1]);
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,85,0.0f,0.0f,1.0f,1.0f);
    RB_FullScreenColoredFilter(rgp.ssaoMaterial,0xFFFFFFFFu);
    // blur across, then down
    Store_SetPassTarget(54);
    Store_ClearTargetOnceForMultiGpu(54,&gfxCmdBufState.prim.device);
    ++gfxCmdBufSourceState.constVersions[107];
    gfxCmdBufSourceState.input.consts[107][0]=1.0f;
    gfxCmdBufSourceState.input.consts[107][1]=0.0f;
    gfxCmdBufSourceState.input.consts[107][2]=0.0f;
    gfxCmdBufSourceState.input.consts[107][3]=0.0f;
    gfxCmdBufSourceState.input.codeImages[13]=store_renderTargets[53].image;
    gfxCmdBufSourceState.input.codeImageSamplerStates[13]=0x62;
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,85,0.0f,0.0f,1.0f,1.0f);
    RB_FullScreenColoredFilter(rgp.ssaoBlurMaterial,0xFFFFFFFFu);
    Store_SetPassTarget(53);
    ++gfxCmdBufSourceState.constVersions[107];
    gfxCmdBufSourceState.input.consts[107][0]=0.0f;
    gfxCmdBufSourceState.input.consts[107][1]=1.0f;
    gfxCmdBufSourceState.input.consts[107][2]=0.0f;
    gfxCmdBufSourceState.input.consts[107][3]=0.0f;
    gfxCmdBufSourceState.input.codeImages[13]=store_renderTargets[54].image;
    gfxCmdBufSourceState.input.codeImageSamplerStates[13]=0x62;
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,85,0.0f,0.0f,1.0f,1.0f);
    RB_FullScreenColoredFilter(rgp.ssaoBlurMaterial,0xFFFFFFFFu);
    // onto the scene
    Store_SetPassTarget(viewInfo->sceneComposition.mainSceneMSAA);
    const float intensity=Store_DvarFloatOrZero(store_r_ssaoIntensity);
    ++gfxCmdBufSourceState.constVersions[107];
    gfxCmdBufSourceState.input.consts[107][0]=intensity;
    gfxCmdBufSourceState.input.codeImages[10]=store_renderTargets[7].image;
    gfxCmdBufSourceState.input.codeImages[13]=store_renderTargets[53].image;
    gfxCmdBufSourceState.input.consts[107][1]=0.0f;
    gfxCmdBufSourceState.input.consts[107][2]=0.0f;
    gfxCmdBufSourceState.input.consts[107][3]=0.0f;
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,85,0.0f,0.0f,1.0f,1.0f);
    RB_FullScreenColoredFilter(rgp.ssaoApplyMaterial,0xFFFFFFFFu);
    gfxCmdBufSourceState.input.codeImages[13]=store_renderTargets[13].image;
}

extern const dvar_t *store_r_dof_bias;

// 1407608C0  gfx_d3d/rb_postfx.cpp (name made up): a blur fraction shaped by r_dof_bias, 0 without the dvar
float RB_DofBiasPow(float fraction)
{
    return powf(fraction,Store_DvarFloatOrZero(store_r_dof_bias));
}

// 140760950  gfx_d3d/rb_postfx.cpp (Xbox 360 client MAP: RB_DepthOfFieldFX 82CD38D8)
// The standard depth of field: the scene's and the view model's focus equations and the blur ramps into code
// constants 19 to 23, the scene downsampled into target 14 and blurred, the near circle of confusion into target 9
// and softened back into 14, and the composite onto the scene (target 2).
void RB_DepthOfFieldFX(const GfxViewInfo *viewInfo)
{
    const GfxPostFxInfo *postFx=static_cast<const GfxPostFxInfo *>(viewInfo->postFxInfo);
    const GfxDepthOfField *const dof=reinterpret_cast<const GfxDepthOfField *>(postFx->dof);
    float equation[4];
    RB_GetSceneDepthOfFieldEquation(dof->nearStart,dof->nearEnd,dof->farStart,dof->farEnd,equation,viewInfo->viewParms.zNear);
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,20,equation[0],equation[1],equation[2],equation[3]);
    // RB_GetViewModelDepthOfFieldEquation: the range starts no nearer than 0.1 and must end past its start
    float viewModelStart=dof->viewModelStart;
    float viewModelEnd=dof->viewModelEnd;
    const float nearest=viewModelStart>=0.1f?viewModelStart:0.1f;
    if(!(viewModelEnd>nearest)){
        viewModelEnd=0.05f;
        viewModelStart=0.0f;
    }
    const float viewModelScale=0x1.99999ap-10f/(viewModelStart-viewModelEnd);  // 1 / 640
    const float viewModelBias=viewModelEnd/(viewModelEnd-viewModelStart);
    const float blurRatio=RB_DofBiasPow(dof->farBlur/dof->nearBlur);
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,19,viewModelScale,0.984375f,viewModelBias,blurRatio);
    const float pixel=1.0f/static_cast<float>(vidConfig.sceneHeight);
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,23,0.0f,pixel,0.0f,0.0f);
    // the blur fractions at which the near image and the full blur take over
    postFx=static_cast<const GfxPostFxInfo *>(viewInfo->postFxInfo);
    const float nearFraction=RB_DofBiasPow(pixel*672.0f/reinterpret_cast<const GfxDepthOfField *>(postFx->dof)->nearBlur);
    postFx=static_cast<const GfxPostFxInfo *>(viewInfo->postFxInfo);
    const float farFraction=RB_DofBiasPow(1728.0f/(static_cast<float>(vidConfig.sceneHeight)*reinterpret_cast<const GfxDepthOfField *>(postFx->dof)->nearBlur));
    const float nearSlope=-1.0f/nearFraction;
    const float farSlope=1.0f/(1.0f-farFraction);
    const float midSlope=1.0f/(farFraction-nearFraction);
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,21,nearSlope,-midSlope,-farSlope,farSlope);
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,22,1.0f,midSlope*farFraction,farSlope,farFraction/(farFraction-1.0f));
    Store_SetPassTarget(14);
    Store_ClearTargetOnceForMultiGpu(14,&gfxCmdBufContext.state->prim.device);
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,85,0.0f,0.0f,1.0f,1.0f);
    RB_FullScreenColoredFilter(rgp.dofDownsampleMaterial,0xFFFFFFFFu);
    RB_GaussianFilterImage(dof->nearBlur*0.25f,14,13);
    Store_SetPassTarget(9);
    Store_ClearTargetOnceForMultiGpu(9,&gfxCmdBufContext.state->prim.device);
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,85,0.0f,0.0f,1.0f,1.0f);
    RB_FullScreenColoredFilter(rgp.dofNearCocMaterial,0xFFFFFFFFu);
    Store_SetPassTarget(14);
    gfxCmdBufSourceState.input.codeImages[8]=store_renderTargets[9].image;
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,85,0.0f,0.0f,1.0f,1.0f);
    RB_FullScreenColoredFilter(rgp.smallBlurMaterial,0xFFFFFFFFu);
    Store_SetPassTarget(2);
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,85,0.0f,0.0f,1.0f,1.0f);
    RB_FullScreenColoredFilter(rgp.postFxDofMaterial,0xFFFFFFFFu);
}

// NVIDIA's TXAA library, linked into the exe (1400022B0; the name and parameters are the public TXAA SDK's).
int TxaaResolveDX(TxaaCtxDX *ctx,ID3D11DeviceContext *context,void *destination,void *msaaSource,void *depthSource,void *feedbackSource,
    unsigned int mode,float width,float height,float depth1,float depth2,float motionLimit1,float motionLimit2,const float *mvpCurrent,const float *mvpPrevious);
// NvAPI wrappers (14006DC60, 14006DFB0, 14006E150; names made up after the public NvAPI functions of the same shape)
int NvAPI_D3D_GetObjectHandleForResource(ID3D11Device *device,ID3D11Resource *resource,void **handle);
int NvAPI_D3D_BeginResourceRendering(ID3D11Device *device,void *handle,unsigned int flags);
int NvAPI_D3D_EndResourceRendering(ID3D11Device *device,void *handle,unsigned int flags);
extern const dvar_t *store_r_txaaDepth1;
extern const dvar_t *store_r_txaaDepth2;
extern const dvar_t *store_r_txaaMotion1;
extern const dvar_t *store_r_txaaMotion2;
extern float store_txaaPreviousViewProj[16]; // 1444F55E0 (name made up): last frame's matrix, as TXAA wants it

static void Store_ReleaseIfSet(void *object)
{
    if(object!=nullptr){
        T6_COM_CALL(object,2,unsigned long(WINAPI *)(void *));
    }
}

// 14075D840  gfx_d3d/rb_postfx.cpp (name made up; PC only)
// NVIDIA TXAA in place of the plain multisample resolve. The library draws with the immediate context and leaves its
// own state bound, so everything the engine has bound is read out first and put back afterwards. The result (target
// 56) is copied into the feedback image for the next frame and into the resolved scene (target 7).
void RB_ResolveTXAA(const GfxViewInfo *viewInfo)
{
    ID3D11DeviceContext *const context=DX(context);
    unsigned int viewportCount=1,vertexShaderInstances=1,pixelShaderInstances=1;
    float viewports[16][6];
    void *renderTarget,*depthStencil;
    void *resources[16],*samplers[16],*constantBuffers[4];
    void *vertexShader,*pixelShader,*vertexShaderInstance,*pixelShaderInstance;
    void *rasterizerState,*depthStencilState,*blendState,*inputLayout;
    unsigned int stencilRef,sampleMask;
    float blendFactor[4];
    T6_COM_CALL(context,95,void(WINAPI *)(void *,unsigned int *,void *),&viewportCount,viewports);                 // RSGetViewports
    T6_COM_CALL(context,89,void(WINAPI *)(void *,unsigned int,void **,void **),1u,&renderTarget,&depthStencil);    // OMGetRenderTargets
    T6_COM_CALL(context,73,void(WINAPI *)(void *,unsigned int,unsigned int,void **),0u,16u,resources);             // PSGetShaderResources
    // the class instances handed back are never released (bugs.tsv B0077)
    T6_COM_CALL(context,76,void(WINAPI *)(void *,void **,void **,unsigned int *),&vertexShader,&vertexShaderInstance,&vertexShaderInstances);  // VSGetShader
    T6_COM_CALL(context,74,void(WINAPI *)(void *,void **,void **,unsigned int *),&pixelShader,&pixelShaderInstance,&pixelShaderInstances);     // PSGetShader
    T6_COM_CALL(context,75,void(WINAPI *)(void *,unsigned int,unsigned int,void **),0u,16u,samplers);              // PSGetSamplers
    T6_COM_CALL(context,72,void(WINAPI *)(void *,unsigned int,unsigned int,void **),0u,4u,constantBuffers);        // VSGetConstantBuffers
    T6_COM_CALL(context,94,void(WINAPI *)(void *,void **),&rasterizerState);                                       // RSGetState
    T6_COM_CALL(context,92,void(WINAPI *)(void *,void **,unsigned int *),&depthStencilState,&stencilRef);          // OMGetDepthStencilState
    T6_COM_CALL(context,91,void(WINAPI *)(void *,void **,float *,unsigned int *),&blendState,blendFactor,&sampleMask);  // OMGetBlendState
    T6_COM_CALL(context,78,void(WINAPI *)(void *,void **),&inputLayout);                                           // IAGetInputLayout

    // the view-projection matrix, transposed
    alignas(16) float mvp[16];
    const GfxMatrix *const viewProj=&viewInfo->viewParms.viewProjectionMatrix;
    for(int row=0;row<4;++row){
        for(int column=0;column<4;++column){
            mvp[row*4+column]=viewProj->m[column][row];
        }
    }
    void *const destination=store_renderTargets[56].colorView;
    void *const msaaSource=Image_GetProg(24)->texture.basemap;  // the multisampled scene (program image 24)
    const unsigned int mode=DX(multiSampleType)!=2?1u:0u;
    void *const depthSource=store_renderTargets[8].image->texture.basemap;
    void *const feedbackSource=store_renderTargets[55].image->texture.basemap;
    const float width=static_cast<float>(static_cast<int>(store_renderTargets[7].width));
    const float height=static_cast<float>(static_cast<int>(store_renderTargets[7].height));
    const float motion2=Store_DvarFloatOrZero(store_r_txaaMotion2);
    const float motion1=Store_DvarFloatOrZero(store_r_txaaMotion1);
    const float depth2=Store_DvarFloatOrZero(store_r_txaaDepth2);
    const float depth1=Store_DvarFloatOrZero(store_r_txaaDepth1);
    TxaaResolveDX(&DX(txaaCtx),DX(context),destination,msaaSource,depthSource,feedbackSource,mode,width,height,depth1,depth2,motion1,motion2,mvp,store_txaaPreviousViewProj);

    // the result becomes the next frame's feedback
    ID3D11Resource *source,*target;
    T6_COM_CALL(destination,7,void(WINAPI *)(void *,ID3D11Resource **),&source);     // GetResource
    T6_COM_CALL(feedbackSource,7,void(WINAPI *)(void *,ID3D11Resource **),&target);
    void *stereoHandle;
    const int noHandle=NvAPI_D3D_GetObjectHandleForResource(DX(device),target,&stereoHandle);
    if(noHandle==0){
        NvAPI_D3D_BeginResourceRendering(DX(device),stereoHandle,1);
    }
    T6_COM_CALL(DX(context),57,void(WINAPI *)(void *,ID3D11Resource *,unsigned int,ID3D11Resource *,unsigned int,unsigned int),target,0u,source,0u,0x1du);  // ResolveSubresource
    if(noHandle==0){
        NvAPI_D3D_EndResourceRendering(DX(device),stereoHandle,0);
    }
    IUnknown_Release(target);
    IUnknown_Release(source);
    for(int i=0;i<16;++i){
        store_txaaPreviousViewProj[i]=mvp[i];
    }
    // and the resolved scene
    T6_COM_CALL(destination,7,void(WINAPI *)(void *,ID3D11Resource **),&source);
    T6_COM_CALL(store_renderTargets[7].colorView,7,void(WINAPI *)(void *,ID3D11Resource **),&target);
    T6_COM_CALL(DX(context),47,void(WINAPI *)(void *,ID3D11Resource *,ID3D11Resource *),target,source);  // CopyResource
    IUnknown_Release(target);
    IUnknown_Release(source);

    T6_COM_CALL(DX(context),44,void(WINAPI *)(void *,unsigned int,const void *),viewportCount,viewports);                 // RSSetViewports
    T6_COM_CALL(DX(context),33,void(WINAPI *)(void *,unsigned int,void *const *,void *),1u,&renderTarget,depthStencil);    // OMSetRenderTargets
    T6_COM_CALL(DX(context),8,void(WINAPI *)(void *,unsigned int,unsigned int,void *const *),0u,16u,resources);           // PSSetShaderResources
    T6_COM_CALL(DX(context),11,void(WINAPI *)(void *,void *,void *const *,unsigned int),vertexShader,nullptr,0u);          // VSSetShader
    T6_COM_CALL(DX(context),9,void(WINAPI *)(void *,void *,void *const *,unsigned int),pixelShader,nullptr,0u);            // PSSetShader
    T6_COM_CALL(DX(context),10,void(WINAPI *)(void *,unsigned int,unsigned int,void *const *),0u,16u,samplers);           // PSSetSamplers
    T6_COM_CALL(DX(context),7,void(WINAPI *)(void *,unsigned int,unsigned int,void *const *),0u,4u,constantBuffers);      // VSSetConstantBuffers
    // the pixel stage gets the vertex stage's buffers back: the engine binds the same four to both
    T6_COM_CALL(DX(context),16,void(WINAPI *)(void *,unsigned int,unsigned int,void *const *),0u,4u,constantBuffers);     // PSSetConstantBuffers
    T6_COM_CALL(DX(context),43,void(WINAPI *)(void *,void *),rasterizerState);                                            // RSSetState
    T6_COM_CALL(DX(context),36,void(WINAPI *)(void *,void *,unsigned int),depthStencilState,stencilRef);                  // OMSetDepthStencilState
    T6_COM_CALL(DX(context),35,void(WINAPI *)(void *,void *,const float *,unsigned int),blendState,blendFactor,sampleMask);  // OMSetBlendState
    T6_COM_CALL(DX(context),17,void(WINAPI *)(void *,void *),inputLayout);                                                // IASetInputLayout
    Store_ReleaseIfSet(renderTarget);
    Store_ReleaseIfSet(depthStencil);
    for(int i=0;i<16;++i){
        Store_ReleaseIfSet(resources[i]);
    }
    Store_ReleaseIfSet(vertexShader);
    Store_ReleaseIfSet(pixelShader);
    for(int i=0;i<16;++i){
        Store_ReleaseIfSet(samplers[i]);
    }
    for(int i=0;i<4;++i){
        Store_ReleaseIfSet(constantBuffers[i]);
    }
    Store_ReleaseIfSet(rasterizerState);
    Store_ReleaseIfSet(depthStencilState);
    Store_ReleaseIfSet(blendState);
    Store_ReleaseIfSet(inputLayout);
    gfxCmdBufSourceState.input.codeImages[10]=store_renderTargets[7].image;
}

static float Store_TargetWidth(unsigned char target);
static float Store_TargetHeight(unsigned char target);
void RB_FlameFX(const GfxViewInfo *viewInfo);          // 140760070
void RB_ElectrifiedFX(const GfxViewInfo *viewInfo);    // 140760360
void RB_TransportedFX(const GfxViewInfo *viewInfo);    // 1407605A0
void RB_PoisonFX(const GfxViewInfo *viewInfo);         // 14075F5A0
void RB_ReviveFX(const GfxViewInfo *viewInfo);         // 140761540
void RB_GenericFilterFX(const GfxViewInfo *viewInfo);  // 14075F9C0
void R_ConvertColorToBytes(const float *colorFloat,unsigned char *colorBytes);  // 1400F2040
extern const dvar_t *store_r_blur;

// floorf as the Store inlines it: the value itself when it does not fit an int (or is NaN)
static float Store_Floor(float x)
{
    const int truncated=static_cast<int>(x);
    if(static_cast<unsigned int>(truncated)!=0x80000000u&&static_cast<float>(truncated)!=x){
        unsigned int bits;
        __builtin_memcpy(&bits,&x,sizeof(bits));
        x=static_cast<float>(truncated-static_cast<int>(bits>>31));
    }
    return x;
}

// The saved screen's texture window: what RB_SaveScreen kept for the timer, or the parameter's own
static void Store_SavedScreenWindow(int screenTimerId,float s0,float t0,float ds,float dt,float *window)
{
    const SavedScreenParams *const saved=&rgp.savedScreenParams[screenTimerId];
    if(saved->isSet!=0){
        window[0]=saved->s0;
        window[1]=saved->t0;
        window[2]=saved->s0+saved->ds;
        window[3]=saved->t0+saved->dt;
    }else{
        window[0]=s0;
        window[1]=t0;
        window[2]=s0+ds;
        window[3]=t0+dt;
    }
}

// The saved screen (target 1) over the whole frame buffer; a high-resolution screenshot draws its current tile
static void Store_DrawSavedScreen(const Material *material,const float *window,unsigned int color)
{
    float width=Store_TargetWidth(2);
    float height=Store_TargetHeight(2);
    float x=0.0f;
    float y=0.0f;
    if(s_hiResShot.active!=0){
        width*=s_hiResShot.scale[0];
        height*=s_hiResShot.scale[1];
        x=-(width*s_hiResShot.offset[0]);
        y=-(height*s_hiResShot.offset[1]);
    }
    gfxCmdBufSourceState.input.codeImages[8]=store_renderTargets[1].image;
    RB_DrawStretchPic(material,x,y,width,height,window[0],window[1],window[2],window[3],color);
    if(tess.indexCount!=0){
        RB_EndTessSurface();
    }
}

// 14075C240  gfx_d3d/rb_postfx.cpp (Xbox 360 client MAP: RB_AdditionalPostFX 82CD42B0)
// The passes after bloom, by the view's additionalPostFX bits: the composite effects (flame, electrified,
// transported, water sheeting, poison, depth of field, revive, anaglyph), then the post-blur draw list, the
// superflares, the sun's flare and blind, the waypoints, the generic filter, the scene blur and the saved-screen
// blends, and at the end the scene resolved again. RB_WaterSheetingFX, RB_AnaglyphFX, RB_DrawSunPostEffects with
// RB_DrawBlindAndGlare, RB_BlurSceneFX and the three RB_SaveScreen functions are inlined here.
void RB_AdditionalPostFX(const GfxViewInfo *viewInfo)
{
    const unsigned int effects=viewInfo->sceneComposition.additionalPostFX;
    const GfxPostFxInfo *postFx;
    if((effects&0x1ffu)!=0){
        StoreCmdBufContext context=gfxCmdBufContext;
        R_Resolve(&context,store_renderTargets[7].image);
        gfxCmdBufSourceState.input.codeImages[10]=store_renderTargets[7].image;
        if((effects&1u)!=0){
            RB_FlameFX(viewInfo);
        }
        if((effects&2u)!=0){
            RB_ElectrifiedFX(viewInfo);
        }
        if((effects&4u)!=0){
            RB_TransportedFX(viewInfo);
        }
        if((effects&8u)!=0){
            // RB_WaterSheetingFX
            gfxCmdBufSourceState.input.codeImages[8]=store_renderTargets[7].image;
            Store_SetPassTarget(2);
            const float time=gfxCmdBufSourceState.sceneDef.floatTime;
            const float angle=(time-Store_Floor(time))*6.2831855f;
            float sinA=0.0f,cosA=0.0f;
            __asm__ volatile(
                "movss %2, %%xmm0\n\t"
                "callq *%3\n\t"
                "movss %%xmm0, %0\n\t"
                "shufps $1, %%xmm0, %%xmm0\n\t"
                "movss %%xmm0, %1"
                : "=m"(sinA), "=m"(cosA)
                : "m"(angle), "r"(&__libm_sse2_sincosf_)
                : "rax", "rcx", "rdx", "r8", "r9", "r10", "r11", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "memory"
            );
            postFx=static_cast<const GfxPostFxInfo *>(viewInfo->postFxInfo);
            const GfxCompositeFx *const fx=&postFx->waterSheetingFx;
            const float scroll=fx->distortionScale[1]>0.0f?fx->distortionScale[1]:0.0f;
            const float scaleX=fx->distortionScale[0];
            float elapsed;
            if(fx->duration!=0){
                elapsed=1.0f-static_cast<float>(fx->startMSec-fx->currentTime+fx->duration)/static_cast<float>(fx->duration);
            }else{
                elapsed=0.0f;
            }
            ++gfxCmdBufSourceState.constVersions[107];
            ++gfxCmdBufSourceState.constVersions[108];
            gfxCmdBufSourceState.input.consts[107][0]=1.0f;
            gfxCmdBufSourceState.input.consts[107][1]=0.475f;
            gfxCmdBufSourceState.input.consts[107][3]=sinA*0.5f;
            const float sway=sinA*scaleX;
            gfxCmdBufSourceState.input.consts[108][0]=sway;
            gfxCmdBufSourceState.input.consts[108][2]=sway*0.475f;
            const float offset=1.0f-scroll*time;
            gfxCmdBufSourceState.input.consts[107][2]=cosA*0.5f;
            gfxCmdBufSourceState.input.consts[108][1]=offset;
            gfxCmdBufSourceState.input.consts[108][3]=offset*0.475f;
            ++gfxCmdBufSourceState.constVersions[109];
            gfxCmdBufSourceState.input.consts[109][1]=fx->distortionMagnitude;
            gfxCmdBufSourceState.input.consts[109][2]=0.0f;
            gfxCmdBufSourceState.input.consts[109][3]=0.0f;
            gfxCmdBufSourceState.input.consts[109][0]=1.0f-(elapsed+elapsed);
            RB_Filter(rgp.permapAssets.waterSheetingFXMaterial,viewInfo);
        }
        if((effects&0x10u)!=0){
            RB_PoisonFX(viewInfo);
        }
        if((effects&0x40u)!=0){
            RB_DepthOfFieldFX(viewInfo);
        }
        if((effects&0x80u)!=0){
            RB_ReviveFX(viewInfo);
        }
        if((effects&0x100u)!=0){
            // RB_AnaglyphFX
            Store_SetPassTarget(4);
            RB_Filter(rgp.anaglyphFXMaterial,viewInfo);
        }
    }
    if(viewInfo->drawPostBlur){
        // the depth of the bound target is cleared (to 0) before the post-blur surfaces
        ID3D11DeviceContext *const device=gfxCmdBufState.prim.device;
        T6_COM_CALL(device,53,void(WINAPI *)(void *,void *,unsigned int,float,unsigned char),
            store_renderTargets[gfxCmdBufState.renderTargetId].depthView,1u,0.0f,static_cast<unsigned char>(0));  // ClearDepthStencilView
        R_DrawPostBlur(viewInfo,2);
    }
    R_DrawSuperflare(viewInfo,2,3);

    // RB_DrawSunPostEffects
    SunFlareDynamic *const sunFlare=&sunFlareArray[viewInfo->localClientNum];
    sunFlare->sunVisibilityAdjust=viewInfo->sunVisibility;
    const int now=gfxCmdBufSourceState.sceneDef.time;
    const int lastTime=sunFlare->lastTime;
    int frameTime;
    if(lastTime!=0&&lastTime<=now){
        frameTime=now-lastTime;
    }else{
        frameTime=10;
    }
    sunFlare->lastTime=now;
    if(rgp.world->sun.hasValidData){
        postFx=static_cast<const GfxPostFxInfo *>(viewInfo->postFxInfo);
        RB_DrawSunFlare(const_cast<float *>(postFx->sunFlareTint),sunFlare,frameTime);
        // RB_DrawBlindAndGlare
        float blind,glare;
        RB_CalcSunBlind(sunFlare,frameTime,&blind,&glare);
        if(glare>0.001f||blind>0.001f){
            float color[4];
            color[0]=glare;
            color[1]=glare;
            color[2]=glare;
            color[3]=blind;
            unsigned int packed;
            R_ConvertColorToBytes(color,reinterpret_cast<unsigned char *>(&packed));
            RB_DrawFullScreenColoredQuad(rgp.glareBlindMaterial,0.0f,0.0f,1.0f,1.0f,packed);
        }else if(tess.indexCount!=0){
            RB_EndTessSurface();
        }
    }

    if(viewInfo->drawWaypointsPostBloom){
        RB_DrawWaypoints(viewInfo,2);
    }
    if((effects&0x200u)!=0){
        RB_GenericFilterFX(viewInfo);
    }
    if((effects&0x80000u)!=0){
        // RB_BlurSceneFX: a radius under two pixels becomes a two pixel blur faded in by alpha
        postFx=static_cast<const GfxPostFxInfo *>(viewInfo->postFxInfo);
        const float sceneRadius=postFx->blurRadius;
        const float dvarRadius=Store_DvarFloatOrZero(store_r_blur);
        unsigned int color=0xFFFFFFFFu;
        float radius=sqrtf(dvarRadius*dvarRadius+sceneRadius*sceneRadius);
        const float minRadius=2880.0f/static_cast<float>(gfxCmdBufSourceState.sceneViewport.height);
        if(!(radius>=minRadius)){
            reinterpret_cast<unsigned char *>(&color)[3]=static_cast<unsigned char>(Store_FloorToInt(255.0f/minRadius*radius+0.5f));
            radius=minRadius;
        }
        Store_SetPassTarget(2);
        StoreCmdBufContext context=gfxCmdBufContext;
        R_Resolve(&context,store_renderTargets[7].image);
        gfxCmdBufSourceState.input.codeImages[10]=store_renderTargets[7].image;
        // (the third argument is not set by the Store's call; the callee does not read it: bugs.tsv B0081)
        RB_GaussianFilterImage(radius,7,13);
        Store_SetPassTarget(2);
        gfxCmdBufSourceState.input.codeImages[8]=store_renderTargets[13].image;
        RB_FullScreenColoredFilter(rgp.feedbackBlendMaterial,color);
    }
    if((effects&0xe0000000u)!=0){
        postFx=static_cast<const GfxPostFxInfo *>(viewInfo->postFxInfo);
        // RB_SaveScreen_BlendBlurred: the saved screen fading out over fadeMsec
        const GfxBlendSaveScreenBlurredParam *const blurred=&postFx->saveScreenFx.blendBlurredParam;
        if(blurred->enabled!=0){
            if(tess.indexCount!=0){
                RB_EndTessSurface();
            }
            R_Set2D(&gfxCmdBufSourceState);
            const int elapsed=gfxCmdBufSourceState.sceneDef.time-rgp.savedScreenTimes[blurred->screenTimerId];
            if(elapsed>=0&&elapsed<blurred->fadeMsec){
                const float fade=powf(0.01f,static_cast<float>(elapsed)/static_cast<float>(blurred->fadeMsec));
                const float alpha=fade<0.99f?fade:0.99f;
                const unsigned int color=(static_cast<unsigned int>(static_cast<unsigned char>(Store_FloorToInt(alpha*255.0f+0.5f)))<<24)|0xFFFFFFu;
                float window[4];
                Store_SavedScreenWindow(blurred->screenTimerId,blurred->s0,blurred->t0,blurred->ds,blurred->dt,window);
                Store_DrawSavedScreen(rgp.shellShockBlurredMaterial,window,color);
            }
        }
        // RB_SaveScreen_BlendFlashed: the saved screen and a whiteout
        postFx=static_cast<const GfxPostFxInfo *>(viewInfo->postFxInfo);
        const GfxBlendSaveScreenFlashedParam *const flashed=&postFx->saveScreenFx.blendFlashedParam;
        if(flashed->enabled!=0){
            if(tess.indexCount!=0){
                RB_EndTessSurface();
            }
            R_Set2D(&gfxCmdBufSourceState);
            const unsigned int white=static_cast<unsigned char>(Store_FloorToInt(flashed->intensityWhiteout*255.0f+0.5f));
            const unsigned int grab=static_cast<unsigned char>(Store_FloorToInt(flashed->intensityScreengrab*255.0f+0.5f));
            const unsigned int color=(((((grab<<8)|white)<<8)|white)<<8)|white;
            float window[4];
            Store_SavedScreenWindow(flashed->screenTimerId,flashed->s0,flashed->t0,flashed->ds,flashed->dt,window);
            Store_DrawSavedScreen(rgp.shellShockFlashedMaterial,window,color);
        }
        // RB_SaveScreen: the frame so far into target 1's image, and the timer started
        postFx=static_cast<const GfxPostFxInfo *>(viewInfo->postFxInfo);
        const GfxSaveScreenParam *const save=&postFx->saveScreenFx.saveScreenParam;
        if(save->mode!=0){
            int status=-1;
            void *handle=nullptr;
            if(DX(nvInitialized)){
                ID3D11Resource *resource;
                void *const view=store_renderTargets[1].image->texture.basemap;
                T6_COM_CALL(view,7,void(WINAPI *)(void *,ID3D11Resource **),&resource);  // GetResource
                status=NvAPI_D3D_GetObjectHandleForResource(DX(device),resource,&handle);
                if(status==0){
                    NvAPI_D3D_BeginResourceRendering(DX(device),handle,1);
                }
                T6_COM_CALL(resource,2,unsigned int(WINAPI *)(void *));  // Release
            }
            StoreCmdBufContext context=gfxCmdBufContext;
            R_Resolve(&context,store_renderTargets[1].image);
            if(DX(nvInitialized)&&status==0){
                NvAPI_D3D_EndResourceRendering(DX(device),handle,0);
            }
            Store_SetPassTarget(2);
            rgp.savedScreenTimes[save->screenTimerId]=gfxCmdBufSourceState.sceneDef.time;
        }
    }
    StoreCmdBufContext context=gfxCmdBufContext;
    R_Resolve(&context,store_renderTargets[7].image);
    gfxCmdBufSourceState.input.codeImages[10]=store_renderTargets[7].image;
}

// 14075CD30  gfx_d3d/rb_postfx.cpp (Xbox 360 client MAP: RB_SetBloomRemapConstants 82CD2258)
// The bloom's level remap as code constants 113 to 122. A white level that is not above its black level is put a
// 16384th above it; the input range's reciprocal is rcpps with one Newton step. The struct is passed by value, which
// on x64 is a pointer to the caller's copy.
void RB_SetBloomRemapConstants(const GfxBloom *bloom)
{
    const float epsilon=1.0f/16384.0f;
    const float rgbHi=bloom->visBloomRGBHi[3];
    const float yHi=bloom->visBloomYHi[3];
    ++gfxCmdBufSourceState.constVersions[113];
    gfxCmdBufSourceState.input.consts[113][2]=rgbHi;
    gfxCmdBufSourceState.input.consts[113][3]=yHi;
    gfxCmdBufSourceState.input.consts[113][0]=rgbHi-rgbHi*bloom->visBloomRGBLo[3];
    gfxCmdBufSourceState.input.consts[113][1]=yHi-yHi*bloom->visBloomYLo[3];
    float inWhite[4];
    for(int i=0;i<4;++i){
        const float black=bloom->visBloomLevelsRGBYInB[i];
        const float white=bloom->visBloomLevelsRGBYInW[i];
        inWhite[i]=white>black?white:black+epsilon;
    }
    ++gfxCmdBufSourceState.constVersions[114];
    ++gfxCmdBufSourceState.constVersions[115];
    ++gfxCmdBufSourceState.constVersions[116];
    // (r_store_local.h has its own __m128, so the vector is spelled with the compiler's extension)
    typedef float Vec4 __attribute__((vector_size(16),aligned(4)));
    const Vec4 inBlack=*reinterpret_cast<const Vec4 *>(bloom->visBloomLevelsRGBYInB);
    const Vec4 range=*reinterpret_cast<const Vec4 *>(inWhite)-inBlack;
    const Vec4 estimate=__builtin_ia32_rcpps(range);
    const Vec4 scale=(estimate+estimate)-(estimate*estimate)*range;
    const Vec4 offset=-(scale*inBlack);
    for(int i=0;i<4;++i){
        gfxCmdBufSourceState.input.consts[114][i]=scale[i];
        gfxCmdBufSourceState.input.consts[115][i]=offset[i];
        gfxCmdBufSourceState.input.consts[116][i]=bloom->visBloomLevelsRGBYInG[i];
    }
    float outRange[4];
    for(int i=0;i<4;++i){
        const float black=bloom->visBloomLevelsRGBYOutB[i];
        const float white=bloom->visBloomLevelsRGBYOutW[i];
        outRange[i]=(white>black?white:black+epsilon)-black;
    }
    ++gfxCmdBufSourceState.constVersions[117];
    ++gfxCmdBufSourceState.constVersions[118];
    ++gfxCmdBufSourceState.constVersions[119];
    ++gfxCmdBufSourceState.constVersions[120];
    ++gfxCmdBufSourceState.constVersions[121];
    ++gfxCmdBufSourceState.constVersions[122];
    for(int i=0;i<4;++i){
        gfxCmdBufSourceState.input.consts[117][i]=outRange[i];
        gfxCmdBufSourceState.input.consts[118][i]=bloom->visBloomLevelsRGBYOutB[i];
        gfxCmdBufSourceState.input.consts[119][i]=bloom->visBloomRGBHi[i];
        gfxCmdBufSourceState.input.consts[120][i]=bloom->visBloomRGBLo[i];
        gfxCmdBufSourceState.input.consts[121][i]=bloom->visBloomYHi[i];
        gfxCmdBufSourceState.input.consts[122][i]=bloom->visBloomYLo[i];
    }
}

extern const dvar_t *r_txaaSupported;
extern const dvar_t *r_fxaa;
extern const dvar_t *store_r_dofHDR;
extern const dvar_t *store_r_bloomHiQuality;
extern const dvar_t *store_r_zombieDarkness;

static float Store_TargetWidth(unsigned char target)
{
    return static_cast<float>(static_cast<int>(store_renderTargets[target].width));
}

static float Store_TargetHeight(unsigned char target)
{
    return static_cast<float>(static_cast<int>(store_renderTargets[target].height));
}

// A full-screen pass with the filter's texture window left whole (constant 85)
static void Store_BloomFilter(const Material *material)
{
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,85,0.0f,0.0f,1.0f,1.0f);
    RB_FullScreenColoredFilter(material,0xFFFFFFFFu);
}

// The convolution's taps for a source of the size of `source`: 1.66 texels apart with r_bloomHiQuality (three
// constants), 0.75 without
static void Store_BloomConvolutionTaps(unsigned char source,bool hiQuality)
{
    ++gfxCmdBufSourceState.constVersions[107];
    gfxCmdBufSourceState.input.codeImages[28]=store_renderTargets[source].image;
    const float width=Store_TargetWidth(source);
    const float height=Store_TargetHeight(source);
    if(hiQuality){
        ++gfxCmdBufSourceState.constVersions[108];
        ++gfxCmdBufSourceState.constVersions[109];
        const float left=-1.66f/width;
        const float right=1.66f/width;
        gfxCmdBufSourceState.input.consts[107][1]=0.0f;
        gfxCmdBufSourceState.input.consts[108][1]=0.0f;
        gfxCmdBufSourceState.input.consts[108][3]=0.0f;
        gfxCmdBufSourceState.input.consts[109][1]=0.0f;
        gfxCmdBufSourceState.input.consts[107][0]=left;
        gfxCmdBufSourceState.input.consts[107][2]=right;
        gfxCmdBufSourceState.input.consts[107][3]=-1.66f/height;
        gfxCmdBufSourceState.input.consts[108][0]=left;
        gfxCmdBufSourceState.input.consts[109][3]=1.66f/height;
        gfxCmdBufSourceState.input.consts[108][2]=right;
        gfxCmdBufSourceState.input.consts[109][0]=left;
        gfxCmdBufSourceState.input.consts[109][2]=right;
    }else{
        gfxCmdBufSourceState.input.consts[107][0]=-0.75f/width;
        gfxCmdBufSourceState.input.consts[107][1]=-0.75f/height;
        gfxCmdBufSourceState.input.consts[107][2]=0.75f/width;
        gfxCmdBufSourceState.input.consts[107][3]=0.75f/height;
    }
}

// The vertical blur's taps: the column's centre and six rows, in texels of `source`
static void Store_BloomBlurYTaps(unsigned char sizeOf,unsigned char source)
{
    ++gfxCmdBufSourceState.constVersions[107];
    ++gfxCmdBufSourceState.constVersions[108];
    gfxCmdBufSourceState.input.consts[108][3]=0.0f;
    const float width=Store_TargetWidth(sizeOf);
    const float height=Store_TargetHeight(sizeOf);
    gfxCmdBufSourceState.input.codeImages[28]=store_renderTargets[source].image;
    const float centre=0.5f/width;
    gfxCmdBufSourceState.input.consts[107][0]=centre;
    gfxCmdBufSourceState.input.consts[107][1]=-4.1f/height;
    gfxCmdBufSourceState.input.consts[107][2]=-2.3f/height;
    gfxCmdBufSourceState.input.consts[107][3]=-0.5f/height;
    gfxCmdBufSourceState.input.consts[108][1]=1.3f/height;
    gfxCmdBufSourceState.input.consts[108][0]=centre;
    gfxCmdBufSourceState.input.consts[108][2]=3.1f/height;
}

// The horizontal blur's taps: six columns and the row's centre
static void Store_BloomBlurXTaps(unsigned char sizeOf,unsigned char source)
{
    ++gfxCmdBufSourceState.constVersions[107];
    ++gfxCmdBufSourceState.constVersions[108];
    gfxCmdBufSourceState.input.consts[108][3]=0.0f;
    const float width=Store_TargetWidth(sizeOf);
    const float height=Store_TargetHeight(sizeOf);
    gfxCmdBufSourceState.input.consts[107][0]=-4.1f/width;
    gfxCmdBufSourceState.input.consts[107][1]=-2.3f/width;
    gfxCmdBufSourceState.input.consts[107][2]=-0.5f/width;
    gfxCmdBufSourceState.input.codeImages[28]=store_renderTargets[source].image;
    const float centre=0.5f/height;
    gfxCmdBufSourceState.input.consts[108][0]=1.3f/width;
    gfxCmdBufSourceState.input.consts[107][3]=centre;
    gfxCmdBufSourceState.input.consts[108][1]=3.1f/width;
    gfxCmdBufSourceState.input.consts[108][2]=centre;
}

// 14075DF60  gfx_d3d/rb_postfx.cpp (Xbox 360 client MAP: RB_BloomLDR 82CD4520)
// The end of the scene: the antialiasing resolve (TXAA when it is on and supported; r_txaa is turned off when it is
// not), the high quality depth of field or the plain resolve, bloom, and the final pass into the frame buffer
// (target 2) with the colour lookup table. Bloom is a downsample of the scene (target 38), two convolutions (40, 42),
// a two-pass blur of the smallest (through 43), its combination with the middle one (41), another blur, and with
// r_bloomHiQuality one more upsample and blur (39, 38). FXAA and the zombie darkness pass follow, then the passes
// of RB_AdditionalPostFX.
void RB_BloomLDR(const GfxViewInfo *viewInfo)
{
    const GfxPostFxInfo *const postFx=static_cast<const GfxPostFxInfo *>(viewInfo->postFxInfo);
    if(store_r_txaa!=nullptr&&Dvar_GetBool(store_r_txaa)){
        if(r_txaaSupported!=nullptr&&Dvar_GetBool(r_txaaSupported)){
            RB_ResolveTXAA(viewInfo);
        }else if(store_r_txaa!=nullptr&&store_r_txaa->name!=nullptr){
            // Dvar_SetBool(r_txaa, false), inlined; the rest of the value is whatever the stack held
            DvarValue value;
            if(store_r_txaa->type==DVAR_TYPE_BOOL){
                value.enabled=false;
            }else{
                value.string="0";
            }
            Dvar_SetVariant(const_cast<dvar_t *>(store_r_txaa),value,DVAR_SOURCE_INTERNAL);
        }
    }
    const int dofQuality=store_r_dofHDR!=nullptr?Dvar_GetInt(store_r_dofHDR):0;
    GfxImage *const *sceneImage;
    if(dofQuality!=0&&(viewInfo->sceneComposition.additionalPostFX&0x40u)!=0){
        RB_DepthOfFieldHQ(const_cast<GfxViewInfo *>(viewInfo),dofQuality);
        sceneImage=&store_renderTargets[35].image;
    }else{
        if(!(store_r_txaa!=nullptr&&Dvar_GetBool(store_r_txaa))){
            StoreCmdBufContext context=gfxCmdBufContext;
            R_Resolve(&context,store_renderTargets[7].image);
            gfxCmdBufSourceState.input.codeImages[10]=store_renderTargets[7].image;
        }
        sceneImage=&store_renderTargets[7].image;
    }
    GfxBloom bloom=postFx->bloom;
    RB_SetBloomRemapConstants(&bloom);
    const bool hiQuality=store_r_bloomHiQuality!=nullptr?Dvar_GetBool(store_r_bloomHiQuality):false;

    // the scene into target 38: sixteen taps with r_bloomHiQuality, four without
    Store_SetPassTarget(38);
    Store_ClearTargetOnceForMultiGpu(38,&gfxCmdBufContext.state->prim.device);
    ++gfxCmdBufSourceState.constVersions[107];
    gfxCmdBufSourceState.input.codeImages[28]=*sceneImage;
    {
        const float width=Store_TargetWidth(7);
        const float height=Store_TargetHeight(7);
        const Material *material;
        if(hiQuality){
            ++gfxCmdBufSourceState.constVersions[108];
            ++gfxCmdBufSourceState.constVersions[109];
            ++gfxCmdBufSourceState.constVersions[110];
            material=rgp.bloomDownsampleHQ;
            const float farLeft=-2.625f/width;
            const float nearUp=-0.875f/height;
            const float nearLeft=-0.875f/width;
            const float farRight=2.625f/width;
            const float nearRight=0.875f/width;
            const float nearDown=0.875f/height;
            gfxCmdBufSourceState.input.consts[107][2]=-2.625f/height;
            gfxCmdBufSourceState.input.consts[108][2]=-2.875f/height;  // not -2.625: bugs.tsv B0078
            gfxCmdBufSourceState.input.consts[107][3]=nearUp;
            gfxCmdBufSourceState.input.consts[108][3]=nearUp;
            gfxCmdBufSourceState.input.consts[110][2]=2.875f/height;   // and not 2.625
            gfxCmdBufSourceState.input.consts[107][0]=farLeft;
            gfxCmdBufSourceState.input.consts[107][1]=nearLeft;
            gfxCmdBufSourceState.input.consts[108][0]=farRight;
            gfxCmdBufSourceState.input.consts[108][1]=nearRight;
            gfxCmdBufSourceState.input.consts[109][0]=farLeft;
            gfxCmdBufSourceState.input.consts[109][1]=nearLeft;
            gfxCmdBufSourceState.input.consts[109][2]=2.625f/height;
            gfxCmdBufSourceState.input.consts[109][3]=nearDown;
            gfxCmdBufSourceState.input.consts[110][0]=farRight;
            gfxCmdBufSourceState.input.consts[110][1]=nearRight;
            gfxCmdBufSourceState.input.consts[110][3]=nearDown;
        }else{
            material=rgp.bloomDownsample;
            gfxCmdBufSourceState.input.consts[107][0]=-1.0f/width;
            gfxCmdBufSourceState.input.consts[107][1]=-1.0f/height;
            gfxCmdBufSourceState.input.consts[107][2]=1.0f/width;
            gfxCmdBufSourceState.input.consts[107][3]=1.0f/height;
        }
        Store_BloomFilter(material);
    }

    // two convolutions, each into a smaller target
    Store_SetPassTarget(40);
    Store_ClearTargetOnceForMultiGpu(40,&gfxCmdBufContext.state->prim.device);
    Store_BloomConvolutionTaps(38,hiQuality);
    Store_BloomFilter(hiQuality?rgp.bloomDownsampleConvolutionHQ:rgp.bloomDownsampleConvolution);
    Store_SetPassTarget(42);
    Store_ClearTargetOnceForMultiGpu(42,&gfxCmdBufContext.state->prim.device);
    Store_BloomConvolutionTaps(40,hiQuality);
    Store_BloomFilter(hiQuality?rgp.bloomDownsampleConvolutionHQ:rgp.bloomDownsampleConvolution);

    // the smallest one blurred, through target 43
    Store_SetPassTarget(43);
    Store_ClearTargetOnceForMultiGpu(43,&gfxCmdBufContext.state->prim.device);
    Store_BloomBlurYTaps(43,40);  // not the convolution just drawn into 42: bugs.tsv B0079
    Store_BloomFilter(rgp.bloomBlurY);
    Store_SetPassTarget(42);
    Store_BloomBlurXTaps(42,43);
    Store_BloomFilter(rgp.bloomBlurX);

    // combined with the middle one into target 41, and that blurred through target 40
    Store_SetPassTarget(41);
    Store_ClearTargetOnceForMultiGpu(41,&gfxCmdBufContext.state->prim.device);
    gfxCmdBufSourceState.input.codeImages[28]=store_renderTargets[40].image;
    gfxCmdBufSourceState.input.codeImages[29]=store_renderTargets[42].image;
    Store_BloomFilter(rgp.bloomCombineHiLo);
    Store_SetPassTarget(40);
    Store_BloomBlurYTaps(41,41);
    Store_BloomFilter(rgp.bloomBlurY);
    Store_SetPassTarget(41);
    Store_BloomBlurXTaps(40,40);
    Store_BloomFilter(rgp.bloomBlurX);

    if(hiQuality){
        // upsampled into target 39 and blurred once more, through target 38
        Store_SetPassTarget(39);
        Store_ClearTargetOnceForMultiGpu(39,&gfxCmdBufContext.state->prim.device);
        gfxCmdBufSourceState.input.codeImages[28]=store_renderTargets[41].image;
        Store_BloomFilter(rgp.resampleFinal);
        Store_SetPassTarget(38);
        Store_BloomBlurYTaps(39,39);
        Store_BloomFilter(rgp.bloomBlurY);
        Store_SetPassTarget(39);
        Store_BloomBlurXTaps(38,38);
        Store_BloomFilter(rgp.bloomBlurX);
    }

    // the frame buffer: the scene, the bloom and the lookup table
    RB_CreateVisionLut(viewInfo);
    Store_SetPassTarget(2);
    gfxCmdBufSourceState.input.codeImages[29]=store_renderTargets[45].image;
    gfxCmdBufSourceState.input.codeImages[30]=*sceneImage;
    const Material *applyMaterial;
    if(viewInfo->drawInfrared){
        applyMaterial=rgp.bloomApplyThermal;
        gfxCmdBufSourceState.input.codeImages[41]=Image_GetProg(35);
        gfxCmdBufSourceState.input.codeImages[42]=Image_GetProg(37);
        gfxCmdBufSourceState.input.codeImages[28]=store_renderTargets[41].image;
        gfxCmdBufSourceState.input.codeImages[31]=store_renderTargets[57].image;
    }else if(hiQuality){
        ++gfxCmdBufSourceState.constVersions[107];
        applyMaterial=rgp.bloomApplyHQ;
        const float width=Store_TargetWidth(38);
        const float height=Store_TargetHeight(38);
        gfxCmdBufSourceState.input.consts[107][0]=width;
        gfxCmdBufSourceState.input.consts[107][1]=height;
        gfxCmdBufSourceState.input.consts[107][3]=1.0f/height;
        gfxCmdBufSourceState.input.consts[107][2]=1.0f/width;
        gfxCmdBufSourceState.input.codeImages[28]=store_renderTargets[39].image;
    }else{
        applyMaterial=rgp.bloomApply;
        gfxCmdBufSourceState.input.codeImages[28]=store_renderTargets[41].image;
    }
    Store_BloomFilter(applyMaterial);

    if(r_fxaa!=nullptr&&Dvar_GetBool(r_fxaa)){
        StoreCmdBufContext context=gfxCmdBufContext;
        R_Resolve(&context,store_renderTargets[7].image);
        gfxCmdBufSourceState.input.codeImages[10]=store_renderTargets[7].image;
        Store_BloomFilter(rgp.fxaaMaterial);
    }
    if(viewInfo->enableDarkness||(store_r_zombieDarkness!=nullptr&&Dvar_GetBool(store_r_zombieDarkness))){
        StoreCmdBufContext context=gfxCmdBufContext;
        R_Resolve(&context,store_renderTargets[7].image);
        ++gfxCmdBufSourceState.constVersions[107];
        gfxCmdBufSourceState.input.codeImages[28]=store_renderTargets[8].image;
        gfxCmdBufSourceState.input.codeImages[29]=store_renderTargets[7].image;
        gfxCmdBufSourceState.input.consts[107][2]=0.0f;
        gfxCmdBufSourceState.input.consts[107][3]=0.0f;
        gfxCmdBufSourceState.input.consts[107][0]=1.0f/Store_TargetWidth(8);
        gfxCmdBufSourceState.input.consts[107][1]=1.0f/Store_TargetHeight(8);
        Store_BloomFilter(rgp.zombieDarknessMaterial);
    }
    RB_AdditionalPostFX(viewInfo);
}
#endif
