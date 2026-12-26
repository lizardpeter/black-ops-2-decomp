// Original colour math compared against the reconstruction with the same CRT sine/cosine pair.
#include "universal/com_math_color_store.h"
#include <cmath>
#include <cstring>
#include <xmmintrin.h>

#define MS __attribute__((ms_abi))

// The Store constants corresponding to the statics in the server PDB. Verify each against the
// mapped build so an incorrect matrix or global address does not pass through quantization.
extern const vec4_t sRGBtoXYZ[4]={
    {{0.4124f,0.2126f,0.0193f,0}},{{0.3576f,0.7152f,0.1192f,0}},{{0.1805f,0.0722f,0.9505f,0}},{{0,0,0,1}}
};
extern const vec4_t XYZtosRGB[4]={
    {{3.24071f,-0.969258f,0.0556352f,0}},{{-1.53726f,1.87599f,-0.203996f,0}},
    {{-0.498571f,0.0415557f,1.05707f,0}},{{0,0,0,1}}
};
extern const vec4_t bradfordMA[4]={
    {{0.8951f,-0.7502f,0.0389f,0}},{{0.2664f,1.7135f,-0.0685f,0}},{{-0.1614f,0.0367f,1.0296f,0}},{{0,0,0,1}}
};
extern const vec4_t bradfordMI[4]={
    {{0.986993f,0.432305f,-0.008529f,0}},{{-0.147054f,0.51836f,0.040043f,0}},
    {{0.159963f,0.049291f,0.968487f,0}},{{0,0,0,1}}
};

static __m128 (MS *sinCos)(float);
extern "C" __m128 __libm_sse2_sincosf_(float angle){return sinCos(angle);}

extern "C" int CompareColors(unsigned char *image,const unsigned *rvas,unsigned seed)
{
    using White=void (MS *)(float,vec4_t &);
    using Matrix=void (MS *)(vec4_t *,float);
    auto *data=image+rvas[4];
    if(memcmp(XYZtosRGB,data,64)||memcmp(bradfordMI,data+64,64)||
       memcmp(bradfordMA,data+128,64)||memcmp(sRGBtoXYZ,data+192,64)) return 4;
    sinCos=reinterpret_cast<decltype(sinCos)>(image+rvas[3]);

    const float bounds[]={0.0f,-1.0f,1666.9999f,1667.0f,2221.9998f,2222.0f,3999.9998f,4000.0f,
                          6500.0f,25000.0f,25001.0f,INFINITY,-INFINITY,NAN};
    const float temp=seed<14?bounds[seed]:1667.0f+static_cast<float>(seed*2654435761u)/184070.0f;
    alignas(16) vec4_t a[4]={},b[4]={};
    reinterpret_cast<White>(image+rvas[0])(temp,a[0]);
    colorTempToXYZ(temp,b[0]);
    if(memcmp(a,b,sizeof(a))) return 1;
    reinterpret_cast<Matrix>(image+rvas[1])(a,temp);
    colorTempMatrix(b,temp);
    if(memcmp(a,b,sizeof(a))) return 2;
    const float hue=seed<16?45.0f*seed-360.0f:static_cast<int>(seed*1664525u+1013904223u)/3000000.0f;
    reinterpret_cast<Matrix>(image+rvas[2])(a,hue);
    colorHueMatrix(b,hue);
    if(memcmp(a,b,sizeof(a))) return 3;
    return 0;
}
