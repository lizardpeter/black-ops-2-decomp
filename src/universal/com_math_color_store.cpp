// universal/com_math.cpp, Store builds
#define T6_SOURCE "universal/com_math.cpp"
#ifdef T6_STORE
#include "universal/com_math_color_store.h"
#include "t6_static.h"
#include <math.h>
#include <xmmintrin.h>

extern "C" __m128 __libm_sse2_sincosf_(float angle);

// 007668B0  universal/com_math.cpp:4781 (140463BB0)
// Approximate the Planckian locus in xy chromaticity, then return XYZ with unit luminance.
void colorTempToXYZ(float colorTemp,vec4_t &xyz)
{
    const double lowerBounded=colorTemp>=1667.0f?static_cast<double>(colorTemp):1667.0;
    const double temp=lowerBounded<25000.0?lowerBounded:25000.0;
    const double inv=1.0/temp;
    const double inv2=1.0/(temp*temp);
    const double inv3=1.0/(temp*temp*temp);
    double x,y;
    if(temp<4000.0){
        x=inv*877.6956-(inv2*234358.0+inv3*266123900.00000003)+0.17991;
        if(temp<2222.0){
            y=x*2.18555832-(x*x*1.3481102+x*x*x*1.1063814)-0.20219683;
        }else{
            y=x*2.09137015-(x*x*1.37418593+x*x*x*0.9549476)-0.16748867;
        }
    }else{
        x=inv2*2107037.9-inv3*3025846900.0+inv*222.63469999999998+0.24039;
        y=x*x*x*3.081758-x*x*5.8733867+x*3.75112997-0.37001483;
    }
    const double invY=1.0/y;
    xyz.x=static_cast<float>(invY*x);
    xyz.y=1.0f;
    xyz.z=static_cast<float>((1.0-x-y)*invY);
    xyz.w=1.0f;
}

T6_STATIC const vec4_t sRGBtoXYZ[4] T6_AT("", "sRGBtoXYZ");
T6_STATIC const vec4_t bradfordMA[4] T6_AT("", "bradfordMA");
T6_STATIC const vec4_t bradfordMI[4] T6_AT("", "bradfordMI");
T6_STATIC const vec4_t XYZtosRGB[4] T6_AT("", "XYZtosRGB");

static vec4_t Store_BradfordWhite(const vec4_t &xyz)
{
    vec4_t white;
    for(int i=0;i<4;++i){
        white.v[i]=xyz.w*bradfordMA[3].v[i]+xyz.z*bradfordMA[2].v[i]+
                   xyz.y*bradfordMA[1].v[i]+xyz.x*bradfordMA[0].v[i];
    }
    return white;
}

static void Store_QuantizeColorMatrix(vec4_t *matrix)
{
    for(int row=0;row<3;++row)
        for(int col=0;col<3;++col)
            matrix[row].v[col]=floorf(matrix[row].v[col]*1024.0f+0.5f)*(1.0f/1024.0f);
}

// 00766A60  universal/com_math.cpp:4818 (140463D50)
void colorTempMatrix(vec4_t *const finalMatrix,float colorTemp)
{
    vec4_t referenceXYZ,targetXYZ;
    colorTempToXYZ(6500.0f,referenceXYZ);
    colorTempToXYZ(colorTemp,targetXYZ);
    const vec4_t reference=Store_BradfordWhite(referenceXYZ);
    const vec4_t target=Store_BradfordWhite(targetXYZ);
    vec4_t ratio[4]={};
    for(int i=0;i<3;++i) ratio[i].v[i]=target.v[i]/reference.v[i];
    ratio[3].w=1.0f;
    vec4_t adaptation[4];
    Store_MultiplyColorMatrices(bradfordMA,ratio,adaptation);
    Store_MultiplyColorMatrices(adaptation,bradfordMI,adaptation);
    Store_MultiplyColorMatrices(sRGBtoXYZ,adaptation,adaptation);
    Store_MultiplyColorMatrices(adaptation,XYZtosRGB,finalMatrix);
    Store_QuantizeColorMatrix(finalMatrix);
}

// 00767030  universal/com_math.cpp:4863 (1404645C0)
// Rotate in the two chroma axes, keeping luminance fixed.
void colorHueMatrix(vec4_t *const finalMatrix,float hue)
{
    const vec4_t basis[4]={
        {{0.816496551f,0.0f,0.534510851f,0.0f}},
        {{-0.408248276f,0.70710665f,1.05551159f,0.0f}},
        {{-0.408248276f,-0.707106769f,0.142048225f,0.0f}},
        {{0.0f,0.0f,0.0f,1.0f}}
    };
    const vec4_t inverse[4]={
        {{0.846788526f,-0.377956212f,-0.377956241f,0.0f}},
        {{-0.372928053f,0.334178686f,-1.08003473f,0.0f}},
        {{0.577350199f,0.577350199f,0.577350199f,0.0f}},
        {{0.0f,0.0f,0.0f,1.0f}}
    };
    float trig[4];
    _mm_storeu_ps(trig,__libm_sse2_sincosf_(hue*0.0174532f));
    const float s=trig[0],c=trig[1];
    const vec4_t rotation[4]={{{c,s,0,0}},{{-s,c,0,0}},{{0,0,1,0}},{{0,0,0,1}}};
    vec4_t rotated[4];
    Store_MultiplyColorMatrices(basis,rotation,rotated);
    Store_MultiplyColorMatrices(rotated,inverse,finalMatrix);
    Store_QuantizeColorMatrix(finalMatrix);
}
#endif
