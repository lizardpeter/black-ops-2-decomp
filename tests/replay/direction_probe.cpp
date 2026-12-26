// Bind the Store direction table and packed sine/cosine function by build.
#include "universal/q_shared.h"
#include <cmath>
#include <cstring>
#include <xmmintrin.h>

vec3_t bytedirs[162];
float I_fnormCDF(float);
unsigned char DirToByte(const vec3_t *);
void RotatePointAroundVector(vec3_t &,const vec3_t &,const vec3_t &,float);

#define MS __attribute__((ms_abi))
static __m128 (MS *pairFn)(float);
extern "C" __m128 __libm_sse2_sincosf_(float angle){return pairFn(angle);}
extern "C" MS double HostExp(double value){return exp(value);}

extern "C" int CompareDirections(unsigned char *image,const unsigned *rvas,unsigned seed)
{
    using CDF=float (MS *)(float);
    using Byte=unsigned char (MS *)(const vec3_t *);
    using Rotate=void (MS *)(vec3_t &,const vec3_t &,const vec3_t &,float);
    pairFn=reinterpret_cast<decltype(pairFn)>(image+rvas[3]);
    memcpy(bytedirs,image+rvas[4],sizeof(bytedirs));
    unsigned random=seed;
    auto sample=[&](){
        random=1664525u*random+1013904223u;
        return static_cast<int>(random)/2147483648.0f;
    };
    const float x=seed<128?(int(seed)-64)*0.5f:sample()*10.0f;
    const float a=reinterpret_cast<CDF>(image+rvas[0])(x);
    const float b=I_fnormCDF(x);
    if(memcmp(&a,&b,sizeof(a))) return 1;

    vec3_t ref[3]={},ours[3]={};
    for(int i=0;i<3;++i){
        ref[0][i]=sample();
        ref[1][i]=sample()*100.0f;
    }
    if(seed<162) ref[0]=bytedirs[seed];
    if(seed>=162&&seed<324) ref[0]={};
    const vec3_t *dir=seed%17==0&&seed>=324?nullptr:&ref[0];
    if(reinterpret_cast<Byte>(image+rvas[1])(dir)!=DirToByte(dir)) return 2;

    const int dest=seed%3;
    const float degrees=seed<324?float(seed%8)*90.0f:sample()*720.0f;
    memcpy(ours,ref,sizeof(ref));
    reinterpret_cast<Rotate>(image+rvas[2])(ref[dest],ref[0],ref[1],degrees);
    RotatePointAroundVector(ours[dest],ours[0],ours[1],degrees);
    return memcmp(ref,ours,sizeof(ref))?3:0;
}
