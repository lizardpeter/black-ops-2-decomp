// Compare complete outputs and their guard bytes, including unused row and slice padding.
#include "gfx_d3d/r_store_local.h"
#include <math.h>

void R_ConvertColorToBytes(const float *,unsigned char *);
void RB_GetSceneDepthOfFieldEquation(float,float,float,float,float *,float);
extern "C" {
unsigned char store_colorBytePermute[16];
}
unsigned int s_modelLightingRowPitch;
unsigned int s_modelLightingDepthDelta;

extern "C" int CheckRendererPacking(unsigned char *image,const unsigned int *rvas,unsigned int seed)
{
    using Color=void (__attribute__((ms_abi)) *)(const float *,unsigned char *);
    using Dof=void (__attribute__((ms_abi)) *)(float,float,float,float,float *,float);
    using Sample=void (__attribute__((ms_abi)) *)(const GfxDecodedLightGridColors *,unsigned char *);
    unsigned int random=seed;
    auto next=[&](){return random=1664525u*random+1013904223u;};
    const float special[]={0.0f,0.5f,1.0f,32.0f,0.5f/255.0f,-1.0f,INFINITY,-INFINITY,NAN};
    auto value=[&](float range){
        return (next()>>29)==0?special[next()%9]:(static_cast<int>(next()>>12)-200000)*range/524288.0f;
    };
    const float rgba[]={value(1.0f),value(1.0f),value(1.0f),value(1.0f)};
    for(unsigned int i=0;i<16;++i)
        store_colorBytePermute[i]=seed%3==0?4*(3-i%4):seed%3==1?4*i%16:(next()>>27);
    memcpy(image+rvas[3],store_colorBytePermute,16);
    unsigned char expected[12]={},actual[12]={};
    reinterpret_cast<Color>(image+rvas[0])(rgba,expected+4);
    R_ConvertColorToBytes(rgba,actual+4);
    if(memcmp(expected,actual,sizeof(expected))) return 1;

    float a=value(32.0f),b=value(32.0f),c=value(64.0f),d=value(64.0f),z=value(4.0f);
    if(seed%8==0) a=b;
    if(seed%8==1) c=d;
    if(seed%8==2) z=0.0f;
    float first[6]={},second[6]={};
    reinterpret_cast<Dof>(image+rvas[1])(a,b,c,d,first+1,z);
    RB_GetSceneDepthOfFieldEquation(a,b,c,d,second+1,z);
    if(memcmp(first,second,sizeof(first))) return 2;

    GfxDecodedLightGridColors colors;
    for(auto &v:colors.rgb)
        for(float &channel:v) channel=value(32.0f);
    s_modelLightingRowPitch=16+4*(seed%12);
    s_modelLightingDepthDelta=s_modelLightingRowPitch+4*(seed%7);
    memcpy(image+rvas[4],&s_modelLightingRowPitch,4);
    memcpy(image+rvas[5],&s_modelLightingDepthDelta,4);
    unsigned char original[1152],converted[1152];
    memset(original,0xa5,sizeof(original));
    memset(converted,0xa5,sizeof(converted));
    reinterpret_cast<Sample>(image+rvas[2])(&colors,original+8);
    R_ConvertModelLightingSample(&colors,converted+8);
    return memcmp(original,converted,sizeof(original))?3:0;
}
