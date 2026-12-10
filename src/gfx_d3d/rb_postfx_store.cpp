// gfx_d3d/rb_postfx.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// The functions are known from the Xbox 360 client's MAP (rb_postfx.obj).
#define T6_SOURCE "gfx_d3d/rb_postfx.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"
#include <math.h>

void RB_SetVisionSetColorCorrection(const GfxViewInfo *viewInfo);  // 14075AF50
extern Material *store_createLut2dvMaterial;                         // the built-in "create_lut2dv"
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
        store_world->lutMaterial=store_createLut2dvMaterial;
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
extern Material *store_dofHqDownsampleMaterial;   // the built-in "dof_hq_downsample"
extern Material *store_dofHqBlurMaterial;         // "dof_hq_blur"
extern Material *store_dofHqFinalMaterial;        // "dof_hq_final"
extern Material *store_dofHqFinalExtraMaterial;   // "dof_hq_final_extra"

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
    RB_FullScreenColoredFilter(store_dofHqBlurMaterial,0xFFFFFFFFu);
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
        RB_FullScreenColoredFilter(store_dofHqDownsampleMaterial,0xFFFFFFFFu);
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
    const Material *const finalMaterial=quality==1?store_dofHqFinalMaterial:store_dofHqFinalExtraMaterial;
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
extern Material *store_ssaoAoMaterial;              // the built-in "ssao_ao"
extern Material *store_ssaoApplyMaterial;           // "ssao_apply"
extern Material *store_ssaoBlurMaterial;            // "ssao_blur"
extern Material *store_ssaoMinifyMaterial;          // "ssao_minify"
extern Material *store_ssaoReconstructCszMaterial;  // "ssao_reconstruct_csz"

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
    RB_FullScreenColoredFilter(store_ssaoReconstructCszMaterial,0xFFFFFFFFu);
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
        RB_FullScreenColoredFilter(store_ssaoMinifyMaterial,0xFFFFFFFFu);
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
    RB_FullScreenColoredFilter(store_ssaoAoMaterial,0xFFFFFFFFu);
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
    RB_FullScreenColoredFilter(store_ssaoBlurMaterial,0xFFFFFFFFu);
    Store_SetPassTarget(53);
    ++gfxCmdBufSourceState.constVersions[107];
    gfxCmdBufSourceState.input.consts[107][0]=0.0f;
    gfxCmdBufSourceState.input.consts[107][1]=1.0f;
    gfxCmdBufSourceState.input.consts[107][2]=0.0f;
    gfxCmdBufSourceState.input.consts[107][3]=0.0f;
    gfxCmdBufSourceState.input.codeImages[13]=store_renderTargets[54].image;
    gfxCmdBufSourceState.input.codeImageSamplerStates[13]=0x62;
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,85,0.0f,0.0f,1.0f,1.0f);
    RB_FullScreenColoredFilter(store_ssaoBlurMaterial,0xFFFFFFFFu);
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
    RB_FullScreenColoredFilter(store_ssaoApplyMaterial,0xFFFFFFFFu);
    gfxCmdBufSourceState.input.codeImages[13]=store_renderTargets[13].image;
}

extern const dvar_t *store_r_dof_bias;
extern Material *store_dofDownsampleMaterial;  // the built-in "dof_downsample"
extern Material *store_dofNearCocMaterial;     // "dof_near_coc"
extern Material *store_smallBlurMaterial;      // "small_blur"
extern Material *store_postFxDofMaterial;      // "postfx_dof"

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
    RB_FullScreenColoredFilter(store_dofDownsampleMaterial,0xFFFFFFFFu);
    RB_GaussianFilterImage(dof->nearBlur*0.25f,14,13);
    Store_SetPassTarget(9);
    Store_ClearTargetOnceForMultiGpu(9,&gfxCmdBufContext.state->prim.device);
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,85,0.0f,0.0f,1.0f,1.0f);
    RB_FullScreenColoredFilter(store_dofNearCocMaterial,0xFFFFFFFFu);
    Store_SetPassTarget(14);
    gfxCmdBufSourceState.input.codeImages[8]=store_renderTargets[9].image;
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,85,0.0f,0.0f,1.0f,1.0f);
    RB_FullScreenColoredFilter(store_smallBlurMaterial,0xFFFFFFFFu);
    Store_SetPassTarget(2);
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,85,0.0f,0.0f,1.0f,1.0f);
    RB_FullScreenColoredFilter(store_postFxDofMaterial,0xFFFFFFFFu);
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
extern void *store_txaaSceneSource;         // 14444DBF0 (name made up): the multisampled scene's shader resource view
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
    void *const msaaSource=store_txaaSceneSource;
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
#endif
