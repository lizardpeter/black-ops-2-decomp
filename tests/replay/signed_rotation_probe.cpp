// Optional axis outputs, signed orientations and quaternion operations on the same native float inputs.
#include "universal/q_shared.h"
#include "universal/com_math.h"
#include <cmath>
#include <cstring>
#include <xmmintrin.h>

#define MS __attribute__((ms_abi))
void QuatLerp(const vec4_t &,const vec4_t &,float,vec4_t &);
void QuatToAxis(const vec4_t &,vec3_t *const);
void AxisToSignedAngles(const vec3_t *const,vec3_t &);
void vectosignedangles(const vec3_t &,vec3_t &);
float vectosignedpitch(const vec3_t &);

static __m128 (MS *pairFn)(float,float);
static __m128 (MS *singleFn)(float);
extern "C" __m128 Store_SinCosPair(float yaw,float pitch){return pairFn(yaw,pitch);}
extern "C" __m128 __libm_sse2_sincosf_(float angle){return singleFn(angle);}
extern "C" MS float HostAtan(float y,float x){return atan2f(y,x);}

extern "C" int RunSignedRotation(unsigned char *image,const unsigned *rvas,unsigned seed)
{
    using Lerp=void (MS *)(const vec4_t &,const vec4_t &,float,vec4_t &);
    using Vectors=void (MS *)(const vec3_t &,vec3_t *,vec3_t *,vec3_t *);
    using Axis=void (MS *)(const vec4_t &,vec3_t *);
    using Roll=void (MS *)(const vec3_t *,vec3_t &);
    using Angles=void (MS *)(const vec3_t &,vec3_t &);
    using Pitch=float (MS *)(const vec3_t &);
    pairFn=reinterpret_cast<decltype(pairFn)>(image+rvas[6]);
    singleFn=reinterpret_cast<decltype(singleFn)>(image+rvas[7]);
    unsigned random=seed;
    auto sample=[&](){
        random=1664525u*random+1013904223u;
        return static_cast<int>(random)/1073741824.0f;
    };
    vec4_t q[3]={},ref[3]={};
    for(int i=0;i<2;++i) for(float &v:q[i].v) v=sample();
    if(seed<3) q[0]={};
    if(seed%8==0) for(int j=0;j<4;++j) q[1].v[j]=-q[0].v[j];
    memcpy(ref,q,sizeof(q));
    const float frac=sample();
    const int dest=seed%3;
    reinterpret_cast<Lerp>(image+rvas[0])(ref[0],ref[1],frac,ref[dest]);
    QuatLerp(q[0],q[1],frac,q[dest]);
    if(memcmp(ref,q,sizeof(q))) return 1;

    vec3_t angles={},first[3]={},second[3]={};
    for(int i=0;i<3;++i) angles[i]=seed<512?90.0f*((seed>>(3+2*i))&3):720.0f*sample();
    reinterpret_cast<Vectors>(image+rvas[1])(angles,seed&1?first:nullptr,seed&2?first+1:nullptr,seed&4?first+2:nullptr);
    AngleVectors(angles,seed&1?second:nullptr,seed&2?second+1:nullptr,seed&4?second+2:nullptr);
    if(memcmp(first,second,sizeof(first))) return 2;

    reinterpret_cast<Axis>(image+rvas[2])(q[0],first);
    QuatToAxis(q[0],second);
    if(memcmp(first,second,sizeof(first))) return 3;
    if(seed<64){
        memset(first,0,sizeof(first));
        first[0][seed%3]=seed&1?1.0f:-1.0f;
        if(seed%4) first[1][(seed/3)%3]=seed&2?1.0f:-1.0f;
    }else if(seed%4==0){
        for(auto &v:first) for(int i=0;i<3;++i) v[i]=sample();
    }
    vec3_t a={},b={};
    reinterpret_cast<Roll>(image+rvas[3])(first,a);
    AxisToSignedAngles(first,b);
    if(memcmp(&a,&b,sizeof(a))) return 4;

    vec3_t vec=first[0];
    if(seed%11==0) vec.x=vec.y=0.0f;
    if(seed%19==0) vec={};
    reinterpret_cast<Angles>(image+rvas[4])(vec,a);
    vectosignedangles(vec,b);
    if(memcmp(&a,&b,sizeof(a))) return 5;
    const float pitch=reinterpret_cast<Pitch>(image+rvas[5])(vec);
    const float ours=vectosignedpitch(vec);
    return memcmp(&pitch,&ours,sizeof(pitch))?6:0;
}
