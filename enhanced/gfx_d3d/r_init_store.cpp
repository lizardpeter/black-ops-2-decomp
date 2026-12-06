// enhanced/gfx_d3d/r_init_store.cpp: the fullscreen switch for the flip-model swap chain (P0005).
//
// R_SetFullscreenOutput (Store 140720E00 MP, 14071E9B0 ZM) puts the swap chain in exclusive fullscreen on r_monitor's
// output, at device creation and from the window procedure when the window is restored. A flip-model swap chain must
// have its buffers resized after that before it presents again, which the original's blit model didn't need; the
// enhanced version is the original's (src/gfx_d3d/r_init_store.cpp) followed by that resize (R_AfterFullscreenChange,
// enhanced/gfx_d3d/r_init.cpp). Store build only.
#ifdef T6_STORE
#define T6_SOURCE "gfx_d3d/r_init.cpp"

#include "gfx_d3d/r_store_local.h"
#include "enhanced/dxgi_flip.h"

extern "C" const IID IID_IDXGIDevice1;
extern "C" const IID IID_IDXGIAdapter1;

// src: Store 140720E00 R_SetFullscreenOutput. Enhanced: the buffer resize after the switch (P0005).
void R_SetFullscreenOutput()
{
    int monitorIdx=Dvar_GetInt(r_monitor);
    IDXGIDevice1 *dxgiDevice=nullptr;
    IDXGIAdapter1 *adapter=nullptr;
    IDXGIOutput *output=nullptr;
    T6_COM_CALL(DX(device),0,HRESULT(WINAPI *)(ID3D11Device *,const IID *,void **),&IID_IDXGIDevice1,reinterpret_cast<void **>(&dxgiDevice));
    T6_COM_CALL(dxgiDevice,6,HRESULT(WINAPI *)(IDXGIDevice1 *,const IID *,void **),&IID_IDXGIAdapter1,reinterpret_cast<void **>(&adapter));
    if(monitorIdx!=0){
        T6_COM_CALL(adapter,7,HRESULT(WINAPI *)(IDXGIAdapter1 *,unsigned int,IDXGIOutput **),static_cast<unsigned int>(monitorIdx-1),&output);
    }
    T6_COM_CALL(DX(swapChain),10,HRESULT(WINAPI *)(IDXGISwapChain *,BOOL,IDXGIOutput *),1,output);
    R_AfterFullscreenChange();
    if(output==nullptr){
        IDXGIOutput *containingOutput=nullptr;
        T6_COM_CALL(DX(swapChain),15,HRESULT(WINAPI *)(IDXGISwapChain *,IDXGIOutput **),&containingOutput);
        monitorIdx=0;
        HRESULT hr=T6_COM_CALL(adapter,7,HRESULT(WINAPI *)(IDXGIAdapter1 *,unsigned int,IDXGIOutput **),0u,&output);
        while(hr!=static_cast<HRESULT>(0x887A0002u)){
            ++monitorIdx;
            if(output==containingOutput){
                break;
            }
            IUnknown_Release(output);
            hr=T6_COM_CALL(adapter,7,HRESULT(WINAPI *)(IDXGIAdapter1 *,unsigned int,IDXGIOutput **),static_cast<unsigned int>(monitorIdx),&output);
        }
        IUnknown_Release(containingOutput);
    }
    Dvar_SetIntFromSource(r_currentMonitor,monitorIdx,DVAR_SOURCE_INTERNAL);
    if(output!=nullptr){
        IUnknown_Release(output);
    }
    IUnknown_Release(adapter);
    IUnknown_Release(dxgiDevice);
    RB_SetGammaRamp();
}
#endif
