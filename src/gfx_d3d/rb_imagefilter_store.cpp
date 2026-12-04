// gfx_d3d/rb_imagefilter.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/rb_imagefilter.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 1407694C0  gfx_d3d/rb_imagefilter.cpp:92 (CoDMPServer_PC 00A94B50)
int RB_GaussianFilterPoints1D(float pixels,int srcRes,int dstRes,int tapLimit,float *tapOffsets,float *tapWeights)
{
    float srcResF=static_cast<float>(srcRes);
    int scaleRatio=Store_FloorToInt(srcResF/static_cast<float>(dstRes)+0.5f);
    float baseOffset=((scaleRatio&1)!=0)?0.0f:0.5f;
    float gaussianExp=-0.5f/(pixels*pixels);
    float totalWeight=0.0f;
    if(tapLimit>0){
        for(int i=0;i<tapLimit;++i){
            float off0=static_cast<float>(i*2)+baseOffset;
            float off1=static_cast<float>(i*2+1)+baseOffset;
            float w0=expf(off0*gaussianExp*off0);
            float w1=expf(off1*gaussianExp*off1);
            if(i==0&&baseOffset==0.0f){
                w0*=0.5f;
            }
            float wSum=w1+w0;
            tapWeights[i]=wSum;
            if(wSum==0.0f){
                tapOffsets[i]=((off1+off0)*0.5f)/srcResF;
            }else{
                tapOffsets[i]=(w1*off1+w0*off0)/(wSum*srcResF);
            }
            totalWeight+=tapWeights[i];
        }
        if(totalWeight>0.00100000005f){
            float scale=0.5f/totalWeight;
            int activeTaps=tapLimit;
            for(int i=tapLimit-1;i>=0;--i){
                float w=scale*tapWeights[i];
                tapWeights[i]=w;
                if(w<0.00999999978f){
                    activeTaps=i+1;
                }
            }
            return activeTaps;
        }
    }
    tapWeights[0]=0.5f;
    return 1;
}

// 1407697D0  gfx_d3d/rb_imagefilter.cpp:180 (CoDMPServer_PC 00A95020)
void RB_GenerateGaussianFilter2D(float radius,int srcWidth,int srcHeight,int dstWidth,int dstHeight,GfxImageFilterPass *filterPass)
{
    float tapOffsetsX[2];
    float tapWeightsX[2];
    float tapOffsetsY[2];
    float tapWeightsY[2];
    RB_GaussianFilterPoints1D(radius,srcWidth,dstWidth,2,tapOffsetsX,tapWeightsX);
    RB_GaussianFilterPoints1D(radius,srcHeight,dstHeight,2,tapOffsetsY,tapWeightsY);
    float ox0=tapOffsetsX[0];
    float ox1=tapOffsetsX[1];
    float wx0=tapWeightsX[0];
    float wx1=tapWeightsX[1];
    for(int j=0;j<2;++j){
        float oy=tapOffsetsY[j];
        float wy=tapWeightsY[j];
        int base=j*4;
        filterPass->tapOffsetsAndWeights[base+0][0]=-ox0;
        filterPass->tapOffsetsAndWeights[base+0][1]=oy;
        filterPass->tapOffsetsAndWeights[base+0][2]=0.0f;
        filterPass->tapOffsetsAndWeights[base+0][3]=wy*wx0;
        filterPass->tapOffsetsAndWeights[base+1][0]=ox0;
        filterPass->tapOffsetsAndWeights[base+1][1]=oy;
        filterPass->tapOffsetsAndWeights[base+1][2]=0.0f;
        filterPass->tapOffsetsAndWeights[base+1][3]=wy*wx0;
        filterPass->tapOffsetsAndWeights[base+2][0]=-ox1;
        filterPass->tapOffsetsAndWeights[base+2][1]=oy;
        filterPass->tapOffsetsAndWeights[base+2][2]=0.0f;
        filterPass->tapOffsetsAndWeights[base+2][3]=wy*wx1;
        filterPass->tapOffsetsAndWeights[base+3][0]=ox1;
        filterPass->tapOffsetsAndWeights[base+3][1]=oy;
        filterPass->tapOffsetsAndWeights[base+3][2]=0.0f;
        filterPass->tapOffsetsAndWeights[base+3][3]=wy*wx1;
    }
    filterPass->material=store_symmetricFilterMaterial[7];
    filterPass->srcWidth=1.0f;
    filterPass->srcHeight=1.0f;
    filterPass->dstWidth=dstWidth;
    filterPass->dstHeight=dstHeight;
    filterPass->tapHalfCount=8;
}

// 140769D70  gfx_d3d/rb_imagefilter.cpp:383 (CoDMPServer_PC 00A95630)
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
            T6_COM_CALL(dev,50,void(WINAPI *)(void *,void *,const float *),store_renderTargets[dstTarget].colorView,zeroColor);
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

// 140769FE0  gfx_d3d/rb_imagefilter.cpp:423 (CoDMPServer_PC 00A95790)
void RB_GaussianFilterImage(float radius,unsigned char srcRenderTargetId,unsigned char dstRenderTargetId)
{
    (void)dstRenderTargetId;
    GfxImageFilter filter{};
    filter.finalTarget=13;
    float radiusY=static_cast<float>(static_cast<int>(vidConfig.sceneHeight))*radius*0.0020833334f;
    float radiusX=radiusY*vidConfig.aspectRatioScenePixel;
    int dstWidth=store_renderTargets[13].width;
    int dstHeight=store_renderTargets[13].height;
    int srcWidth=store_renderTargets[srcRenderTargetId].width;
    int srcHeight=store_renderTargets[srcRenderTargetId].height;
    filter.sourceImage=store_renderTargets[srcRenderTargetId].image;
    filter.passCount=RB_GenerateGaussianFilterChain(radiusX,radiusY,srcWidth,srcHeight,dstWidth,dstHeight,32,filter.passes);
    if(filter.passCount!=0){
        RB_FilterImage(&filter);
    }
}
#endif
