// enhanced/win32/win_wndproc.cpp: the Store's MainWndProc (win32/win_wndproc.cpp) for both renderers: the faithful
// file (src/win32/win_wndproc_store.cpp) with its two swap chain calls changed.
// - Direct3D: WM_ACTIVATE leaves fullscreen only when there is a swap chain (P0038, B0110: the faithful call has no
//   check, where WM_SIZE in the same procedure has one).
// - Vulkan: on WM_SIZE the question whether the swap chain is in fullscreen is whether the renderer holds the display;
//   on WM_ACTIVATE leaving fullscreen is asked of the render thread, which owns the swapchain and makes the change
//   before its next frame.
#define T6_SOURCE "win32/win_wndproc.cpp"
#ifdef T6_STORE
#include <cstring>
#include "gfx_d3d/r_dx.h"
#include "gfx_d3d/r_vidconfig.h"
#include "universal/dvar.h"
#include "win32/win_local.h"
#include "qcommon/qcommon.h"
#include "client/client.h"
#include "t6_static.h"
#ifdef T6_EXPLICIT
#include "enhanced/gfx_vk/vk_renderer.h"
#endif

// win_input.cpp's file statics, which the Store build reads here (inlined IN_ActivateMouse; WM_DISPLAYCHANGE recentres the cursor)
#ifdef T6_REPLAY
extern WinMouseVars_t s_wmv;
extern int window_center_x;
extern int window_center_y;
#else
extern WinMouseVars_t s_wmv __asm__("t6s@win32/win_input.cpp@@s_wmv");
extern int window_center_x __asm__("t6s@win32/win_input.cpp@@window_center_x");
extern int window_center_y __asm__("t6s@win32/win_input.cpp@@window_center_y");
#endif
extern const dvar_t *in_mouse;              // 1421E2468 (win32/win_input.cpp)
extern int g_showCursor;                    // 1421E2460
extern int g_showGameCursor;                // 142121314
extern LocalClientNum_t primaryLocalClient; // 140A53D88
extern const dvar_t *r_fullscreen;          // 1427E7230 (gfx_d3d/r_dvars.cpp)
extern const dvar_t *r_previousFullscreen;  // 1427E7280: the fullscreen mode Alt+Enter returns to
extern const dvar_t *vid_xpos;              // 1427E7288
extern const dvar_t *vid_ypos;              // 1427E7278
extern const dvar_t *r_mode;                // 1427E6F98
extern const dvar_t *cl_paused;             // 141F04888
extern bool store_disableVidRestart;        // 1441FC3CA
#ifdef T6_STORE_SP  // the campaign pauses its movie with the session lock
extern int campaign_movie;                  // 1427CCB70
extern unsigned long campaign_unlockTime;
void campaign_PauseMovie(int movie,int unused);
void campaign_ResumeMovie(int movie,int unused);
extern "C" __declspec(dllimport) unsigned long __stdcall timeGetTime();
#endif
extern bool store_rendererInitialized;      // 1427E7511
extern int store_140E61798;
extern vidConfig_t vidConfig;               // 14282E5C0

T6_STATIC const dvar_t *r_autopriority T6_AT("", "r_autopriority");          // 144211810
T6_STATIC unsigned int MSH_MOUSEWHEEL T6_AT("", "MSH_MOUSEWHEEL");           // 144211808
T6_STATIC bool s_minimizingFullscreen T6_AT("", "s_minimizingFullscreen");   // 1444DCFAC (name made up)
T6_STATIC HCURSOR s_arrowCursor T6_AT("MainWndProc", "arrowCursor");        // 1444DCFA0 (name made up)
T6_STATIC int s_arrowCursorGuard T6_AT("MainWndProc", "arrowCursorGuard");  // 1444DCFA8: its thread-safe-static guard
T6_STATIC HCURSOR s_gameCursors800x600[5] T6_AT("MainWndProc", "gameCursors800x600");  // 1444DCFD8 (names made up)
T6_STATIC HCURSOR s_gameCursors[5] T6_AT("MainWndProc", "gameCursors");      // 1444DCFB0
bool s_sessionLockPaused;  // P0041: whether cl_paused is the session lock's pause (not static: the tests set it)
extern int store_uiCursorType;              // 1421212EC (name made up): which of the five game cursors
extern "C" T6_THREAD int _Init_thread_epoch;  // TLS +0xC (the CRT's)
extern "C" void _Init_thread_header(int *guard);  // 14078A59C (the CRT's)
extern "C" void _Init_thread_footer(int *guard);  // 14078A53C

