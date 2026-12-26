// universal/com_math.cpp, Store builds
#define T6_SOURCE "universal/com_math.cpp"
#ifdef T6_STORE
#include "universal/q_shared.h"
#include <math.h>
#include <stdint.h>
#include <xmmintrin.h>

void PerpendicularVector(const vec3_t &src,vec3_t &dst);
extern "C" __m128 __libm_sse2_sincosf_(float angle);

// 00763580  universal/com_math.cpp:2175 (1404622D0)
void QuatSlerp(const vec4_t &from,const vec4_t &to,float frac,vec4_t &result)
{
    const float dot=(to.y*from.y+to.x*from.x)+(to.z*from.z+to.w*from.w);
    const float cosine=fabsf(dot);
    float scaleFrom=1.0f-frac;
    // B0508: nearly parallel inputs use linear interpolation without renormalizing.
    if(cosine<=0.95f){
        const float angle=acosf(cosine);
        const float invSin=1.0f/sinf(angle);
        scaleFrom=sinf(scaleFrom*angle)*invSin;
        frac=sinf(angle*frac)*invSin;
    }
    for(int i=0;i<4;++i){
        const float a=from.v[i]*scaleFrom;
        const float b=to.v[i]*frac;
        result.v[i]=dot<0.0f?a-b:a+b;
    }
}

static void Store_RotateLightView(const vec3_t &forward,const vec3_t &right,const vec3_t &up,
                                  float sine,float cosine,vec4_t *mtx)
{
    // The original packed matrix product sums rows 3+1 and 2+0 separately.
    const vec4_t rotation[4]={
        {{cosine,-sine,0.0f,0.0f}},{{sine,cosine,0.0f,0.0f}},
        {{0.0f,0.0f,1.0f,0.0f}},{{0.0f,0.0f,0.0f,1.0f}}
    };
    const vec4_t basis[4]={
        {{right.x,up.x,forward.x,0.0f}},{{right.y,up.y,forward.y,0.0f}},
        {{right.z,up.z,forward.z,0.0f}},{{0.0f,0.0f,0.0f,1.0f}}
    };
    // B0509: Store rounds the output address down before its aligned writes.
    vec4_t *out=reinterpret_cast<vec4_t *>(reinterpret_cast<uintptr_t>(mtx)&~uintptr_t(15));
    for(int i=0;i<4;++i){
        const vec4_t &v=basis[i];
        for(int j=0;j<4;++j){
            out[i].v[j]=(v.w*rotation[3].v[j]+v.y*rotation[1].v[j])
                       +(v.z*rotation[2].v[j]+v.x*rotation[0].v[j]);
        }
    }
}

// 007638E0  universal/com_math.cpp:2397 (1404624B0)
void SpotLightViewMatrix(const vec3_t &direction,float rotation,vec4_t *const mtx)
{
    vec3_t forward,up,right;
    for(int i=0;i<3;++i) forward[i]=-direction[i];
    PerpendicularVector(forward,up);
    right.x=forward.y*up.z-forward.z*up.y;
    right.y=forward.z*up.x-forward.x*up.z;
    right.z=forward.x*up.y-forward.y*up.x;
    float pair[4];
    _mm_storeu_ps(pair,__libm_sse2_sincosf_(rotation));
    Store_RotateLightView(forward,right,up,pair[0],pair[1],mtx);
}

// 00763C60  universal/com_math.cpp:2443 (140462800)
void SpotLightViewMatrixDir3(const vec3_t &dirx,const vec3_t &diry,const vec3_t &dirz,vec4_t *const mtx)
{
    // Constant-folded sine and cosine of single-precision pi.
    Store_RotateLightView(dirx,diry,dirz,-8.742278e-08f,-1.0f,mtx);
}
#endif
