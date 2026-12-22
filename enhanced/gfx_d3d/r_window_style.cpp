// gfx_d3d/r_init.cpp, enhanced (P0119, B0064; Store MP and ZM, both renderers): the windowed mode's window has a
// minimise button. R_InitHardware gives the window its style at start-up too (the exe made it without the button).
// It still can't be resized by its frame: the picture's size is r_mode's.
#ifdef T6_STORE
#define T6_SOURCE "gfx_d3d/r_init.cpp"
#include "gfx_d3d/r_dx.h"
#include "universal/dvar.h"
#include "win32/win_local.h"
#include "gfx_d3d/r_store_local.h"

// src: Store MP 1407206E0
void R_UpdateWindowStyle(const GfxWindowParms *wndParms)
{
    const int mode=r_fullscreen!=nullptr?Dvar_GetInt(r_fullscreen):0;
    const UINT flags=0x64;  // SWP_NOZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW
    if(mode==0){
        const DWORD style=0xCA0000;  // WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX
        RECT rect;
        rect.right=wndParms->displayWidth;
        rect.bottom=wndParms->displayHeight;
        rect.left=0;
        rect.top=0;
        AdjustWindowRectEx(&rect,style,FALSE,0);
        SetWindowLongA(wndParms->hwnd,-16,static_cast<LONG>(style));  // GWL_STYLE
        SetWindowPos(wndParms->hwnd,nullptr,wndParms->x,wndParms->y,rect.right-rect.left,rect.bottom-rect.top,flags);
        return;
    }
    SetWindowLongA(wndParms->hwnd,-16,0);
    if(mode==1){
        SetWindowPos(wndParms->hwnd,nullptr,0,0,wndParms->displayWidth,wndParms->displayHeight,flags);
    }else{
        SetWindowPos(wndParms->hwnd,nullptr,wndParms->x,wndParms->y,wndParms->displayWidth,wndParms->displayHeight,flags);
    }
}
#endif
