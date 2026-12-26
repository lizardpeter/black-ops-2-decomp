#pragma once
#include "gfx_d3d/r_store_local.h"

// R_UpdateCodeConstant as the Store inlines it: the constant is rewritten, and its version moved on, unless it
// already holds the value. The test is ucomiss / jne, so a NaN in the stored value counts as equal.
static inline void Store_UpdateCodeConstant(GfxCmdBufSourceState *source,unsigned int constant,float x,float y,float z,float w)
{
    const float *const value=source->input.consts[constant];
    if(value[0]<x||value[0]>x||value[1]<y||value[1]>y||value[2]<z||value[2]>z||value[3]<w||value[3]>w){
        ++source->constVersions[constant];
        source->input.consts[constant][0]=x;
        source->input.consts[constant][1]=y;
        source->input.consts[constant][2]=z;
        source->input.consts[constant][3]=w;
    }
}

// a float dvar, 0 without it (the getter is inlined with its null check)
static inline float Store_DvarFloatOrZero(const dvar_t *dvar)
{
    return dvar!=nullptr?Dvar_GetFloat(dvar):0.0f;
}

static inline void Store_SetPassTarget(unsigned char target)
{
    gfxCmdBufSourceState.viewportBehavior=s_viewportBehaviorForRenderTarget[target];
    gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[target].width;
    gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[target].height;
    StoreCmdBufContext context=gfxCmdBufContext;
    R_SetRenderTarget(&context,target);
}
