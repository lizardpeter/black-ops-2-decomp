// gfx_d3d/rb_postfx.cpp, Store builds
#define T6_SOURCE "gfx_d3d/rb_postfx.cpp"
#ifdef T6_STORE
#include "gfx_d3d/rb_postfx_local.h"
#include "universal/com_math_color_store.h"

extern "C" int store_uiRefresh_hiresActive;

// The inlined colorSaturationMatrix (CoDMPServer_PC 00767570) weights green twice as heavily.
static void Store_ApplySaturation(vec4_t *matrix,float saturation)
{
    const float remaining=1.0f-saturation;
    const float rb=remaining*0.25f;
    const float g=remaining*0.5f;
    const vec4_t adjust[4]={
        {{rb+saturation,rb,rb,0.0f}},
        {{g,g+saturation,g,0.0f}},
        {{rb,rb,rb+saturation,0.0f}},
        {{0.0f,0.0f,0.0f,1.0f}}
    };
    Store_MultiplyColorMatrices(matrix,adjust,matrix);
}

// 14075AF50  RB_SetVisionSetColorCorrection
void RB_SetVisionSetColorCorrection(const GfxViewInfo *viewInfo)
{
    const GfxPostFxInfo *post=static_cast<const GfxPostFxInfo *>(viewInfo->postFxInfo);
    const float *const start=post->visColorRangeS;
    const float *const end=post->visColorRangeE;
    // Keep the two falling and two rising ramps nonempty. The last begins after the third ends.
    const float step=1.0f/4096.0f;
    const float end0=end[0]>start[0]?end[0]:start[0]+step;
    const float start1=start[1]>=end[1]?end[1]-step:start[1];
    const float start2=start[2]>=end[2]?end[2]-step:start[2];
    const float start3=start[3]>end[2]?start[3]:end[2]+step;
    const float end3=end[3]>start3?end[3]:start3+step;
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,107,1.0f/(start[0]-end0),1.0f/(end[1]-start1),
                             1.0f/(end[2]-start2),1.0f/(start3-end3));
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,108,end0/(end0-start[0]),start1/(start1-end[1]),
                             start2/(start2-end[2]),end3/(end3-start3));

    auto upload=[](unsigned index,const float *v){
        Store_UpdateCodeConstant(&gfxCmdBufSourceState,index,v[0],v[1],v[2],v[3]);
    };
    upload(109,post->visColorShadowMatrixR);
    upload(110,post->visColorMidtoneMatrixR);
    upload(111,post->visColorHilightMatrixR);
    upload(112,post->visColorShadowMatrixG);
    upload(113,post->visColorMidtoneMatrixG);
    upload(114,post->visColorHilightMatrixG);
    upload(115,post->visColorShadowMatrixB);
    upload(116,post->visColorMidtoneMatrixB);
    upload(117,post->visColorHilightMatrixB);
    const float *const weights=post->visColorFinalSaturation;
    const float norm=1.0f/(weights[0]+weights[1]+weights[2]); // B0493: no zero-sum fallback
    upload(118,post->visColorFinalGamma);
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,119,weights[0]*norm,weights[1]*norm,weights[2]*norm,weights[3]);
    upload(120,post->visColorFinalBlend);

    if(!post->useColorControl){
        Store_UpdateCodeConstant(&gfxCmdBufSourceState,34,1.0f,0.0f,0.0f,0.0f);
        Store_UpdateCodeConstant(&gfxCmdBufSourceState,35,0.0f,1.0f,0.0f,0.0f);
        Store_UpdateCodeConstant(&gfxCmdBufSourceState,36,0.0f,0.0f,1.0f,0.0f);
        return;
    }
    alignas(16) vec4_t matrix[4],hue[4];
    const float saturation=post->colorSaturation;
    colorTempMatrix(matrix,post->colorTemp);
    post=static_cast<const GfxPostFxInfo *>(viewInfo->postFxInfo);
    colorHueMatrix(hue,post->colorHue);
    post=static_cast<const GfxPostFxInfo *>(viewInfo->postFxInfo);
    vec4_t scale[4]={};
    for(int i=0;i<3;++i) scale[i].v[i]=post->colorScale[i];
    scale[3].w=1.0f;
    Store_ApplySaturation(matrix,saturation);
    Store_MultiplyColorMatrices(matrix,hue,matrix);
    Store_MultiplyColorMatrices(matrix,scale,matrix);
    for(int i=0;i<3;++i)
        Store_UpdateCodeConstant(&gfxCmdBufSourceState,34+i,matrix[0].v[i],matrix[1].v[i],matrix[2].v[i],0.0f);
}

// 140761540  Xbox 360 MAP: RB_ReviveFX 82CD3D30
void RB_ReviveFX(const GfxViewInfo *viewInfo)
{
    if(store_uiRefresh_hiresActive) return;
    // B0081: the Store omits the unused destination argument here too. The blur always uses 13.
    RB_GaussianFilterImage(6.4f,7,13);
    Store_SetPassTarget(4);
    gfxCmdBufSourceState.input.codeImages[8]=store_renderTargets[7].image;
    const GfxReviveFx &fx=static_cast<const GfxPostFxInfo *>(viewInfo->postFxInfo)->reviveFx;
    alignas(16) vec4_t matrix[4];
    colorTempMatrix(matrix,fx.reviveEdgeColorTemp);
    Store_ApplySaturation(matrix,fx.reviveEdgeSaturation);
    for(int i=0;i<3;++i){
        const float contrast=fx.reviveEdgeContrast[i];
        const float gain=contrast*fx.reviveEdgeScale[i];
        float *const row=gfxCmdBufSourceState.input.consts[107+i];
        for(int j=0;j<3;++j) row[j]=matrix[j].v[i]*gain;
        row[3]=(1.0f-contrast)*0.5f+fx.reviveEdgeOffset[i];
        ++gfxCmdBufSourceState.constVersions[107+i];
    }
    float *const mask=gfxCmdBufSourceState.input.consts[110];
    mask[0]=fx.reviveEdgeMaskAdjust;
    mask[1]=fx.reviveEdgeAmount;
    mask[2]=mask[3]=0.0f;
    ++gfxCmdBufSourceState.constVersions[110];
    RB_Filter(rgp.reviveFXMaterial,viewInfo);
}
#endif
