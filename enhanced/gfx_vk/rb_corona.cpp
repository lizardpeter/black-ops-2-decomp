// enhanced/gfx_vk/rb_corona.cpp: gfx_d3d/rb_corona.cpp's occlusion query results for the Vulkan renderer: the faithful
// file (src/gfx_d3d/rb_corona_store.cpp) with each Direct3D call, and each of r_store_local.h's helpers that makes
// one, the renderer's of the same name (enhanced/include/enhanced/gfx_vk/engine_objects.h), its arguments unchanged.
// Its original functions that need no change are declared, not repeated.
#define T6_SOURCE "gfx_d3d/rb_corona.cpp"
#if defined(T6_STORE) && defined(T6_EXPLICIT)
#include "gfx_d3d/r_store_local.h"
#define T6_GFX_ENGINE_HELPERS
#include "enhanced/gfx_vk/engine_objects.h"

// 140724270  gfx_d3d/rb_corona.cpp:65 (CoDMPServer_PC 00A41970)
// Vulkan.
unsigned int RB_HW_ReadOcclusionQuery(ID3D11Query *query)
{
    unsigned long long queryData=0;
    EnterCriticalSection(&s_criticalSectionDxDevice);
    HRESULT hr=Vk_GetData(DX(context),query,&queryData,8u,0u);
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    while(hr==1){
        Sleep(0);
        EnterCriticalSection(&s_criticalSectionDxDevice);
        hr=Vk_GetData(DX(context),query,&queryData,8u,0u);
        LeaveCriticalSection(&s_criticalSectionDxDevice);
    }
    return (hr<0)?0xFFFFFFFFu:static_cast<unsigned int>(queryData);
}

// 140724F40: the faithful function
void RB_ResetCoronas();
#endif
