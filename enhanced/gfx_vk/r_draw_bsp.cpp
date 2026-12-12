// enhanced/gfx_vk/r_draw_bsp.cpp: gfx_d3d/r_draw_bsp.cpp's world surfaces for the Vulkan renderer: the faithful
// functions (src/gfx_d3d/r_draw_bsp_store.cpp) with each Direct3D call, and each of r_store_local.h's helpers that
// makes one, the renderer's of the same name (enhanced/include/enhanced/gfx_vk/engine_objects.h), its arguments
// unchanged.
#define T6_SOURCE "gfx_d3d/r_draw_bsp.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "gfx_d3d/r_store_local.h"
#define T6_GFX_ENGINE_HELPERS
#include "enhanced/gfx_vk/engine_objects.h"

// 140776890  gfx_d3d/r_draw_bsp.cpp:346 (CoDMPServer_PC 00AA6190)
// Vulkan.
// Original Store MP 140776890, ZM 1407743D0, SP 140617FF0 (R_SetDoubleStreamSource inlined).
void R_SetStreamsForBspSurface(GfxCmdBufPrimState *state,const srfTriangles_t *tris) {
    const int declType=state->vertDeclType;
    const unsigned stride1=s_vertexDataStride1[declType];
    const unsigned stride0=s_vertexDataStride0[declType];
    const unsigned offset0=static_cast<unsigned>(tris->vertexDataOffset0);
    if(stride1==0) {
        R_SetStreamSource(state,g_worldDraw->vd0.vb,offset0,stride0);
        return;
    }
    const unsigned offset1=static_cast<unsigned>(tris->vertexDataOffset1);
    ID3D11Buffer *vb0=g_worldDraw->vd0.vb;
    ID3D11Buffer *vb1=g_worldDraw->vd1.vb;
    int first=-1,last=-1;
    if(state->streams.vbs[0]!=vb0 || state->streams.offsets[0]!=offset0 || state->streams.strides[0]!=stride0) {
        state->streams.vbs[0]=vb0;
        state->streams.offsets[0]=offset0;
        state->streams.strides[0]=stride0;
        first=last=0;
    }
    if(state->streams.vbs[1]!=vb1 || state->streams.offsets[1]!=offset1 || state->streams.strides[1]!=stride1) {
        state->streams.vbs[1]=vb1;
        state->streams.offsets[1]=offset1;
        state->streams.strides[1]=stride1;
        if(first<0) first=1;
        last=1;
    }
    ClearStreams(state,2,first,last);
    Vk_FlushStreams(state,first,last);
}

// 1407751B0  gfx_d3d/r_draw_bsp.cpp:851 (CoDMPServer_PC 00AA6750)
// Vulkan.
// Original Store MP 1407751B0, ZM 140772CF0, SP 140616910.
void R_DrawTriangles(const StoreCmdBufContext *context,const StoreBspSurface *surface,const StoreBspTriRange *range) {
    GfxCmdBufState *state=context->state;
    GfxDrawPrimArgs args{range->vertexCount,range->triCount,range->baseIndex};
    if(state->prim.indexBuffer!=surface->ib) {  // IASetIndexBuffer (slot 19)
        state->prim.indexBuffer=surface->ib;
        Vk_IASetIndexBuffer(state->prim.device,
                    surface->ib,0x39u,0u);
    }
    state->prim.vertDeclType=1;
    R_UpdateVertexDecl(state);
    R_SetStreamSource(&state->prim,surface->vb,0u,0x20u);
    const MaterialPass *pass=state->pass;
    if(pass->perPrimArgCount!=0) {
        const MaterialShaderArgument *arg=pass->args;
        unsigned count=pass->perPrimArgCount;
        while(arg->type==MTL_ARG_CODE_VERTEX_CONST) {
            R_SetVertexShaderConstantFromCode(context,arg);
            ++arg;
            if(--count==0) break;
        }
    }
    R_DrawIndexedPrimitive(state,&state->prim,&args);
}
#endif
