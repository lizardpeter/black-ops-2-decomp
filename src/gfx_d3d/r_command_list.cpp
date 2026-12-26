// gfx_d3d/r_rendercmds.cpp, Store builds
#define T6_SOURCE "gfx_d3d/r_rendercmds.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_command_list_store.h"

// B0511: all five critical commands immediately write through the allocation
// result, including a null result if the command list runs out of space.

// 00A2DF70  gfx_d3d/r_rendercmds.cpp:2445 (14071D1D0)
void R_AddCmdSetCustomConstantInternal(unsigned type,const vec4_t &vec)
{
    auto *cmd=static_cast<GfxCmdSetCustomConstant *>(Store_GetCommandBuffer(1,sizeof(GfxCmdSetCustomConstant),true,false));
    cmd->type=type;
    for(int i=0;i<4;++i) cmd->vec[i]=vec.v[i];
}

// CoDMP_X360 82C86BF0  r_rendercmds.obj (14071D290)
void R_AddCmdBeginViewInternal(const GfxSceneDef *sceneDef,const GfxViewParms *viewParms)
{
    auto *cmd=static_cast<GfxCmdBeginView *>(Store_GetCommandBuffer(6,sizeof(GfxCmdBeginView),true,false));
    cmd->sceneDef=*sceneDef;
    cmd->viewParms=viewParms;
}

// 00A2DFD0  gfx_d3d/r_rendercmds.cpp:2488 (14071D340)
void R_AddCmdSetViewportValuesInternal(int x,int y,int width,int height)
{
    auto *cmd=static_cast<GfxCmdSetViewport *>(Store_GetCommandBuffer(7,sizeof(GfxCmdSetViewport),true,false));
    cmd->viewport={x,y,width,height};
}

// 00A2E080  gfx_d3d/r_rendercmds.cpp:2505 (14071D400)
void R_AddCmdSetScissorValuesInternal(bool enabled,int x,int y,int width,int height)
{
    auto *cmd=static_cast<GfxCmdSetScissor *>(Store_GetCommandBuffer(8,sizeof(GfxCmdSetScissor),true,false));
    cmd->enabled=enabled;
    cmd->scissor={x,y,width,height};
}

// 00A2E560  gfx_d3d/r_rendercmds.cpp:2813 (14071DC60)
void R_AddCmdClearScreenInternal(int whichToClear,const vec4_t &color,float depth,unsigned char stencil)
{
    auto *cmd=static_cast<GfxCmdClearScreen *>(Store_GetCommandBuffer(5,sizeof(GfxCmdClearScreen),true,true));
    cmd->whichToClear=static_cast<unsigned char>(whichToClear);
    // B0512: the Store specialization always clears depth and stencil to zero.
    cmd->stencil=0;
    cmd->depth=0.0f;
    for(int i=0;i<4;++i) cmd->color[i]=color.v[i];
}

// 00A2E720  gfx_d3d/r_rendercmds.cpp:3334 (14071DFB0)
void R_AddCmdProjectionSet2DInternal()
{
    auto *cmd=static_cast<GfxCmdProjectionSet *>(Store_GetCommandBuffer(30,sizeof(GfxCmdProjectionSet),false,false));
    if(cmd) cmd->projection=0;
}
#endif
