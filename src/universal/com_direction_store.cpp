// universal/com_math.cpp, Store builds
#define T6_SOURCE "universal/com_math.cpp"
#ifdef T6_STORE
#include "universal/q_shared.h"
#include <math.h>
#include <xmmintrin.h>

extern vec3_t bytedirs[162];
void PerpendicularVector(const vec3_t &src,vec3_t &dst);
extern "C" __m128 __libm_sse2_sincosf_(float angle);

// 00767630  universal/com_math.cpp:240 (140460930)
// I_normCDF (00760CC0) is inlined in the float entry, with its double coefficients.
float I_fnormCDF(float x)
{
    const double magnitude=fabsf(x);
    const double sign=x<0.0f?-1.0:1.0;
    const double t=1.0/(magnitude*0.2316418882663604+1.0);
    const double polynomial=((((t*1.061405429-1.453152027)*t+1.421413741)*t-0.284496736)*t
                             +0.254829592)*t;
    const double tail=exp(magnitude*magnitude*-0.4999999999999999)*polynomial;
    return static_cast<float>(((1.0-tail)*sign+1.0)*0.5);
}

// 00761390  universal/com_math.cpp:719 (140460C30)
// The server PDB describes a const reference. Use the equivalent pointer ABI to
// preserve the explicit null branch present in both executables.
unsigned char DirToByte(const vec3_t *dir)
{
    if(!dir) return 0;
    float bestDot=0.0f;
    unsigned char best=0;
    for(unsigned char i=0;i<162;++i){
        const vec3_t &candidate=bytedirs[i];
        const float dot=dir->y*candidate.y+dir->x*candidate.x+dir->z*candidate.z;
        if(dot>bestDot){
            bestDot=dot;
            best=i;
        }
    }
    return best;
}

// 00767650  universal/com_math.cpp:863 (140460CD0)
void RotatePointAroundVector(vec3_t &dst,const vec3_t &dir,const vec3_t &point,float degrees)
{
    // B0510: the Store path assumes a nonzero, normalized direction.
    const vec3_t vf=dir;
    vec3_t vr,vup;
    PerpendicularVector(vf,vr);
    vup.x=vf.z*vr.y-vf.y*vr.z;
    vup.y=vf.x*vr.z-vf.z*vr.x;
    vup.z=vf.y*vr.x-vf.x*vr.y;
    float pair[4];
    _mm_storeu_ps(pair,__libm_sse2_sincosf_(degrees*0.017453292f));
    const float sine=pair[0],cosine=pair[1];
    for(int i=0;i<3;++i){
        const float up=sine*vr[i]+cosine*vup[i];
        const float right=cosine*vr[i]+(-sine)*vup[i];
        vec3_t row;
        for(int j=0;j<3;++j) row[j]=vup[j]*up+vr[j]*right+vf[j]*vf[i];
        dst[i]=row.x*point.x+row.y*point.y+row.z*point.z;
    }
}
#endif
