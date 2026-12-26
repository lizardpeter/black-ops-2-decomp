// gfx_d3d/r_rendercmds.cpp, Store builds
#define T6_SOURCE "gfx_d3d/r_rendercmds.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_draw_commands_store.h"
#include <d3d11.h>
#include "gfx_d3d/r_pipeline_state_store.h"
#include "universal/com_math.h"
#include <string.h>

void R_ConvertColorToBytes(const float *,unsigned char *);

static bool Store_SkipStencilWrite(int stencil)
{
    return stencil<0&&g_ui3dStack.size&&g_ui3dStack.stack[g_ui3dStack.size-1]>=0;
}

static void Store_SetStencil(int stencil,unsigned char &value,unsigned char &bits)
{
    const unsigned magnitude=stencil<0?0u-static_cast<unsigned>(stencil):static_cast<unsigned>(stencil);
    // The signed compare also takes INT_MIN through the low-byte path.
    value=static_cast<int>(magnitude)<256?static_cast<unsigned char>(magnitude):255;
    bits=(bits&0xfc)|(stencil<0);
}

// CoDMP_X360 82C849F0  r_rendercmds.obj (14071C4B0)
void R_AddCmdDrawStretchCompositeInternal(const GfxImage *image,GfxQuad quad,int stencil)
{
    if(Store_SkipStencilWrite(stencil)) return;
    auto *cmd=static_cast<GfxCmdStretchComposite *>(Store_GetCommandBuffer(29,sizeof(GfxCmdStretchComposite),false,true));
    if(!cmd) return;
    cmd->image=const_cast<GfxImage *>(image);
    cmd->quad=quad;
    Store_SetStencil(stencil,cmd->stencilValue,cmd->bits);
}

static Material *Store_StretchPicMaterial(Material *material)
{
    if(!material) material=store_defaultMaterial;
    const auto *set=material->techniqueSet;
    if(set->techniques[4]||set->techniques[3]){
        // B0513: the original compares the first name hashes only after the table pointers match.
        if(material->textureTable!=store_defaultMaterial->textureTable||
           (material->textureTable->nameHash!=store_defaultMaterial->textureTable->nameHash&&
            (material->constantTable!=store_defaultMaterial->constantTable||set!=store_defaultMaterial->techniqueSet)))
            return store_defaultMaterial;
    }
    return material->stateFlags&0x10?store_defaultMaterial:material;
}

// 00A2BFF0  gfx_d3d/r_rendercmds.cpp:1807 (14071C5F0)
void R_AddCmdDrawStretchPicWInternal(float x,float y,float w0,float w,float h,float s0,float t0,float s1,float t1,
                                     const vec4_t &color,Material *material)
{
    material=Store_StretchPicMaterial(material);
    auto *cmd=static_cast<GfxCmdStretchPic *>(Store_GetCommandBuffer(11,sizeof(GfxCmdStretchPic),false,true));
    if(!cmd) return;
    cmd->material=material;
    cmd->x=x;
    cmd->y=y;
    cmd->w0=w0;
    cmd->w=w;
    cmd->h=h;
    cmd->s0=s0;
    cmd->t0=t0;
    cmd->s1=s1;
    cmd->t1=t1;
    R_ConvertColorToBytes(color.v,reinterpret_cast<unsigned char *>(&cmd->color));
}

// 14071C740  Store variant of 00A2C1A0, with a third float argument.
void store_R_AddCmdDrawStretchPicRotateXYInternal(float x,float y,float w0,float w,float h,
                                                 float s0,float t0,float s1,float t1,float angle,
                                                 const vec4_t &color,Material *material)
{
    auto *cmd=static_cast<GfxCmdStretchPicRotateXY *>(Store_GetCommandBuffer(13,sizeof(GfxCmdStretchPicRotateXY),false,true));
    if(!cmd) return;
    cmd->material=material?material:store_defaultMaterial;
    cmd->x=x;
    cmd->y=y;
    cmd->w0=1.0f; // B0514: the Store specialization ignores w0.
    cmd->w=w;
    cmd->h=h;
    cmd->s0=s0;
    cmd->t0=t0;
    cmd->s1=s1;
    cmd->t1=t1;
    R_ConvertColorToBytes(color.v,reinterpret_cast<unsigned char *>(&cmd->color));
    cmd->rotation=AngleNormalize360(angle);
}

