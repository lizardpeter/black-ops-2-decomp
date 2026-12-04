// gfx_d3d/rb_corona.cpp, Store build (t6mp_msstore; ZM and SP share the source)
//
// In the server's line order; the functions the server doesn't have follow, with how their file is known.
#define T6_SOURCE "gfx_d3d/rb_corona.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

// 140724270  gfx_d3d/rb_corona.cpp:65 (CoDMPServer_PC 00A41970)
unsigned int RB_HW_ReadOcclusionQuery(ID3D11Query *query)
{
    unsigned long long queryData=0;
    EnterCriticalSection(&s_criticalSectionDxDevice);
    HRESULT hr=T6_COM_CALL(DX(context),29,HRESULT(WINAPI *)(ID3D11DeviceContext *,ID3D11Query *,void *,unsigned int,unsigned int),query,&queryData,8u,0u);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    while(hr==1){
        Sleep(0);
        EnterCriticalSection(&s_criticalSectionDxDevice);
        hr=T6_COM_CALL(DX(context),29,HRESULT(WINAPI *)(ID3D11DeviceContext *,ID3D11Query *,void *,unsigned int,unsigned int),query,&queryData,8u,0u);
        LeaveCriticalSection(&s_criticalSectionDxDevice);
    }
    return (hr<0)?0xFFFFFFFFu:static_cast<unsigned int>(queryData);
}
#endif
