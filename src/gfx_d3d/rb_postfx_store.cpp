// gfx_d3d/rb_postfx.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// The functions are known from the Xbox 360 client's MAP (rb_postfx.obj).
#define T6_SOURCE "gfx_d3d/rb_postfx.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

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
    if(DX(gpuCount)>=2&&*reinterpret_cast<unsigned char *>(&store_renderTargets[45].tail)==0){
        // with more than one GPU the target is cleared the first time, so no frame depends on another GPU's copy
        float zeroColor[4]={0.0f,0.0f,0.0f,0.0f};
        ID3D11DeviceContext *const device=gfxCmdBufContext.state->prim.device;
        T6_COM_CALL(device,50,void(WINAPI *)(void *,void *,const float *),store_renderTargets[45].colorView,zeroColor);  // ClearRenderTargetView
        *reinterpret_cast<unsigned char *>(&store_renderTargets[45].tail)=1;
    }
    Material *const lutMaterial=store_world->lutMaterial;
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,85,0.0f,0.0f,1.0f,1.0f);
    RB_FullScreenColoredFilter(lutMaterial,0xFFFFFFFFu);
    float softClip=store_exp_softclip!=nullptr?Dvar_GetFloat(store_exp_softclip):0.0f;
    softClip=softClip>(1.0f/1024.0f)?softClip:(1.0f/1024.0f);
    const float scale=-1.442695f/softClip;
    const float linear=1.0f-softClip;
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,120,scale,-(scale*linear),softClip,linear);
}
#endif
