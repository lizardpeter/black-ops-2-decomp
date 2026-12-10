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

// 140724F40  gfx_d3d/rb_corona.cpp (Xbox 360 client MAP: RB_ResetCoronas 82C92318)
// Every view's coronas forgotten: the counts, and each active and pending corona's state. The query objects stay.
void RB_ResetCoronas()
{
    for(unsigned int view=0;view<gfxCfg.maxClientViews;++view){
        CoronaState *const state=&coronaState[view];
        state->numActive=0;
        state->numPending=0;
        for(int list=0;list<2;++list){
            Corona *const coronas=list==0?state->active:state->pending;
            for(int i=0;i<16;++i){
                Corona *const corona=&coronas[i];
                corona->inUse=false;
                corona->info=nullptr;
                corona->targetVisibility=0.0f;
                corona->hitNum=0;
                corona->timeSinceSpawned=0;
                corona->currentVisibility=0.0f;
                corona->wasEverVisible=false;
                for(int j=0;j<5;++j){
                    corona->queryIssued[j]=false;
                }
            }
        }
    }
}
#endif
