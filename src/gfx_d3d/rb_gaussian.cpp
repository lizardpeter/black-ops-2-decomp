// gfx_d3d/rb_imagefilter.cpp, Store builds
#define T6_SOURCE "gfx_d3d/rb_imagefilter.cpp"
#ifdef T6_STORE
#include "gfx_d3d/rb_postfx_local.h"

// Inlined RB_GenerateGaussianFilter1D (CoDMPServer_PC 00A94E60).
static void Store_GaussianPass(float radius,int width,int height,int axis,GfxImageFilterPass *pass)
{
    float offsets[8],weights[8];
    const int resolution=axis==0?width:height;
    const int taps=RB_GaussianFilterPoints1D(radius,resolution,resolution,8,offsets,weights);
    pass->material=store_symmetricFilterMaterial[taps-1];
    pass->tapHalfCount=taps;
    for(int i=0;i<8;++i){
        pass->tapOffsetsAndWeights[i][axis]=offsets[i];
        pass->tapOffsetsAndWeights[i][1-axis]=0.0f;
        pass->tapOffsetsAndWeights[i][2]=0.0f;
        pass->tapOffsetsAndWeights[i][3]=weights[i];
    }
    pass->srcWidth=1.0f;
    pass->srcHeight=1.0f;
    pass->dstWidth=width;
    pass->dstHeight=height;
}

// 140769980  gfx_d3d/rb_imagefilter.cpp:224 (CoDMPServer_PC 00A951B0)
int RB_GenerateGaussianFilterChain(float radiusX,float radiusY,int srcWidth,int srcHeight,
                                   int dstWidth,int dstHeight,int passLimit,GfxImageFilterPass *filterPass)
{
    // B0494: the Store specializes this to its callers' 32-pass array and never reads passLimit.
    (void)passLimit;
    const float minRadius=0.32950512f;
    const float max2D=1.3895605f;
    const float max1D=6.4977503f;
    const float maxVariance=42.22076f;
    int count=0;
    if(srcWidth!=dstWidth||srcHeight!=dstHeight){
        // Resample with a common two-dimensional blur and carry the remaining variance in destination pixels.
        const float smaller=radiusY-radiusX>=0.0f?radiusX:radiusY;
        const float radius=smaller<max2D?smaller:max2D;
        const float variance=radius*radius;
        radiusX=sqrtf(fabsf(radiusX*radiusX-variance))*dstWidth/srcWidth;
        radiusY=sqrtf(fabsf(radiusY*radiusY-variance))*dstHeight/srcHeight;
        RB_GenerateGaussianFilter2D(radius,srcWidth,srcHeight,dstWidth,dstHeight,&filterPass[count++]);
    }
    while(count<32&&(radiusX>=minRadius||radiusY>=minRadius)){
        if(!(fabsf(radiusX-radiusY)>=minRadius)){
            const float mean=(radiusX+radiusY)*0.5f;
            if(!(mean>max2D)){
                RB_GenerateGaussianFilter2D(mean,dstWidth,dstHeight,dstWidth,dstHeight,&filterPass[count++]);
                break;
            }
        }
        // At exactly max1D the X path subtracts one variance and the Y path consumes the radius outright.
        const int axis=radiusX>radiusY?0:1;
        float &remaining=axis==0?radiusX:radiusY;
        float radius=remaining;
        if(axis==0?remaining>=max1D:remaining>max1D){
            radius=max1D;
            remaining=sqrtf(remaining*remaining-maxVariance);
        }else{
            remaining=0.0f;
        }
        Store_GaussianPass(radius,dstWidth,dstHeight,axis,&filterPass[count++]);
    }
    return count;
}

// 14076A080  gfx_d3d/rb_imagefilter.cpp:460 (CoDMPServer_PC 00A95890)
void RB_GaussianFilter(float radiusX,float radiusY,unsigned char srcRenderTargetId,
                       unsigned char dstRenderTargetId,unsigned char tmpRenderTargetId)
{
    const int srcWidth=store_renderTargets[srcRenderTargetId].width;
    const int srcHeight=store_renderTargets[srcRenderTargetId].height;
    const int dstWidth=store_renderTargets[dstRenderTargetId].width;
    const int dstHeight=store_renderTargets[dstRenderTargetId].height;
    GfxImageFilter filter;
    filter.passCount=RB_GenerateGaussianFilterChain(radiusX,radiusY,srcWidth,srcHeight,dstWidth,dstHeight,32,filter.passes);
    // The Store alternates the two targets so the last pass lands on dst. Only one-pass in-place
    // filtering gets a separate resolve (B0495).
    const bool resolve=filter.passCount==1&&srcRenderTargetId==dstRenderTargetId;
    unsigned char source=srcRenderTargetId;
    unsigned char target=(filter.passCount&1)&&!resolve?dstRenderTargetId:tmpRenderTargetId;
    for(int i=0;i<filter.passCount;++i){
        filter.passes[i].src=source;
        filter.passes[i].dst=target;
        source=target;
        target=target==dstRenderTargetId?tmpRenderTargetId:dstRenderTargetId;
    }
    for(int i=0;i<filter.passCount;++i){
        const GfxImageFilterPass &pass=filter.passes[i];
        for(int j=0;j<8;++j){
            memcpy(gfxCmdBufSourceState.input.consts[26+j],pass.tapOffsetsAndWeights[j],sizeof(pass.tapOffsetsAndWeights[j]));
            ++gfxCmdBufSourceState.constVersions[26+j];
        }
        Store_SetPassTarget(pass.dst);
        R_Set2D(&gfxCmdBufSourceState);
        gfxCmdBufSourceState.input.codeImages[8]=store_renderTargets[pass.src].image;
        RB_DrawStretchPic(pass.material,0.0f,0.0f,static_cast<float>(dstWidth),static_cast<float>(dstHeight),
                          0.0f,0.0f,1.0f,1.0f,0xffffffffu);
        RB_EndTessSurface();
    }
    if(resolve){
        StoreCmdBufContext context=gfxCmdBufContext;
        R_Resolve(&context,store_renderTargets[dstRenderTargetId].image);
    }
}
#endif
