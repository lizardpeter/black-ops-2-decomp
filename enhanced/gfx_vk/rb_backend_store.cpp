// enhanced/gfx_vk/rb_backend_store.cpp: more of gfx_d3d/rb_backend.cpp for the Vulkan renderer (the functions whose
// faithful versions are in src/gfx_d3d/rb_backend_store.cpp): the frame's render commands with their end-of-frame
// fence, the UI's stencil state, the display's gamma ramp and the state objects' release.
#define T6_SOURCE "gfx_d3d/rb_backend.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "gfx_d3d/r_store_local.h"
#include "enhanced/gfx_vk/engine_objects.h"
#include "enhanced/gfx_vk/vk_win32.h"

extern const dvar_t *r_brightness;

namespace {

// ID3D11DeviceContext::End on an event query: it marks the frame being recorded
void EndFrameFence(gfxvk::Query *fence)
{
	gfxvk::Renderer *renderer = gfxvk::g_renderer;
	gfxvk::CommandContext *context = gfxvk::RendererFrameContext(renderer);
	if (context != nullptr)
		gfxvk::EndQuery(&renderer->queries, fence, context->commands[context->slot], renderer->device.frameNumber);
}

}  // namespace

// 1407366F0, Vulkan: the faithful function, with its index buffer unbind and the frame's fence the renderer's.
void RB_CallExecuteRenderCommands()
{
    GfxBackEndData *data=backEndData;
    if((data->drawType&0x12u)!=0){
        if(data->viewInfoCount!=0&&gfxDrawMethod.drawScene!=0){
            RB_CompositeSceneGroup();
            data=backEndData;
        }
        RB_UI3D_RenderToTexture(data->cmds,&data->rbUI3D,&gfxCmdBufInput);
        R_InitCmdBufSourceState(&gfxCmdBufSourceState,&gfxCmdBufInput,0);
        gfxCmdBufSourceState.input.data=backEndData;
        R_InitCmdBufState(&gfxCmdBufState,backEndData);
        unsigned char fb=r_glob.frameBuffer;
        gfxCmdBufSourceState.viewportBehavior=s_viewportBehaviorForRenderTarget[fb];
        gfxCmdBufSourceState.renderTargetWidth=store_renderTargets[fb].width;
        gfxCmdBufSourceState.renderTargetHeight=store_renderTargets[fb].height;
        StoreCmdBufContext ctx=gfxCmdBufContext;
        R_SetRenderTarget(&ctx,fb);
        ++gfxCmdBufSourceState.constVersions[155];
        ++gfxCmdBufSourceState.constVersions[156];
        gfxCmdBufSourceState.sceneViewport.x=0;
        gfxCmdBufSourceState.sceneViewport.y=0;
        gfxCmdBufSourceState.sceneViewport.width=vidConfig.displayWidth;
        gfxCmdBufSourceState.sceneViewport.height=vidConfig.displayHeight;
        for(int k=0;k<4;++k){
            gfxCmdBufSourceState.input.consts[155][k]=0.0f;
            gfxCmdBufSourceState.input.consts[156][k]=0.0f;
        }
        data=backEndData;
        // Store slots: 40 the arrow (142C47EB0), 33 the UI3D target when it exists (142C47E78, kept otherwise)
        gfxCmdBufSourceState.input.codeImages[40]=(store_ui3dArrowImage!=nullptr)?store_ui3dArrowImage:store_whiteImage;
        if(store_renderTargets[17].image!=nullptr){
            gfxCmdBufSourceState.input.codeImages[33]=store_renderTargets[17].image;
        }
        RB_UI3D_SetShaderConstants(&gfxCmdBufSourceState,&data->rbUI3D);
        RB_QRCode_SetShaderConstants(&gfxCmdBufSourceState,&data->rbQRCode);
        if(data->cmds!=nullptr){
            RB_ExecuteRenderCommandsLoop(data->cmds,nullptr);
        }
        if(tess.indexCount!=0){
            RB_EndTessSurface();
        }
        R_ShutdownCmdBufState(&gfxCmdBufState);
        if(gfxCmdBufState.prim.indexBuffer!=nullptr){
            gfxCmdBufState.prim.indexBuffer=nullptr;
            if(gfxvk::PassState *pass=gfxvk::RendererPass(gfxvk::g_renderer,gfxCmdBufState.prim.device))
                gfxvk::SetIndexBuffer(pass,nullptr,0);
        }
        R_ClearAllStreamSources(&gfxCmdBufState.prim);
        data=backEndData;
    }
    unsigned int fenceIdx=DX(nextFence);
    data->endFrameFence=DX(fencePool)[fenceIdx];
    DX(nextFence)=(fenceIdx+1u)&7u;
    EnterCriticalSection(&s_criticalSectionDxDevice);
    EndFrameFence(reinterpret_cast<gfxvk::Query *>(data->endFrameFence));
    LeaveCriticalSection(&s_criticalSectionDxDevice);
}

