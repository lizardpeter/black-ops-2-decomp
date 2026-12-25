// gfx_d3d/rb_postfx.cpp, enhanced, Direct3D (P0116, P0124; Store MP and ZM): the bloom.
//
// - B0079: a convolution nothing read is not drawn: one full-screen pass a frame less, the same picture.
// - B0078: r_bloomHiQuality's first pass takes its sixteen taps on an even grid. Its shader's weights (1/16 and 7/16 on
//   each axis) are the binomial row 1 7 21 35 35 21 7 1 read in pairs, whose centres are 0.875 and 2.625 texels out; the
//   original has 2.875 for two of the four rows.
// - B0205: above 720 lines the scene is brought to 720 first, so the first pass misses no pixel and glows don't flicker.
// The rest is src/gfx_d3d/rb_postfx_store.cpp. The Vulkan renderer's is in enhanced/gfx_vk/rb_postfx.cpp.
#if defined(T6_STORE) && !defined(T6_EXPLICIT)
#define T6_SOURCE "gfx_d3d/rb_postfx.cpp"
#include "gfx_d3d/r_store_local.h"
#include "enhanced/render_targets.h"

// src/gfx_d3d/rb_postfx_store.cpp
void RB_AdditionalPostFX(const GfxViewInfo *viewInfo);
void RB_CreateVisionLut(const GfxViewInfo *viewInfo);
void RB_DepthOfFieldHQ(GfxViewInfo *viewInfo,int quality);
void RB_ResolveTXAA(const GfxViewInfo *viewInfo);
void RB_SetBloomRemapConstants(const GfxBloom *bloom);

extern const dvar_t *r_fxaa;
extern const dvar_t *r_txaaSupported;
extern const dvar_t *store_r_bloomHiQuality;
extern const dvar_t *store_r_dofHDR;
extern const dvar_t *store_r_txaa;
extern const dvar_t *store_r_zombieDarkness;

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

static void Store_ClearTargetOnceForMultiGpu(unsigned char target,ID3D11DeviceContext *const *deviceSlot)
{
    if(DX(gpuCount)>=2&&*reinterpret_cast<unsigned char *>(&store_renderTargets[target].tail)==0){
        float zeroColor[4]={0.0f,0.0f,0.0f,0.0f};
        ID3D11DeviceContext *const device=*deviceSlot;
        T6_COM_CALL(device,50,void(WINAPI *)(void *,void *,const float *),store_renderTargets[target].colorView,zeroColor);  // ClearRenderTargetView
        *reinterpret_cast<unsigned char *>(&store_renderTargets[target].tail)=1;
    }
}

static void Store_SetPassTarget(unsigned char target)
{
    gfxCmdBufSourceState.viewportBehavior=s_viewportBehaviorForRenderTarget[target];
    gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[target].width;
    gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[target].height;
    StoreCmdBufContext context=gfxCmdBufContext;
    R_SetRenderTarget(&context,target);
}

static float Store_TargetWidth(unsigned char target)
{
    return static_cast<float>(static_cast<int>(store_renderTargets[target].width));
}

static float Store_TargetHeight(unsigned char target)
{
    return static_cast<float>(static_cast<int>(store_renderTargets[target].height));
}

static void Store_BloomFilter(const Material *material)
{
    Store_UpdateCodeConstant(&gfxCmdBufSourceState,85,0.0f,0.0f,1.0f,1.0f);
    RB_FullScreenColoredFilter(material,0xFFFFFFFFu);
}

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

// src: Store MP 14075DF60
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

    // P0124 (B0205): the scene on 720 lines first, the size the taps below are for. Four taps a quarter of a line of the
    // new size out read every pixel of a scene of up to 2880 lines. The material is the one that averages and no more;
    // the next pass's shader also squares and remaps the average, so it can't be the one that shrinks.
    unsigned char source=7;
    if(store_renderTargets[BLOOM_SOURCE_TARGET].image!=nullptr){
        Store_SetPassTarget(BLOOM_SOURCE_TARGET);
        Store_ClearTargetOnceForMultiGpu(BLOOM_SOURCE_TARGET,&gfxCmdBufContext.state->prim.device);
        ++gfxCmdBufSourceState.constVersions[107];
        gfxCmdBufSourceState.input.codeImages[28]=*sceneImage;
        const float x=0.25f/Store_TargetWidth(BLOOM_SOURCE_TARGET);
        const float y=0.25f/Store_TargetHeight(BLOOM_SOURCE_TARGET);
        gfxCmdBufSourceState.input.consts[107][0]=-x;
        gfxCmdBufSourceState.input.consts[107][1]=-y;
        gfxCmdBufSourceState.input.consts[107][2]=x;
        gfxCmdBufSourceState.input.consts[107][3]=y;
        Store_BloomFilter(rgp.bloomDownsampleConvolution);
        source=BLOOM_SOURCE_TARGET;
    }

    // the scene into target 38: sixteen taps with r_bloomHiQuality, four without
    Store_SetPassTarget(38);
    Store_ClearTargetOnceForMultiGpu(38,&gfxCmdBufContext.state->prim.device);
    ++gfxCmdBufSourceState.constVersions[107];
    gfxCmdBufSourceState.input.codeImages[28]=source==7?*sceneImage:store_renderTargets[source].image;
    {
        const float width=Store_TargetWidth(source);
        const float height=Store_TargetHeight(source);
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
            gfxCmdBufSourceState.input.consts[108][2]=-2.625f/height;
            gfxCmdBufSourceState.input.consts[107][3]=nearUp;
            gfxCmdBufSourceState.input.consts[108][3]=nearUp;
            gfxCmdBufSourceState.input.consts[110][2]=2.625f/height;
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

    // a convolution into a smaller target
    Store_SetPassTarget(40);
    Store_ClearTargetOnceForMultiGpu(40,&gfxCmdBufContext.state->prim.device);
    Store_BloomConvolutionTaps(38,hiQuality);
    Store_BloomFilter(hiQuality?rgp.bloomDownsampleConvolutionHQ:rgp.bloomDownsampleConvolution);
    // B0079: the original drew a second one from 40 into 42 here, which nothing read: the blur below starts from 40

    // the smallest one blurred, through target 43
    Store_SetPassTarget(43);
    Store_ClearTargetOnceForMultiGpu(43,&gfxCmdBufContext.state->prim.device);
    Store_BloomBlurYTaps(43,40);
    Store_BloomFilter(rgp.bloomBlurY);
    Store_SetPassTarget(42);
    Store_ClearTargetOnceForMultiGpu(42,&gfxCmdBufContext.state->prim.device);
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
