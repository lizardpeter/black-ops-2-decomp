#pragma once
#ifdef T6_STORE
#include "gfx_d3d/r_state_store.h"
#include "universal/q_shared.h"

// Front-end command list, using the server PDB names and x64 offsets in R_AddCmdSetViewportValuesInternal.
struct GfxCmdArray {
    unsigned char *cmds;
    int usedTotal;
    int usedCritical;
    GfxCmdHeader *lastCmd;
    int byteSize;
    int warnSize;
};
static_assert(offsetof(GfxCmdArray,usedTotal)==8&&offsetof(GfxCmdArray,usedCritical)==0xc&&
              offsetof(GfxCmdArray,lastCmd)==0x10&&offsetof(GfxCmdArray,byteSize)==0x18&&
              sizeof(GfxCmdArray)==0x20,"Store GfxCmdArray");

struct GfxUI3DStack {
    int stack[2];
    int size;
};
static_assert(offsetof(GfxUI3DStack,size)==8&&sizeof(GfxUI3DStack)==12,"Store GfxUI3DStack");

struct Ui3dTextureWindow {
    unsigned char pad[0x9c];
    int numRenderCmds;
    int numRenderCmdsThatDrawsSomething;
};
static_assert(offsetof(Ui3dTextureWindow,numRenderCmds)==0x9c&&
              offsetof(Ui3dTextureWindow,numRenderCmdsThatDrawsSomething)==0xa0&&
              sizeof(Ui3dTextureWindow)==0xa4,"Store Ui3dTextureWindow");

extern GfxCmdArray *s_cmdList;
extern GfxUI3DStack g_ui3dStack;
extern Ui3dTextureWindow g_ui3d_windows[6];

// 00A2B5C0  R_GetCommandBuffer, inlined. The command id determines the reserve
// and whether the UI3D window's draw count advances as well as its command count.
static inline void *Store_GetCommandBuffer(unsigned char id,int bytes,bool critical,bool draws)
{
    GfxCmdArray &list=*s_cmdList;
    int available=list.byteSize-list.usedTotal;
    if(!critical) available+=list.usedCritical-0x2000;
    if(available<bytes){
        list.lastCmd=nullptr;
        return nullptr;
    }
    auto *header=reinterpret_cast<GfxCmdHeader *>(list.cmds+list.usedTotal);
    if(critical) list.usedCritical+=bytes;
    list.usedTotal+=bytes;
    list.lastCmd=header;
    header->id=id;
    const int window=g_ui3dStack.size?g_ui3dStack.stack[g_ui3dStack.size-1]:-1;
    header->ui3d=window>=0?static_cast<unsigned char>(window|0x80):0;
    if(static_cast<unsigned>(window)<6){
        ++g_ui3d_windows[window].numRenderCmds;
        if(draws) ++g_ui3d_windows[window].numRenderCmdsThatDrawsSomething;
    }
    header->byteCount=static_cast<unsigned short>(bytes);
    return header;
}
#endif