// 00A2DEC0  gfx_d3d/r_rendercmds.cpp:2392 (14071D0D0)
void R_AddCmdDrawQuadPicWInternal(const vec2_t *verts,float w,const vec4_t &color,Material *material)
{
    auto *cmd=static_cast<GfxCmdDrawQuadPic *>(Store_GetCommandBuffer(15,sizeof(GfxCmdDrawQuadPic),false,true));
    if(!cmd) return;
    cmd->material=material?material:store_defaultMaterial;
    for(int i=0;i<4;++i){
        cmd->verts[i][0]=verts[i].x;
        cmd->verts[i][1]=verts[i].y;
    }
    cmd->w=w;
    R_ConvertColorToBytes(color.v,reinterpret_cast<unsigned char *>(&cmd->color));
}

// CoDMP_X360 82C87518  r_rendercmds.obj (14071DD30)
void R_AddCmdDrawUIQuadsInternal(Material *material,short quadCount,const vec3_t *const xyz,
                                const vec2_t *const st,GfxColor *const color,int stencil)
{
    if(Store_SkipStencilWrite(stencil)) return;
    // B0515: both quad writers trust signed counts and truncate the command size to 16 bits.
    const int xyzBytes=quadCount*4*int(sizeof(vec3_t));
    const int stBytes=quadCount*4*int(sizeof(vec2_t));
    const int colorBytes=quadCount*int(sizeof(GfxColor));
    const int bytes=int(sizeof(GfxCmdDrawUIQuads))+xyzBytes+stBytes+colorBytes;
    auto *cmd=static_cast<GfxCmdDrawUIQuads *>(Store_GetCommandBuffer(23,bytes,false,true));
    if(!cmd) return;
    cmd->material=material?material:store_defaultMaterial;
    cmd->quadCount=quadCount;
    Store_SetStencil(stencil,cmd->stencilValue,cmd->bits);
    auto *payload=reinterpret_cast<unsigned char *>(cmd+1);
    memcpy(payload,xyz,xyzBytes);
    memcpy(payload+xyzBytes,st,stBytes);
    memcpy(payload+xyzBytes+stBytes,color,colorBytes);
}

// 00A2E6A0  gfx_d3d/r_rendercmds.cpp (14071DEE0)
GfxQuadVertex *R_AddCmdDrawQuadList2DInternal(Material *materialHandle,int quadCount)
{
    const int bytes=int(sizeof(GfxCmdDrawQuadList2D))+quadCount*4*int(sizeof(GfxQuadVertex));
    auto *cmd=static_cast<GfxCmdDrawQuadList2D *>(Store_GetCommandBuffer(27,bytes,false,true));
    if(!cmd) return nullptr;
    cmd->material=materialHandle?materialHandle:store_defaultMaterial;
    cmd->quadCount=quadCount;
    return reinterpret_cast<GfxQuadVertex *>(cmd+1);
}

// 00A2E7D0  gfx_d3d/r_rendercmds.cpp:3368 (14071E060)
void R_AddCmdSetShaderConstantSetInternal(const ShaderConstantSet *scs_src)
{
    auto *cmd=static_cast<GfxCmdConstantSet *>(Store_GetCommandBuffer(32,sizeof(GfxCmdConstantSet),false,false));
    if(!cmd) return;
    cmd->scs.used=scs_src->used;
    for(int i=0;i<7;++i){
        if(scs_src->used&(1u<<i)){
            cmd->scs.constantSource[i]=scs_src->constantSource[i];
            for(int j=0;j<4;++j) cmd->scs.value[i][j]=scs_src->value[i][j];
        }
    }
}
#endif
