// gfx_d3d/r_rendercmds.cpp, Store builds
#define T6_SOURCE "gfx_d3d/r_rendercmds.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_dx.h"
#include "qcommon/threads.h"

extern int store_140E61798; // Store connection state, 10 is in game
extern volatile unsigned int g_mainThreadBlocked;
void Sys_CheckQuitRequest();
#ifdef T6_REPLAY
extern HANDLE backendEvent[2];
#else
extern HANDLE backendEvent[2] __asm__("t6s@qcommon/threads.cpp@@backendEvent");
#endif

static bool Store_RemoteScreenUpdateEnabled()
{
    return Sys_IsMainThread()&&r_glob.startedRenderThread&&
           (store_140E61798!=10||r_glob.remoteScreenUpdateInGame);
}

// 00A2E850  gfx_d3d/r_rendercmds.cpp:3506 (14071E160)
void R_BeginRemoteScreenUpdate()
{
    if(!Store_RemoteScreenUpdateEnabled()) return;
    if(r_glob.remoteScreenUpdateNesting){
        ++r_glob.remoteScreenUpdateNesting;
        return;
    }
    ++r_glob.remoteScreenUpdateNesting;
    SetEvent(backendEvent[1]); // Sys_NotifyRenderer
}

// 00A2E910  gfx_d3d/r_rendercmds.cpp:3545 (14071E200)
void R_EndRemoteScreenUpdate()
{
    if(!Store_RemoteScreenUpdateEnabled()) return;
    if(r_glob.remoteScreenUpdateNesting!=1){
        // B0519: the Store release path also decrements an unmatched zero.
        --r_glob.remoteScreenUpdateNesting;
        return;
    }
    // B0660: no timeout on either acknowledgement from RB_RenderThread.
    while(!r_glob.screenUpdateNotify){
        Sleep(1);
        Sys_WaitRenderer();
    }
    r_glob.screenUpdateNotify=0;
    --r_glob.remoteScreenUpdateNesting;
    while(!r_glob.screenUpdateNotify){
        ++g_mainThreadBlocked;
        Sleep(1);
        Sys_CheckQuitRequest();
        Sys_WaitRenderer();
        --g_mainThreadBlocked;
    }
    r_glob.screenUpdateNotify=0;
}
#endif
