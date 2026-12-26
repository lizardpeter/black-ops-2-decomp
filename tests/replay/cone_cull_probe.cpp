// Compare Store visibility decisions for axis-aligned and oblique cones.
#include "universal/q_shared.h"
#include <cmath>

bool CullBoxFromCone(const vec3_t &,const vec3_t &,float,const vec3_t &,const vec3_t &);
bool CullBoxFromConicSectionOfSphere(const vec3_t &,const vec3_t &,float,float,const vec3_t &,const vec3_t &);
bool CullSphereFromCone(const vec3_t &,const vec3_t &,float,const vec3_t &,float);

#define MS __attribute__((ms_abi))
extern "C" int CompareCull(unsigned char *image,const unsigned *rvas,unsigned seed)
{
    using Box=bool (MS *)(const vec3_t &,const vec3_t &,float,const vec3_t &,const vec3_t &);
    using Section=bool (MS *)(const vec3_t &,const vec3_t &,float,float,const vec3_t &,const vec3_t &);
    using Sphere=bool (MS *)(const vec3_t &,const vec3_t &,float,const vec3_t &,float);
    unsigned random=seed;
    auto sample=[&](){
        random=1664525u*random+1013904223u;
        return static_cast<int>(random)/2147483648.0f;
    };
    vec3_t origin={},dir={},center={},extent={};
    for(int i=0;i<3;++i){
        origin[i]=sample()*250.0f;
        dir[i]=sample();
        center[i]=origin[i]+sample()*40.0f;
        extent[i]=fabsf(sample())*12.0f;
    }
    const float len=sqrtf(dir.x*dir.x+dir.y*dir.y+dir.z*dir.z);
    for(int i=0;i<3;++i) dir[i]/=len;
    float radius=fabsf(sample())*45.0f;
    const float edge[]={0.0f,1.0e-6f,1.0000001e-6f,0.5f,0.70710677f,1.0f,-0.5f,1.1f};
    const float cosine=seed&8?edge[seed%8]:fabsf(sample());
    if(seed%5==0){
        dir={};
        dir[(seed/5)%3]=seed&1?1.0f:-1.0f;
    }
    if(seed%7==0) center=origin;
    if(seed%11==0) extent={};
    if(seed%13==0) radius=0.0f;
    if(seed%17==0){
        origin={};
        dir={};
        dir.x=1.0f;
        center.x=-4.0f;
        center.y=4.0f;
        center.z=0.0f;
        extent={};
        radius=4.0f;
    }
    if(reinterpret_cast<Box>(image+rvas[0])(origin,dir,cosine,center,extent)!=
       CullBoxFromCone(origin,dir,cosine,center,extent)) return 1;
    if(reinterpret_cast<Section>(image+rvas[1])(origin,dir,cosine,radius,center,extent)!=
       CullBoxFromConicSectionOfSphere(origin,dir,cosine,radius,center,extent)) return 2;
    if(reinterpret_cast<Sphere>(image+rvas[2])(origin,dir,cosine,center,radius)!=
       CullSphereFromCone(origin,dir,cosine,center,radius)) return 3;
    return 0;
}