void Sys_QueueEvent(unsigned int time,int type,int value,int value2,int ptrLength,void *ptr);  // 14049B890
int MapKey(LPARAM key,WPARAM vk);           // 14049F870
void Key_ClearStates(LocalClientNum_t localClientNum);  // 1401A7750
void IN_Activate(int active);               // 140499FF0
void Com_Quit_f();                          // 1403A5EE0
void Cbuf_AddText(LocalClientNum_t localClientNum,const char *text);  // 140391460
extern "C" int _snprintf(char *buffer,size_t count,const char *format,...);  // 140101390
void R_SetFullscreenOutput();               // 140720E00
#ifdef T6_EXPLICIT
void R_VkRequestFullscreen(bool enter);     // enhanced/gfx_vk/r_init.cpp
#endif
void R_CheckVidRestartDvars();              // 140720F70
void R_SetWndParms(GfxWindowParms *wndParms);  // 140720AE0
void R_UpdateWindowStyle(const GfxWindowParms *wndParms);  // 1407206E0
const dvar_t *_Dvar_RegisterBool(const char *name,bool value,unsigned int flags,const char *description);
int Sys_Milliseconds();

enum : int {
    SE_KEY=1,
    SE_CHAR=2,
    K_MOUSE1=200,
    K_MWHEELDOWN=0xcd,
    K_MWHEELUP=0xce,
};

