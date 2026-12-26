// gfx_d3d/r_draw_method.cpp, Store builds
#define T6_SOURCE "gfx_d3d/r_draw_method.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 00A7C560  gfx_d3d/r_draw_method.cpp:12 (140757D70)
void R_SetDefaultLitTechTypes()
{
    const unsigned char defaults[11]={4,5,7,9,11,13,6,8,10,12,14};
    memset(gfxDrawMethod.litTechType,0xff,sizeof(gfxDrawMethod.litTechType));
    for(int row=0;row<16;++row){
        if(row==11||row==13) continue;
        unsigned char *types=gfxDrawMethod.litTechType[row];
        memcpy(types,defaults,sizeof(defaults));
        if(row==1||row==2||row==7||row==10) types[6]=5;
    }
}
#endif
