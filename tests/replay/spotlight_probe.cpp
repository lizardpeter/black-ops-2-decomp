// Check the quaternion hemisphere choice and all four possible float alignments of a view matrix.
#include "universal/q_shared.h"
#include <cmath>
#include <cstring>
#include <xmmintrin.h>

void QuatSlerp(const vec4_t &,const vec4_t &,float,vec4_t &);
void SpotLightViewMatrix(const vec3_t &,float,vec4_t *const);
void SpotLightViewMatrixDir3(const vec3_t &,const vec3_t &,const vec3_t &,vec4_t *const);

#define MS __attribute__((ms_abi))
static __m128 (MS *pairFn)(float);
extern "C" __m128 __libm_sse2_sincosf_(float angle){return pairFn(angle);}
extern "C" MS float HostSin(float angle){return sinf(angle);}
extern "C" MS float HostAcos(float cosine){return acosf(cosine);}

extern "C" int CompareSpotlights(unsigned char *image,const unsigned *rvas,unsigned seed)
{
    using Interpolate=void (MS *)(const vec4_t &,const vec4_t &,float,vec4_t &);
    using Light=void (MS *)(const vec3_t &,float,vec4_t *);
    using Basis=void (MS *)(const vec3_t &,const vec3_t &,const vec3_t &,vec4_t *);
    pairFn=reinterpret_cast<decltype(pairFn)>(image+rvas[3]);
    unsigned random=seed;
    auto sample=[&](){
        random=1664525u*random+1013904223u;
        return static_cast<int>(random)/2147483648.0f;
    };
    vec4_t q[3]={},other[3]={};
    for(int i=0;i<2;++i) for(float &v:q[i].v) v=sample();
    if(seed<64){
        q[0]={};
        q[0].w=1.0f;
        const float edge[]={-1.0f,-0.95f,-0.94f,0.0f,0.94f,0.95f,0.96f,1.0f};
        q[1].w=edge[seed%8];
    }
    if(seed%11==0) for(int j=0;j<4;++j) q[1].v[j]=-q[0].v[j];
    const float frac=sample()*1.5f;
    const int dest=seed%3;
    memcpy(other,q,sizeof(q));
    reinterpret_cast<Interpolate>(image+rvas[0])(q[0],q[1],frac,q[dest]);
    QuatSlerp(other[0],other[1],frac,other[dest]);
    if(memcmp(q,other,sizeof(q))) return 1;

    vec3_t axis[3]={};
    for(int row=0;row<3;++row){
        if(seed<128) axis[row][(seed/4+row)%3]=seed&16?-1.0f:1.0f;
        else for(int i=0;i<3;++i) axis[row][i]=sample();
    }
    if(seed%13==0) axis[0]={};
    const float rotation=seed<128?0.0f:sample()*6.2831853f;
    alignas(16) vec4_t ref[5],ours[5];
    memset(ref,0x72,sizeof(ref));
    memcpy(ours,ref,sizeof(ref));
    auto shift=[&](vec4_t *m){return reinterpret_cast<vec4_t *>(m->v+seed%4);};
    reinterpret_cast<Light>(image+rvas[1])(axis[0],rotation,shift(ref));
    SpotLightViewMatrix(axis[0],rotation,shift(ours));
    if(memcmp(ref,ours,sizeof(ref))) return 2;
    reinterpret_cast<Basis>(image+rvas[2])(axis[0],axis[1],axis[2],shift(ref));
    SpotLightViewMatrixDir3(axis[0],axis[1],axis[2],shift(ours));
    return memcmp(ref,ours,sizeof(ref))?3:0;
}