// 14049F960: the game window's procedure. Exclusive fullscreen losing focus drops the swap chain out of fullscreen
// without checking that there is one (bugs.tsv B0110); the session lock pause counts up and down through cl_paused
// (B0112).
LRESULT WINAPI MainWndProc(HWND hWnd,UINT uMsg,WPARAM wParam,LPARAM lParam)
{
    const int fullscreen=Dvar_GetInt(r_fullscreen);
    const bool autoPriority=Dvar_GetBool(r_autopriority);
    SetThreadExecutionState(ES_CONTINUOUS|ES_DISPLAY_REQUIRED);
    if(uMsg==MSH_MOUSEWHEEL){
        const int key=static_cast<int>(wParam)<1?K_MWHEELDOWN:K_MWHEELUP;
        Sys_QueueEvent(g_wv.sysMsgTime,SE_KEY,key,true,0,nullptr);
        Sys_QueueEvent(g_wv.sysMsgTime,SE_KEY,key,false,0,nullptr);
        return DefWindowProcA(hWnd,uMsg,wParam,lParam);
    }
    switch(uMsg){
    case WM_CREATE:
        g_wv.hWnd=hWnd;
        r_autopriority=_Dvar_RegisterBool("r_autopriority",false,1,"");
        MSH_MOUSEWHEEL=RegisterWindowMessageA("MSWHEEL_ROLLMSG");
        WTSRegisterSessionNotification(hWnd,NOTIFY_FOR_THIS_SESSION);
        break;
    case WM_DESTROY:
        WTSUnRegisterSessionNotification(hWnd);
        g_wv.hWnd=nullptr;
        break;
    case WM_MOVE:
        if(fullscreen!=1){
            RECT r={0,0,1,1};
            AdjustWindowRect(&r,GetWindowLongA(hWnd,GWL_STYLE),FALSE);
            Dvar_SetIntFromSource(vid_xpos,static_cast<short>(lParam)+r.left,DVAR_SOURCE_INTERNAL);
            Dvar_SetIntFromSource(vid_ypos,static_cast<short>(lParam>>16)+r.top,DVAR_SOURCE_INTERNAL);
            // P0041 (B0111): checked, as the set above already tolerates a missing dvar
            if(vid_xpos!=nullptr)
                const_cast<dvar_t *>(vid_xpos)->modified=false;
            if(vid_ypos!=nullptr)
                const_cast<dvar_t *>(vid_ypos)->modified=false;
            if(g_wv.activeApp)
                IN_Activate(true);  // inline
        }else if(s_wmv.mouseInitialized){  // IN_ActivateMouse(0), inline
            if(!Dvar_GetBool(in_mouse))
                s_wmv.mouseActive=false;
            else if(!s_wmv.mouseActive)
                s_wmv.mouseActive=GetForegroundWindow()==g_wv.hWnd;
        }
        break;
    case WM_SIZE:
        if(wParam==SIZE_MINIMIZED)
            break;
        if(!s_minimizingFullscreen){
            RECT client;
            GetClientRect(hWnd,&client);
            if(client.top!=0 || client.bottom!=0){
                BOOL inFullscreen;
#ifdef T6_EXPLICIT
                // the display not held (IDXGISwapChain::GetFullscreenState's answer): taken again
                (void)inFullscreen;
                if(fullscreen==1 && store_rendererInitialized && gfx::g_renderer!=nullptr && !DX(ignoreResize)
                    && !gfx::g_renderer->device.exclusiveHeld
                    && r_fullscreen!=nullptr && Dvar_GetInt(r_fullscreen)==1)
                    R_SetFullscreenOutput();
#else
                if(fullscreen==1 && store_rendererInitialized && DX(swapChain)!=nullptr && !DX(ignoreResize)
                    && (T6_COM_CALL(DX(swapChain),11,long(WINAPI *)(void *,BOOL *,void **),&inFullscreen,nullptr),
                        !inFullscreen)  // IDXGISwapChain::GetFullscreenState
                    && r_fullscreen!=nullptr && Dvar_GetInt(r_fullscreen)==1)
                    R_SetFullscreenOutput();
#endif
                const int height=client.bottom-client.top;
                const int width=client.right-client.left;
                if(!DX(ignoreResize) && width!=0 && height!=0
                    && (static_cast<int>(vidConfig.sceneWidth)!=width || static_cast<int>(vidConfig.sceneHeight)!=height)){
                    char mode[0x40];
                    _snprintf(mode,sizeof(mode),"%ix%i",width,height);
                    for(int i=0;DX(resolutionNameTable)[i]!=nullptr;++i){
                        if(strcmp(mode,DX(resolutionNameTable)[i])==0){
                            Dvar_SetIntFromSource(r_mode,i,DVAR_SOURCE_INTERNAL);
                            DX(needResizeBuffers)=true;
                            break;
                        }
                    }
                }
            }
        }
        return DefWindowProcA(hWnd,uMsg,wParam,lParam);
    case WM_ACTIVATE: {
        const int minimized=static_cast<int>(wParam>>16)&0xffff;
        if(fullscreen==1 && static_cast<short>(wParam)==WA_INACTIVE){
            s_minimizingFullscreen=true;
            GfxWindowParms wndParms;
            R_SetWndParms(&wndParms);
            wndParms.hwnd=DX(windows)[0].hwnd;
#ifdef T6_EXPLICIT
            // SetFullscreenState(FALSE): asked of the render thread, which owns the swapchain (made before its next
            // frame). With no renderer there is nothing to leave (the faithful call has no check: B0110).
            if(gfx::g_renderer!=nullptr)
                R_VkRequestFullscreen(false);
#else
            // P0038 (B0110): only a swap chain that exists leaves fullscreen (before it is made, or after
            // R_CreateDeviceInternal failed and left none, there is nothing to leave)
            if(DX(swapChain)!=nullptr)
                T6_COM_CALL(DX(swapChain),10,long(WINAPI *)(void *,BOOL,void *),FALSE,nullptr);  // SetFullscreenState
#endif
            R_UpdateWindowStyle(&wndParms);
            ShowWindow(hWnd,SW_MINIMIZE);
            s_minimizingFullscreen=false;
            g_wv.isMinimized=minimized;
            Key_ClearStates(static_cast<LocalClientNum_t>(0));
            g_wv.activeApp=0;
            IN_Activate(false);
        }else{
            g_wv.isMinimized=minimized;
            Key_ClearStates(static_cast<LocalClientNum_t>(0));
            if(static_cast<short>(wParam)==WA_INACTIVE || g_wv.isMinimized){
                g_wv.activeApp=0;
                IN_Activate(false);
            }else{
                g_wv.activeApp=1;
                Sys_Milliseconds();  // results unused (the Store keeps the timer reads)
                Sys_Milliseconds();
                IN_Activate(g_wv.activeApp);
            }
        }
        return DefWindowProcA(hWnd,uMsg,wParam,lParam);
    }
    case WM_SETFOCUS:
        if(autoPriority){
            SetPriorityClass(GetCurrentProcess(),NORMAL_PRIORITY_CLASS);
            return 0;
        }
        break;
    case WM_KILLFOCUS:
        if(autoPriority){
            SetPriorityClass(GetCurrentProcess(),IDLE_PRIORITY_CLASS);
            return 0;
        }
        break;
    case WM_CLOSE:
        Cbuf_AddText(primaryLocalClient,"quit\n");
        return 0;
    case WM_QUERYENDSESSION:
        if(lParam==ENDSESSION_CLOSEAPP)
            return 1;
        break;
    case WM_ENDSESSION:
        if(lParam==ENDSESSION_CLOSEAPP)
            Com_Quit_f();
        break;
    case WM_SETCURSOR:
        if(static_cast<short>(lParam)!=HTCLIENT)
            break;
        if(g_showCursor){
            if(_Init_thread_epoch<s_arrowCursorGuard){  // static HCURSOR arrowCursor = LoadCursorA(...)
                _Init_thread_header(&s_arrowCursorGuard);
                if(s_arrowCursorGuard==-1){
                    s_arrowCursor=LoadCursorA(nullptr,IDC_ARROW);
                    _Init_thread_footer(&s_arrowCursorGuard);
                }
            }
            SetCursor(s_arrowCursor);
            return 1;
        }
        // P0041 (B0113): a cursor type outside the five cached cursors is left to Windows' default, where the original
        // indexed past both caches and the resource ids
        if(g_showGameCursor && store_uiCursorType>=0 && store_uiCursorType<5){
            if(r_fullscreen!=nullptr && Dvar_GetInt(r_fullscreen)==1 && cls.vidConfig.displayWidth==800
                && cls.vidConfig.displayHeight==600){
                HCURSOR cursor=s_gameCursors800x600[store_uiCursorType];
                if(cursor==nullptr){
                    const int ids[5]={0x8b,0x89,0x87,0x8a,0x88};
                    cursor=LoadCursorA(GetModuleHandleA(nullptr),
                        MAKEINTRESOURCEA(static_cast<unsigned short>(ids[store_uiCursorType])));
                    s_gameCursors800x600[store_uiCursorType]=cursor;
                }
                SetCursor(cursor);
                return 1;
            }
            HCURSOR cursor=s_gameCursors[store_uiCursorType];
            if(cursor==nullptr){
                const int ids[5]={0x86,0x84,0x82,0x85,0x83};
                cursor=LoadCursorA(GetModuleHandleA(nullptr),
                    MAKEINTRESOURCEA(static_cast<unsigned short>(ids[store_uiCursorType])));
                s_gameCursors[store_uiCursorType]=cursor;
            }
            SetCursor(cursor);
            return 1;
        }
        break;
    case WM_GETMINMAXINFO:
        reinterpret_cast<MINMAXINFO *>(lParam)->ptMaxTrackSize.x=0x7fffffff;
        reinterpret_cast<MINMAXINFO *>(lParam)->ptMaxTrackSize.y=0x7fffffff;
        break;
    case WM_DISPLAYCHANGE: {
        MONITORINFO monitor;
        monitor.cbSize=sizeof(monitor);
        GetMonitorInfoA(MonitorFromWindow(hWnd,MONITOR_DEFAULTTONEAREST),&monitor);
        RECT window;
        GetWindowRect(hWnd,&window);
        if(window.right-window.left==monitor.rcMonitor.right-monitor.rcMonitor.left
            && window.bottom-window.top==monitor.rcMonitor.bottom-monitor.rcMonitor.top)
            MoveWindow(hWnd,monitor.rcMonitor.left,monitor.rcMonitor.top,window.right-window.left,
                window.bottom-window.top,TRUE);
        RECT game;
        GetWindowRect(g_wv.hWnd,&game);
        window_center_x=(game.left+game.right)/2;
        window_center_y=(game.bottom+game.top)/2;
        SetCursorPos(window_center_x,window_center_y);
        break;
    }
    case WM_KEYDOWN:
    keyDown: {
        const int key=MapKey(lParam,wParam)&0xff;
        if(key!=0)
            Sys_QueueEvent(g_wv.sysMsgTime,SE_KEY,key,true,0,nullptr);
        return 0;
    }
    case WM_KEYUP:
    case WM_SYSKEYUP: {
        const int key=MapKey(lParam,wParam)&0xff;
        if(key!=0)
            Sys_QueueEvent(g_wv.sysMsgTime,SE_KEY,key,false,0,nullptr);
        return 0;
    }
    case WM_CHAR:
        Sys_QueueEvent(g_wv.sysMsgTime,SE_CHAR,static_cast<int>(wParam),0,0,nullptr);
        break;
    case WM_SYSKEYDOWN:
        if(wParam!=VK_RETURN)
            goto keyDown;
        // Alt+Enter: windowed, or back to the fullscreen mode that was left
#ifdef T6_STORE_SP
        if(store_140E61798==8 || r_fullscreen==nullptr)
#else
        if(store_disableVidRestart || store_140E61798==8 || r_fullscreen==nullptr)
#endif
            return 0;
        Dvar_SetIntFromSource(r_fullscreen,Dvar_GetInt(r_fullscreen)==0?Dvar_GetInt(r_previousFullscreen):0,
            DVAR_SOURCE_SCRIPT);
        R_CheckVidRestartDvars();
        return 0;
    case WM_SYSCOMMAND:
        if(wParam==SC_SCREENSAVE)
            return 0;
        break;
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP:
    case WM_MBUTTONDOWN:
    case WM_MBUTTONUP:
    case WM_XBUTTONDOWN:
    case WM_XBUTTONUP: {
        int buttons=0;
        if(wParam&MK_LBUTTON)
            buttons|=1;
        if(wParam&MK_RBUTTON)
            buttons|=2;
        if(wParam&MK_MBUTTON)
            buttons|=4;
        if(wParam&MK_XBUTTON1)
            buttons|=8;
        if(wParam&MK_XBUTTON2)
            buttons|=0x10;
        if(s_wmv.mouseInitialized && (buttons^s_wmv.oldButtonState)!=0){
            const int changed=buttons^s_wmv.oldButtonState;
            Com_LocalClient_LastInput_Set(primaryLocalClient,LAST_INPUT_MOUSECLICK);
            for(int i=0;i<5;++i){
                if(changed&(1<<i))
                    Sys_QueueEvent(g_wv.sysMsgTime,SE_KEY,K_MOUSE1+i,(buttons&(1<<i))!=0,0,nullptr);
            }
            s_wmv.oldButtonState=buttons;
        }
        break;
    }
    case WM_MOUSEWHEEL: {
        const int key=static_cast<short>(wParam>>16)<1?K_MWHEELDOWN:K_MWHEELUP;
        Sys_QueueEvent(g_wv.sysMsgTime,SE_KEY,key,true,0,nullptr);
        Sys_QueueEvent(g_wv.sysMsgTime,SE_KEY,key,false,0,nullptr);
        break;
    }
    case WM_POWERBROADCAST:
        if(wParam<2)  // PBT_APMQUERYSUSPEND, PBT_APMQUERYSTANDBY
            return BROADCAST_QUERY_DENY;
        break;
    case WM_WTSSESSION_CHANGE:
        // P0041 (B0112): the lock pauses a game that isn't paused, and the unlock ends only that pause, if nothing has
        // changed it since; the original counted locks in cl_paused itself, so a pause or unpause from elsewhere left
        // it at -1, or 2
        if(wParam==WTS_SESSION_LOCK){
            if(!s_sessionLockPaused && Dvar_GetInt(cl_paused)==0){
                Dvar_SetIntFromSource(cl_paused,1,DVAR_SOURCE_INTERNAL);
                s_sessionLockPaused=true;
            }
#ifdef T6_STORE_SP
            if(campaign_movie)
                campaign_PauseMovie(campaign_movie,0);
#endif
        }else if(wParam==WTS_SESSION_UNLOCK){
#ifdef T6_STORE_SP
            if(campaign_movie)
                campaign_ResumeMovie(campaign_movie,0);
            campaign_unlockTime=timeGetTime();
#endif
            if(s_sessionLockPaused && Dvar_GetInt(cl_paused)==1)
                Dvar_SetIntFromSource(cl_paused,0,DVAR_SOURCE_INTERNAL);
            s_sessionLockPaused=false;
        }
        break;
    }
    return DefWindowProcA(hWnd,uMsg,wParam,lParam);
}
#endif
