// enhanced/gfx_vk/rb_imagefilter.cpp: gfx_d3d/rb_imagefilter.cpp's image filters for the Vulkan renderer: the faithful
// file (src/gfx_d3d/rb_imagefilter_store.cpp) with each Direct3D call, and each of r_store_local.h's helpers that
// makes one, the renderer's of the same name (enhanced/include/enhanced/gfx_vk/engine_objects.h), its arguments
// unchanged. Its original functions that need no change are declared, not repeated.
#define T6_SOURCE "gfx_d3d/rb_imagefilter.cpp"
#if defined(T6_STORE) && defined(T6_EXPLICIT)
#include "gfx_d3d/r_store_local.h"
#define T6_GFX_ENGINE_HELPERS
#include "enhanced/gfx_vk/engine_objects.h"

// 1407694C0: the faithful function
int RB_GaussianFilterPoints1D(float pixels,int srcRes,int dstRes,int tapLimit,float *tapOffsets,float *tapWeights);

// 1407697D0: the faithful function
void RB_GenerateGaussianFilter2D(float radius,int srcWidth,int srcHeight,int dstWidth,int dstHeight,GfxImageFilterPass *filterPass);

// 140769D70  gfx_d3d/rb_imagefilter.cpp:383 (CoDMPServer_PC 00A95630)
// Vulkan.
void RB_FilterImage(GfxImageFilter *filter)
{
    if(tess.indexCount!=0){
        RB_EndTessSurface();
    }
    for(int passIdx=0;passIdx<filter->passCount;++passIdx){
        if(passIdx==0){
            gfxCmdBufSourceState.input.codeImages[8]=filter->sourceImage;
        }else{
            gfxCmdBufSourceState.input.codeImages[8]=store_renderTargets[10-(passIdx&1)].image;
        }
        unsigned char dstTarget=(passIdx==filter->passCount-1)?filter->finalTarget:static_cast<unsigned char>(9+(passIdx&1));
        gfxCmdBufSourceState.viewportBehavior=s_viewportBehaviorForRenderTarget[dstTarget];
        gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[dstTarget].width;
        gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[dstTarget].height;
        StoreCmdBufContext ctx=gfxCmdBufContext;
        R_SetRenderTarget(&ctx,dstTarget);
        if(DX(gpuCount)>=2&&(*reinterpret_cast<unsigned char *>(&store_renderTargets[dstTarget].tail)==0)){
            float zeroColor[4]={0.0f,0.0f,0.0f,0.0f};
            ID3D11DeviceContext *dev=gfxCmdBufContext.state->prim.device;
            Vk_ClearRenderTargetView(dev,store_renderTargets[dstTarget].colorView,zeroColor);
            (*reinterpret_cast<unsigned char *>(&store_renderTargets[dstTarget].tail)=1);
        }
        const GfxImageFilterPass *pass=&filter->passes[passIdx];
        for(int k=0;k<8;++k){
            int constIdx=26+k;
            gfxCmdBufSourceState.input.consts[constIdx][0]=pass->tapOffsetsAndWeights[k][0];
            gfxCmdBufSourceState.input.consts[constIdx][1]=pass->tapOffsetsAndWeights[k][1];
            gfxCmdBufSourceState.input.consts[constIdx][2]=pass->tapOffsetsAndWeights[k][2];
            gfxCmdBufSourceState.input.consts[constIdx][3]=pass->tapOffsetsAndWeights[k][3];
            ++gfxCmdBufSourceState.constVersions[constIdx];
        }
        float w=static_cast<float>(pass->dstWidth);
        float h=static_cast<float>(pass->dstHeight);
        R_Set2D(&gfxCmdBufSourceState);
        RB_DrawStretchPic(pass->material,0.0f,0.0f,w,h,0.0f,0.0f,pass->srcWidth,pass->srcHeight,0xFFFFFFFFu);
        RB_EndTessSurface();
    }
}

// 140769FE0: the faithful function
void RB_GaussianFilterImage(float radius,unsigned char srcRenderTargetId,unsigned char dstRenderTargetId);
#endif
