// Viewer matrices, axis to Euler conversion, angle tracking and arc boundaries.
#include "universal/com_math.h"
#include "universal/q_shared.h"
#include <cmath>
#include <cstring>
#include <xmmintrin.h>

#define MS __attribute__((ms_abi))
float LinearTrackAngle(float,float,float,float);
void MatrixForViewer(const vec3_t &,const vec3_t *const,vec4_t *const);
void Axis4ToAngles(const vec4_t *const,vec3_t &);
int IsPosInsideArc(const vec3_t &,float,const vec3_t &,float,float,float,float);
static __m128 (MS *pairFn)(float,float);
extern "C" __m128 Store_SinCosPair(float yaw,float pitch){return pairFn(yaw,pitch);}
extern "C" __m128 __libm_sse2_sincosf_(float angle){return _mm_set_ps(0,0,cosf(angle),sinf(angle));}
extern "C" MS float HostAtan(float y,float x){return atan2f(y,x);}

extern "C" int RunViewMath(unsigned char *image,const unsigned *rvas,unsigned seed)
{
    using Track=float (MS *)(float,float,float,float);
    using Viewer=void (MS *)(const vec3_t &,const vec3_t *,vec4_t *);
    using Delta=float (MS *)(float,float);
    using Angles=void (MS *)(const vec4_t *,vec3_t &);
    using Arc=int (MS *)(const vec3_t &,float,const vec3_t &,float,float,float,float);
    pairFn=reinterpret_cast<decltype(pairFn)>(image+rvas[5]);
    unsigned random=seed;
    auto sample=[&](){
        random=1664525u*random+1013904223u;
        return static_cast<int>(random)/33554432.0f;
    };
    float tgt=sample()*8.0f,cur=sample()*8.0f;
    const float rate=sample()*100.0f,dt=seed%2?0.05f:sample();
    if(seed<1024){
        tgt=90.0f*(seed%12);
        cur=90.0f*((seed/12)%12);
    }else if(seed%8==0) tgt=cur+0.00001f*sample();
    const float track=reinterpret_cast<Track>(image+rvas[0])(tgt,cur,rate,dt);
    const float ours=LinearTrackAngle(tgt,cur,rate,dt);
    if(memcmp(&track,&ours,sizeof(track))) return 1;

    vec3_t origin={},axis[3]={};
    for(int i=0;i<3;++i){
        origin[i]=seed%16?sample():0.0f;
        for(int j=0;j<3;++j) axis[i][j]=seed<32?float(i==j):sample();
    }
    vec4_t ref[4]={},mtx[4]={};
    reinterpret_cast<Viewer>(image+rvas[1])(origin,axis,ref);
    MatrixForViewer(origin,axis,mtx);
    if(memcmp(ref,mtx,sizeof(ref))) return 2;
    const float delta=reinterpret_cast<Delta>(image+rvas[2])(tgt,cur);
    const float computed=AngleDelta(tgt,cur);
    if(memcmp(&delta,&computed,sizeof(delta))) return 3;

    if(seed%8==0) mtx[1]={};
    if(seed%12==0) mtx[0]={};
    mtx[0].w=sample();
    mtx[1].w=sample();
    vec3_t a={},b={};
    reinterpret_cast<Angles>(image+rvas[3])(mtx,a);
    Axis4ToAngles(mtx,b);
    if(memcmp(&a,&b,sizeof(a))) return 4;

    vec3_t pos=origin;
    float start=fabsf(sample())*5.0f,end=fabsf(sample())*5.0f;
    float radius=fabsf(sample()),height=fabsf(sample()),posRadius=seed%2?15.0f:sample();
    if(seed<256){
        pos.x+=(seed&1)?15.0f:0.0f;
        start=90.0f*((seed>>1)&3);
        end=90.0f*((seed>>3)&3);
        radius=seed&32?15.0f:0.0f;
        pos.z+=(seed&64)?height:-height;
    }else{
        pos.x+=sample();
        pos.y+=sample();
        pos.z+=sample()*0.5f;
    }
    const int arc=reinterpret_cast<Arc>(image+rvas[4])(pos,posRadius,origin,radius,start,end,height);
    return arc==IsPosInsideArc(pos,posRadius,origin,radius,start,end,height)?0:5;
}
