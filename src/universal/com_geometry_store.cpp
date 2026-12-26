// universal/com_math.cpp, Store builds
#define T6_SOURCE "universal/com_math.cpp"
#ifdef T6_STORE
#include "universal/q_shared.h"
#include <math.h>

float Vec3Normalize(vec3_t &v);

// 007619C0  universal/com_math.cpp:1127 (140461120)
void PerpendicularVector(const vec3_t &src,vec3_t &dst)
{
    // B0502: the projection assumes a normalized source with no check in Store.
    vec3_t srcSq;
    for(int i=0;i<3;++i) srcSq[i]=src[i]*src[i];
    int axis=srcSq.y<srcSq.x?1:0;
    if(srcSq.z<srcSq[axis]) axis=2;
    const float projection=-src[axis];
    for(int i=0;i<3;++i) dst[i]=src[i]*projection;
    dst[axis]+=1.0f;
    Vec3Normalize(dst);
}

// Both segment tests project onto the line and clamp to the endpoints.
template<int N>
static float Store_SegmentDistance(const float *point,const float *start,const float *end)
{
    float ptToLine[N],segment[N];
    for(int i=0;i<N;++i){
        ptToLine[i]=point[i]-start[i];
        segment[i]=end[i]-start[i];
    }
    const auto dot=[](const float *a,const float *b){
        float value=a[1]*b[1]+a[0]*b[0];
        if constexpr(N==3) value+=a[2]*b[2];
        return value;
    };
    const float ptToLineDot=dot(ptToLine,segment);
    if(ptToLineDot<0.0f) return dot(ptToLine,ptToLine);
    const float segDot=dot(segment,segment);
    float perpendicularDelta[N];
    if(segDot<ptToLineDot){
        for(int i=0;i<N;++i) perpendicularDelta[i]=point[i]-end[i];
    }else{
        // B0503: a zero-length segment still divides by zero.
        // Keep the negation after division to preserve the NaN sign.
        const volatile float fraction=ptToLineDot/segDot;
        const volatile float scale=-fraction;
        for(int i=0;i<N;++i) perpendicularDelta[i]=scale*segment[i]+ptToLine[i];
    }
    return dot(perpendicularDelta,perpendicularDelta);
}

// 00761BC0  universal/com_math.cpp:1256 (140461220)
float PointToLineSegmentDistSq2D(const vec2_t &point,const vec2_t &start,const vec2_t &end)
{
    return Store_SegmentDistance<2>(point.v,start.v,end.v);
}

// 00761D20  universal/com_math.cpp:1285 (140461330)
float PointToLineSegmentDistSq(const vec3_t &point,const vec3_t &start,const vec3_t &end)
{
    return Store_SegmentDistance<3>(point.v,start.v,end.v);
}

// 00761F00  universal/com_math.cpp:1379 (1404614B0)
// B0504: both tests always read six planes regardless of numPlanes.
int BoxInPlanes(const vec4_t *planes,unsigned numPlanes,const vec3_t &mins,const vec3_t &maxs)
{
    for(unsigned i=0;i<6;++i){
        const vec4_t &plane=planes[i];
        bool inside=false;
        for(unsigned corner=0;corner<8;++corner){
            const float x=corner&4?maxs.x:mins.x;
            const float y=corner&2?maxs.y:mins.y;
            const float z=corner&1?maxs.z:mins.z;
            if(plane.x*x+plane.y*y+plane.z*z+plane.w<0.0f) inside=true;
        }
        if(!inside) return 0;
    }
    return 1;
}

// 00762100  universal/com_math.cpp:1403 (1404616B0)
int SphereInPlanes(const vec4_t *planes,unsigned numPlanes,const vec3_t &center,float radius)
{
    for(unsigned i=0;i<6;++i){
        const vec4_t &p=planes[i];
        if((center.y*p.y+center.x*p.x+center.z*p.z+p.w)-radius>0.0f) return 0;
    }
    return 1;
}
#endif
