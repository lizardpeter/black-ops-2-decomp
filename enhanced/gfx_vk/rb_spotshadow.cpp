// enhanced/gfx_vk/rb_spotshadow.cpp: gfx_d3d/rb_spotshadow.cpp's spot shadow maps for the Vulkan renderer: the
// faithful file (src/gfx_d3d/rb_spotshadow_store.cpp) with each Direct3D call, and each of r_store_local.h's helpers
// that makes one, the renderer's of the same name (enhanced/include/enhanced/gfx_vk/engine_objects.h), its arguments
// unchanged. Its original functions that need no change are declared, not repeated.
#define T6_SOURCE "gfx_d3d/rb_spotshadow.cpp"
#if defined(T6_STORE) && defined(T6_EXPLICIT)
#include "gfx_d3d/r_store_local.h"
#define T6_GFX_ENGINE_HELPERS
#include "enhanced/gfx_vk/engine_objects.h"

// 1407687E0  gfx_d3d/rb_spotshadow.cpp:34 (CoDMPServer_PC 00A96260)
// Vulkan.
void R_DrawSpotShadowMapCallback(const void *userData,const StoreCmdBufContext *context,const GfxViewInfo *viewInfo)
{
    (void)viewInfo;
    const SpotShadowDrawData *data=static_cast<const SpotShadowDrawData *>(userData);
    StoreCmdBufContext ctx=*context;
    R_SetRenderTarget(&ctx,data->spotShadow->renderTargetId);
    if(data->spotShadow->clearScreen!=0){
        GfxCmdBufState *state=context->state;
        unsigned char rtId=state->renderTargetId;
        ID3D11DeviceContext *dev=state->prim.device;
        if(store_renderTargets[rtId].colorView!=nullptr){
            static const float shadowmapClearColor[4]={0.0f,0.0f,0.0f,0.0f};
            Vk_ClearRenderTargetView(dev,store_renderTargets[rtId].colorView,shadowmapClearColor);
            rtId=state->renderTargetId;
        }
        Vk_ClearDepthStencilView(dev,store_renderTargets[rtId].depthView,1u,0.0f,0);
    }
    StoreCmdBufContext drawCtx=*context;
    R_DrawSurfsDepthOnly(&drawCtx,data->drawList);
}

// 1407688C0: the faithful function
void R_DrawSpotShadowMap(const GfxViewInfo *viewInfo,unsigned int spotShadowIndex,GfxCmdBuf *cmdBuf);
#endif
