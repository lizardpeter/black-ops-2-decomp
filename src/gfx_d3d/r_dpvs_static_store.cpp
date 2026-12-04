// gfx_d3d/r_dpvs_static.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_dpvs_static.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 140756090  gfx_d3d/r_dpvs_static.cpp:312 (CoDMPServer_PC 00A7CBD0)
int R_CullBoxLeaf(const float *mins,const float *maxs,const DpvsClipPlanes *clip)
{
    unsigned int count=clip->count;
    for(unsigned int i=0;i<count;++i){
        const float *c=clip->planes[i].coeffs;
        float x=(c[0]<0.0f)?mins[0]:maxs[0];
        float y=(c[1]<0.0f)?mins[1]:maxs[1];
        float z=(c[2]<0.0f)?mins[2]:maxs[2];
        if(c[3]+c[0]*x+c[1]*y+c[2]*z<=0.0f){
            return 1;
        }
    }
    return 0;
}
#endif
