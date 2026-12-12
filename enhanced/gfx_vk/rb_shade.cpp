// enhanced/gfx_vk/rb_shade.cpp: gfx_d3d/rb_shade.cpp's stream binding for the Vulkan renderer. The faithful version is
// in src/gfx_d3d/rb_shade_store.cpp.
#define T6_SOURCE "gfx_d3d/rb_shade.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "gfx_d3d/r_store_local.h"
#define T6_GFX_ENGINE_VIEWPORT
#include "enhanced/gfx_vk/engine_objects.h"

// 14073D540 (MP; ZM 14073B070, SP 1405DFEB0), Vulkan: stream 0, with streams 1 and 2 cleared; only what changed is
// bound again.
void R_SetStreamSource(GfxCmdBufPrimState *state, ID3D11Buffer *buffer, unsigned int vertexOffset, unsigned int stride)
{
	gfxvk::PassState *pass = gfxvk::RendererPass(gfxvk::g_renderer, state->device);
	if (state->streams.vbs[0] != buffer || state->streams.offsets[0] != vertexOffset || state->streams.strides[0] != stride)
	{
		state->streams.vbs[0] = buffer;
		state->streams.offsets[0] = vertexOffset;
		state->streams.strides[0] = stride;
		if (pass != nullptr)
			gfxvk::SetVertexStream(pass, 0, reinterpret_cast<gfxvk::EngineBuffer *>(buffer), vertexOffset, stride);
	}
	for (int i = 1; i < 3; ++i)
	{
		if (state->streams.vbs[i] != nullptr || state->streams.offsets[i] != 0 || state->streams.strides[i] != 0)
		{
			state->streams.vbs[i] = nullptr;
			state->streams.offsets[i] = 0;
			state->streams.strides[i] = 0;
			if (pass != nullptr)
				gfxvk::SetVertexStream(pass, static_cast<uint32_t>(i), nullptr, 0, 0);
		}
	}
}
namespace {

void SetScissorRect(GfxCmdBufState *state, int left, int top, int right, int bottom)
{
	if (gfxvk::PassState *pass = gfxvk::RendererPass(gfxvk::g_renderer, state->prim.device))
		gfxvk::SetScissor(pass, left, top, right, bottom);
}

}  // namespace

// 14073D680 (MP; ZM 14073B1B0, SP 1405DFFF0), Vulkan: the faithful function, its viewport and scissor rectangles the
// renderer's.
void RB_EndTessSurface()
{
	if (gfxCmdBufSourceState.viewportIsDirty)
	{
		Vk_FlushViewportToHardware(&gfxCmdBufSourceState, &gfxCmdBufState);
		if (!gfxCmdBufSourceState.scissorEnabled)
		{
			if (gfxCmdBufState.scissorEnabled != 0)
			{
				const unsigned char rtId = gfxCmdBufState.renderTargetId;
				gfxCmdBufState.scissorEnabled = 0;
				SetScissorRect(&gfxCmdBufState, 0, 0, store_renderTargets[rtId].width, store_renderTargets[rtId].height);
			}
		}
		else
		{
			GfxViewport sc = gfxCmdBufSourceState.scissorViewport;
			if (sc.x < 0)
			{
				int w = sc.width + sc.x;
				sc.x = 0;
				if (w <= 0)
					w = 0;
				sc.width = w;
			}
			if (sc.y < 0)
			{
				int h = sc.height + sc.y;
				sc.y = 0;
				if (h <= 0)
					h = 0;
				sc.height = h;
			}
			const unsigned char rtId = gfxCmdBufState.renderTargetId;
			const int rtW = store_renderTargets[rtId].width;
			if (sc.x > rtW)
			{
				sc.x = rtW;
				sc.width = 0;
			}
			if (sc.x + sc.width > rtW)
				sc.width = rtW - sc.x;
			const int rtH = store_renderTargets[rtId].height;
			if (sc.y > rtH)
			{
				sc.y = rtH;
				sc.height = 0;
			}
			if (sc.y + sc.height > rtH)
				sc.height = rtH - sc.y;
			if (gfxCmdBufState.scissorEnabled == 0 || sc.x != gfxCmdBufState.scissor.x || sc.y != gfxCmdBufState.scissor.y
				|| sc.width != gfxCmdBufState.scissor.width || sc.height != gfxCmdBufState.scissor.height)
			{
				gfxCmdBufState.scissor = sc;
				gfxCmdBufState.scissorEnabled = 1;
				SetScissorRect(&gfxCmdBufState, sc.x, sc.y, sc.x + sc.width, sc.y + sc.height);
			}
		}
	}
    GfxDrawPrimArgs args;
    args.vertexCount=tess.vertexCount;
    args.triCount=tess.indexCount/3;
    args.baseIndex=R_SetIndexDataIndexCount(&gfxCmdBufState,tess.indices,tess.indexCount);
    const StoreCmdBufContext ctx=gfxCmdBufContext;
    GfxCmdBufState *state=ctx.state;
    const MaterialTechnique *tech=state->technique;
    GfxVertexBufferState *vb=state->backEndData->dynamicVertexBuffer;
    const int vertexOffset=R_SetVertexData(state,tess.verts,tess.vertexCount);
    for(unsigned int passIndex=0;passIndex<tech->passCount;++passIndex){
        StoreCmdBufContext localCtx=ctx;
        R_SetupPass(&localCtx,passIndex);
        R_UpdateVertexDecl(state);
        const MaterialPass *pass=state->pass;
        if(pass->stableArgCount!=0){
            localCtx=ctx;
            R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
        }
        R_SetStreamSource(&state->prim,vb->buffer,static_cast<unsigned int>(vertexOffset),0x20u);
        localCtx=ctx;
        R_SetupPassPerObjectArgs(&localCtx);
        localCtx=ctx;
        Store_SetPassPrimVertexShaderArgs(&localCtx);
        R_DrawIndexedPrimitive(state,&state->prim,&args);
    }
    tess.indexCount=0;
    tess.vertexCount=0;
}
#endif
