#pragma once
#include "gfx_d3d/r_command_list_store.h"
#include <cstring>

#define MS __attribute__((ms_abi))
GfxCmdArray *s_cmdList;
GfxUI3DStack g_ui3dStack;
Ui3dTextureWindow g_ui3d_windows[6];

// Give each implementation an independent command array with identical initial
// bytes. Compare the output pointer relative to its own array.
struct CommandListFixture {
    alignas(16) unsigned char original[2048],reconstructed[2048];
    GfxCmdArray list,ours;
    Ui3dTextureWindow *windows;

    CommandListFixture(unsigned char *image,const unsigned *rvas,unsigned seed,int available,bool critical)
    {
        const int offset=int(seed%9)*8;
        const int reserve=int(seed%4)*16;
        memset(original,0xb7,sizeof(original));
        memcpy(reconstructed,original,sizeof(original));
        list={original,offset,reserve,reinterpret_cast<GfxCmdHeader *>(original),
              offset+available+(critical?0:8192-reserve),99};
        ours=list;
        ours.cmds=reconstructed;
        ours.lastCmd=reinterpret_cast<GfxCmdHeader *>(reconstructed);
        *reinterpret_cast<GfxCmdArray **>(image+rvas[0])=&list;
        s_cmdList=&ours;
        const int window=int(seed%12)-3;
        g_ui3dStack={{window,5-window},int((seed/12)%3)};
        memcpy(image+rvas[1],&g_ui3dStack,sizeof(g_ui3dStack));
        windows=reinterpret_cast<Ui3dTextureWindow *>(image+rvas[2]);
        memset(g_ui3d_windows,0x21,sizeof(g_ui3d_windows));
        memcpy(windows,g_ui3d_windows,sizeof(g_ui3d_windows));
    }
    bool equal() const
    {
        if(memcmp(original,reconstructed,sizeof(original))||
           memcmp(windows,g_ui3d_windows,sizeof(g_ui3d_windows))) return false;
        GfxCmdArray expected=list;
        expected.cmds=ours.cmds;
        if(list.lastCmd){
            const auto offset=reinterpret_cast<unsigned char *>(list.lastCmd)-list.cmds;
            expected.lastCmd=reinterpret_cast<GfxCmdHeader *>(ours.cmds+offset);
        }
        return memcmp(&expected,&ours,sizeof(ours))==0;
    }
};
