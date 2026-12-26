// Compare projections, distances and six-plane visibility against the native Store routines.
#include "universal/q_shared.h"
#include <cmath>
#include <cstring>

void PerpendicularVector(const vec3_t &,vec3_t &);
float PointToLineSegmentDistSq2D(const vec2_t &,const vec2_t &,const vec2_t &);
float PointToLineSegmentDistSq(const vec3_t &,const vec3_t &,const vec3_t &);
int BoxInPlanes(const vec4_t *,unsigned,const vec3_t &,const vec3_t &);
int SphereInPlanes(const vec4_t *,unsigned,const vec3_t &,float);

#define MS __attribute__((ms_abi))
extern "C" int CompareGeometry(unsigned char *image,const unsigned *rvas,unsigned seed)
{
    using Project=void (MS *)(const vec3_t &,vec3_t &);
    using Dist2=float (MS *)(const vec2_t &,const vec2_t &,const vec2_t &);
    using Dist3=float (MS *)(const vec3_t &,const vec3_t &,const vec3_t &);
    using Box=int (MS *)(const vec4_t *,unsigned,const vec3_t &,const vec3_t &);
    using Sphere=int (MS *)(const vec4_t *,unsigned,const vec3_t &,float);
    unsigned random=seed;
    auto sample=[&](){
        random=1664525u*random+1013904223u;
        return static_cast<int>(random)/67108864.0f;
    };
    vec3_t pos={},start={},end={};
    for(int i=0;i<3;++i){
        pos[i]=sample();
        start[i]=sample();
        end[i]=sample();
    }
    vec3_t src=pos;
    const float scale=1.0f/sqrtf(src.x*src.x+src.y*src.y+src.z*src.z);
    if(seed&1) for(int i=0;i<3;++i) src[i]*=scale;
    if(seed<128) for(int i=0;i<3;++i) src[i]=float(int((seed>>(2*i))&3)-1);
    vec3_t ref={},ours={};
    reinterpret_cast<Project>(image+rvas[0])(src,ref);
    PerpendicularVector(src,ours);
    if(memcmp(&ref,&ours,sizeof(ours))) return 1;

    if(seed%8==0) end=start;
    if(seed%11==0) pos=start;
    if(seed%13==0) pos=end;
    vec2_t p={{pos.x,pos.y}},a={{start.x,start.y}},b={{end.x,end.y}};
    const float d2=reinterpret_cast<Dist2>(image+rvas[1])(p,a,b);
    const float e2=PointToLineSegmentDistSq2D(p,a,b);
    if(memcmp(&d2,&e2,sizeof(d2))) return 2;
    const float d3=reinterpret_cast<Dist3>(image+rvas[2])(pos,start,end);
    const float e3=PointToLineSegmentDistSq(pos,start,end);
    if(memcmp(&d3,&e3,sizeof(d3))) return 3;

    vec4_t planes[8]={};
    vec3_t mins={},maxs={};
    const float radius=seed%4?fabsf(sample()):0.0f;
    for(int i=0;i<3;++i){
        mins[i]=pos[i]-radius;
        maxs[i]=pos[i]+radius;
        planes[2*i].v[i]=1.0f;
        planes[2*i+1].v[i]=-1.0f;
        planes[2*i].w=planes[2*i+1].w=-16.0f;
    }
    if(seed&1){
        for(auto &plane:planes) for(float &component:plane.v) component=sample();
    }else if(seed%6==0){
        planes[5].w=pos.z+radius;
    }
    const unsigned count=seed&2?6:seed%9;
    if(reinterpret_cast<Box>(image+rvas[3])(planes,count,mins,maxs)!=BoxInPlanes(planes,count,mins,maxs)) return 4;
    if(reinterpret_cast<Sphere>(image+rvas[4])(planes,count,pos,radius)!=SphereInPlanes(planes,count,pos,radius)) return 5;
    return 0;
}
