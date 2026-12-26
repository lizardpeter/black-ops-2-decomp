#pragma once

#include "universal/q_shared.h"

void colorTempToXYZ(float colorTemp,vec4_t &xyz);
void colorTempMatrix(vec4_t *const finalMatrix,float colorTemp);
void colorHueMatrix(vec4_t *const finalMatrix,float hue);

// The inlined 4x4 product in the Store's colour matrices. The SSE code adds W to Y and Z to X
// before adding the two partial sums. Its callers also use the output as one of the inputs.
static inline void Store_MultiplyColorMatrices(const vec4_t *left,const vec4_t *right,vec4_t *out)
{
    vec4_t result[4];
    for(int row=0;row<4;++row){
        for(int col=0;col<4;++col){
            const vec4_t &v=left[row];
            result[row].v[col]=(v.w*right[3].v[col]+v.y*right[1].v[col])+
                               (v.z*right[2].v[col]+v.x*right[0].v[col]);
        }
    }
    for(int row=0;row<4;++row) out[row]=result[row];
}
