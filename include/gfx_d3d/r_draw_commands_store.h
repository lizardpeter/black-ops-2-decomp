#pragma once
#ifdef T6_STORE
#include "gfx_d3d/r_command_list_store.h"

union GfxColor {
    unsigned int packed;
    unsigned char array[4];
};
static_assert(sizeof(GfxColor)==4,"Store GfxColor");

extern Material *store_defaultMaterial;
void R_AddCmdDrawStretchCompositeInternal(const GfxImage *,GfxQuad,int);
void R_AddCmdDrawStretchPicWInternal(float,float,float,float,float,float,float,float,float,const vec4_t &,Material *);
void store_R_AddCmdDrawStretchPicRotateXYInternal(float,float,float,float,float,float,float,float,float,float,
                                                 const vec4_t &,Material *);
void R_AddCmdDrawQuadPicWInternal(const vec2_t *,float,const vec4_t &,Material *);
void R_AddCmdDrawUIQuadsInternal(Material *,short,const vec3_t *const,const vec2_t *const,GfxColor *const,int);
GfxQuadVertex *R_AddCmdDrawQuadList2DInternal(Material *,int);
void R_AddCmdSetShaderConstantSetInternal(const ShaderConstantSet *);
#endif
