// gfx_d3d/r_cmds.cpp, Store builds
#define T6_SOURCE "gfx_d3d/r_cmds.cpp"
#ifdef T6_STORE
#include "qcommon/qcommon.h"
#include <string.h>

#ifdef T6_REPLAY
extern cmd_function_s *cmd_functions;
#else
extern cmd_function_s *cmd_functions __asm__("t6s@qcommon/cmd.cpp@@cmd_functions");
#endif

// CoDMP_X360 82CDDA70  r_cmds.obj (14076BCD0)
void R_UnregisterCmds()
{
    const char *const names[]={
        "r_applyPicmip","screenshot","screenshotJpeg","imagelist",
        "reloadmaterialtextures","r_loadsun","r_savesun"
    };
    // B0665: the inlined removals unlink only the first case-sensitive match.
    for(const char *name:names){
        cmd_function_s **link=&cmd_functions;
        while(*link){
            cmd_function_s *cmd=*link;
            if(!strcmp(name,cmd->name)){
                *link=cmd->next;
                break;
            }
            link=&cmd->next;
        }
    }
}
#endif
