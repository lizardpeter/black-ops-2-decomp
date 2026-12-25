// enhanced/gfx_vk/r_draw_sunshadow.cpp: gfx_d3d/r_draw_sunshadow.cpp's sun shadow maps for the Vulkan renderer: the
// faithful file (src/gfx_d3d/r_draw_sunshadow_store.cpp) with each Direct3D call, and each of r_store_local.h's
// helpers that makes one, the renderer's of the same name (enhanced/include/enhanced/gfx_vk/engine_objects.h), its
// arguments unchanged. Its original functions that need no change are declared, not repeated.
#define T6_SOURCE "gfx_d3d/r_draw_sunshadow.cpp"
#if defined(T6_STORE) && defined(T6_EXPLICIT)
#include "gfx_d3d/r_store_local.h"
#define T6_GFX_ENGINE_HELPERS
#include "enhanced/gfx_vk/engine_objects.h"

// 14077CF90  gfx_d3d/r_draw_sunshadow.cpp:23 (CoDMPServer_PC 00AAC910)
// Vulkan.
void R_DrawSunShadowMapCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo)
{
    (void)viewInfo;
    const SunShadowDrawData *data=static_cast<const SunShadowDrawData *>(userData);
    StoreCmdBufContext rtCtx=*context;
    R_SetRenderTarget(&rtCtx,15);
    GfxCmdBufState *state=context->state;
    if(data->partition->partitionIndex==0){
        unsigned char rtId=state->renderTargetId;
        ID3D11DeviceContext *dev=state->prim.device;
        if(store_renderTargets[rtId].colorView!=nullptr){
            static const float shadowmapClearColor[4]={0.0f,0.0f,0.0f,0.0f};
            Vk_ClearRenderTargetView(dev,store_renderTargets[rtId].colorView,shadowmapClearColor);
            rtId=state->renderTargetId;
        }
        Vk_ClearDepthStencilView(dev,store_renderTargets[rtId].depthView,1u,0.0f,0);
    }
    state->scissorEnabled=1;
    int left=data->partition->viewport.x;
    int top=static_cast<int>(DX(sunShadowPartition))*data->partition->partitionIndex+data->partition->viewport.y;
    D3D11_RECT rect{left,top,left+data->partition->viewport.width,top+data->partition->viewport.height};
    Vk_RSSetScissorRects(state->prim.device,1u,&rect);
    StoreCmdBufContext drawCtx=*context;
    R_DrawSurfsDepthOnly(&drawCtx,data->drawList);
    state->scissorEnabled=0;
    D3D11_RECT fullRect{0,0,8192,8192};
    Vk_RSSetScissorRects(state->prim.device,1u,&fullRect);
}

// 14077D100: the faithful function
void R_DrawSunShadowMap(const GfxViewInfo *viewInfo,unsigned int partitionIndex,GfxCmdBuf *cmdBuf);
#endif
