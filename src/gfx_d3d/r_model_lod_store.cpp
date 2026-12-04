// gfx_d3d/r_model_lod.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/r_model_lod.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 1407389A0  gfx_d3d/r_model_lod.cpp:21 (CoDMPServer_PC 00A5C870)
float R_GetBaseLodDist(const float *origin)
{
    float dx0=store_lodParms.origin[0]-origin[0];
    float dy0=store_lodParms.origin[1]-origin[1];
    float dz0=store_lodParms.origin[2]-origin[2];
    float minDist=sqrtf(dx0*dx0+dy0*dy0+dz0*dz0);
    unsigned int bits=store_lodParms.extracamLod.posValidBits;
    unsigned int idx=0;
    while(bits!=0){
        if((bits&1u)!=0){
            const float *pos=store_lodParms.extracamLod.pos[idx];
            float dx=pos[0]-origin[0];
            float dy=pos[1]-origin[1];
            float dz=pos[2]-origin[2];
            float dist=sqrtf(dy*dy+dx*dx+dz*dz);
            if(minDist-dist>=0.0f){
                minDist=dist;
            }
        }
        ++idx;
        bits>>=1;
    }
    return minDist;
}
#endif
