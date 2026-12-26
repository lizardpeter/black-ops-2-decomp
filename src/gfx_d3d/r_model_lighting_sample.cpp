// gfx_d3d/r_model_lighting.cpp, Store build
#define T6_SOURCE "gfx_d3d/r_model_lighting.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"
#include <math.h>

// 140746780  Name inferred from R_UploadModelLighting (140755B70).
// Expand the 56 samples on the surface of a 4x4x4 cube to an RGBA volume, leaving the interior transparent.
// B0152: the original converts all 168 components with scalar square roots.
void R_ConvertModelLightingSample(const GfxDecodedLightGridColors *colors,unsigned char *out)
{
    int sample=0;
    for(int z=0;z<4;++z){
        for(int y=0;y<4;++y){
            for(int x=0;x<4;++x){
                unsigned char *const pixel=out+4*x;
                if(z>0&&z<3&&y>0&&y<3&&x>0&&x<3){
                    memset(pixel,0,4);
                    continue;
                }
                for(int component=0;component<3;++component){
                    const float value=colors->rgb[sample][component];
                    const float capped=value<32.0f?value:32.0f;
                    const float encoded=sqrtf(capped*0.03125f)*255.0f;
                    // Negative inputs give a NaN, whose CVTTSS2SI result has a zero low byte.
                    pixel[component]=encoded>0.0f?static_cast<unsigned char>(encoded):0;
                }
                pixel[3]=255;
                ++sample;
            }
            if(y!=3) out+=static_cast<int>(s_modelLightingRowPitch);
        }
        if(z!=3) out+=static_cast<int>(s_modelLightingDepthDelta);
    }
}
#endif
