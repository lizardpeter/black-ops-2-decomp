// universal/com_math.cpp, Store builds
#define T6_SOURCE "universal/com_math.cpp"
#ifdef T6_STORE
#include "universal/q_shared.h"

// 00765FB0  universal/com_math.cpp:4166 (1404633E0)
void QuatLerp(const vec4_t &qa,const vec4_t &qb,float frac,vec4_t &out)
{
    const float dot=(qb.x*qa.x+qb.y*qa.y)+(qb.z*qa.z+qb.w*qa.w);
    const vec4_t *end=&qb;
    if(!(dot>=0.0f)){
        // B0497: the Store uses out to hold the negated endpoint before interpolating, even if out aliases qa.
        for(int i=0;i<4;++i) out.v[i]=-qb.v[i];
        end=&out;
    }
    for(int i=0;i<4;++i) out.v[i]=(end->v[i]-qa.v[i])*frac+qa.v[i];
}
#endif