// 14072D570 (MP; ZM 14072B120, SP 1405CE630), Vulkan: the UI's stencil states. The blend state for the masked bits0 is
// the renderer's object, compared with the cached one and bound without updating it, as in the faithful function
// (bugs.tsv B0037).
void RB_SetUIStencilState(bool stencilWrite, unsigned char stencilIndex, unsigned int *origStateBits)
{
	const Material *mat = gfxCmdBufState.material;
	const unsigned char stateMapIdx = mat->stateBitsEntry[gfxCmdBufState.techType];
	const GfxStateBits *sb = &mat->stateBitsTable[stateMapIdx];
	unsigned int bits0 = sb->loadBits[0];
	unsigned int bits1 = sb->loadBits[1];
	origStateBits[0] = bits0;
	origStateBits[1] = bits1;
	if (stencilWrite)
	{
		bits1 = (bits1 & 0x3fu) | 0xe92e92c0u;
		bits0 &= 0xe7ffffffu;
		origStateBits[1] = bits1;
		origStateBits[0] = bits0;
		const gfxvk::StateObject *blend = gfxvk::BlendState(&gfxvk::g_renderer->states, bits0);
		if (reinterpret_cast<const gfxvk::StateObject *>(gfxCmdBufState.blendState) != blend)
		{
			if (gfxvk::PassState *pass = gfxvk::RendererPass(gfxvk::g_renderer, gfxCmdBufState.prim.device))
				gfxvk::BindState(pass, blend, 0);
		}
		R_HW_SetDepthStencilState(&gfxCmdBufState, origStateBits[1], stencilIndex, 0xff);
	}
	else if (stencilIndex != 0)
	{
		bits1 = (bits1 & 0x3fu) | 0x600600c0u;
		origStateBits[1] = bits1;
		R_HW_SetDepthStencilState(&gfxCmdBufState, bits1, stencilIndex, 0);
	}
}

// 14072F570, Vulkan: the faithful brightness curve on the display. DXGI applies a gamma control only to an output held
// in exclusive fullscreen (GetGammaControlCapabilities fails otherwise, and the function returns); Vulkan has no gamma
// control, so the same curve goes to the display's GDI ramp while the renderer holds it exclusively, and the display's
// own ramp comes back when it lets go (RB_SwapBuffers, the shutdown), as DXGI restores it. The curve is sampled at the
// GDI ramp's 256 points where DXGI's has the output's own count.
void RB_SetGammaRamp()
{
	gfxvk::Renderer *renderer = gfxvk::g_renderer;
	if (renderer == nullptr || !renderer->device.exclusiveHeld)
		return;
	float brightness = Dvar_GetFloat(r_brightness);
	if (brightness > 1.0f)
		brightness = 1.0f;
	if (brightness < 0.0f)
		brightness = 0.0f;
	const float bias = (brightness - 1.0f) * 0.2f;
	const float step = 1.0f / 256.0f;
	WORD ramp[3 * 256];
	for (unsigned int i = 0; i < 256; ++i)
	{
		float v = static_cast<float>(static_cast<int>(i)) * step + bias;
		if (v > 1.0f)
			v = 1.0f;
		if (v < 0.0f)
			v = 0.0f;
		const float vSq = v * v;
		float out;
		if (vSq > 0.00313080009f)
			out = powf(vSq, 0.416666657f) * 1.05499995f - 0.0549999997f;
		else
			out = vSq * 12.9200001f;
		const int value = static_cast<int>(out * 65535.0f + 0.5f);
		ramp[i] = ramp[256 + i] = ramp[512 + i] = static_cast<WORD>(value < 0 ? 0 : value > 65535 ? 65535 : value);
	}
	gfxvk::Win32_SetGammaRamp(static_cast<HWND>(renderer->device.host.window), ramp);
}

// 1407669E0, Vulkan: nothing to release. The Direct3D build releases its sampler states (made again at the new
// r_texFilterQuality) and its trees of blend and depth-stencil states; the renderer's samplers are made for every
// quality at start-up and its state objects (vk_state.h) live as long as it, since materials keep pointers to them.
void Store_ReleaseStateObjects()
{
}
#endif
