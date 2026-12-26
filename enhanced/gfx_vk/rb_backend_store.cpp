// enhanced/gfx_vk/rb_backend_store.cpp: more of gfx_d3d/rb_backend.cpp for the Vulkan renderer (the functions whose
// faithful versions are in src/gfx_d3d/rb_backend_store.cpp): the frame's render commands with their end-of-frame
// fence, the UI's stencil state, the display's gamma ramp and the state objects' release.
#define T6_SOURCE "gfx_d3d/rb_backend.cpp"
#if defined(T6_STORE) && defined(T6_EXPLICIT)
#include "gfx_d3d/r_store_local.h"
#define T6_GFX_ENGINE_HELPERS
#include "enhanced/gfx_vk/engine_objects.h"
#include "enhanced/hdr.h"
#include "enhanced/gfx_vk/vk_win32.h"

extern const dvar_t *r_brightness;

namespace {

// ID3D11DeviceContext::End on an event query: it marks the frame being recorded
void EndFrameFence(gfx::Query *fence)
{
	gfx::Renderer *renderer = gfx::g_renderer;
	gfx::CommandContext *context = gfx::RendererFrameContext(renderer);
	if (context != nullptr)
		gfx::EndQuery(&renderer->queries, fence, gfx::CurrentCommands(context), renderer->device.frameNumber);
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
            if(gfx::PassState *pass=gfx::RendererPass(gfx::g_renderer,gfxCmdBufState.prim.device))
                gfx::SetIndexBuffer(pass,nullptr,0);
        }
        R_ClearAllStreamSources(&gfxCmdBufState.prim);
        data=backEndData;
    }
    unsigned int fenceIdx=DX(nextFence);
    data->endFrameFence=DX(fencePool)[fenceIdx];
    DX(nextFence)=(fenceIdx+1u)&7u;
    EnterCriticalSection(&s_criticalSectionDxDevice);
    EndFrameFence(reinterpret_cast<gfx::Query *>(data->endFrameFence));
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
		const auto *blend = reinterpret_cast<const gfx::StateObject *>(R_HW_CreateBlendState(bits0));
		if (reinterpret_cast<const gfx::StateObject *>(gfxCmdBufState.blendState) != blend)
		{
			if (gfx::PassState *pass = gfx::RendererPass(gfx::g_renderer, gfxCmdBufState.prim.device))
				gfx::BindState(pass, blend, 0);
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
	gfx::Renderer *renderer = gfx::g_renderer;
	if (renderer == nullptr || !renderer->device.exclusiveHeld || g_hdr)  // (HDR: Hdr_ShowConstants has the curve)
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
	gfx::Win32_SetGammaRamp(static_cast<HWND>(renderer->device.host.window), ramp);
}

// 1407669E0, Vulkan: nothing to release. The Direct3D build releases its sampler states (made again at the new
// r_texFilterQuality) and its trees of blend and depth-stencil states; the renderer's samplers are made for every
// quality at start-up and its state objects (vk_state.h) live as long as it, since materials keep pointers to them.
void Store_ReleaseStateObjects()
{
}

void PIXSetMarker(unsigned int color,const char *format,...);  // 1400AE060: empty in the retail build

static void Store_SetGameTimeConst(GfxCmdBufSourceState *source,float gameTime)
{
    // floorf, inlined: the value itself when it does not fit an int (or is NaN)
    float whole=gameTime;
    const int truncated=static_cast<int>(gameTime);
    if(static_cast<unsigned int>(truncated)!=0x80000000u&&static_cast<float>(truncated)!=gameTime){
        unsigned int bits;
        __builtin_memcpy(&bits,&gameTime,sizeof(bits));
        whole=static_cast<float>(truncated-static_cast<int>(bits>>31));
    }
    const float frac=gameTime-whole;
    const float angle=frac*6.2831855f;
    float sinA,cosA;
    __asm__ volatile(
        "movss %2, %%xmm0\n\t"
        "callq *%3\n\t"
        "movss %%xmm0, %0\n\t"
        "shufps $1, %%xmm0, %%xmm0\n\t"
        "movss %%xmm0, %1"
        : "=m"(sinA), "=m"(cosA)
        : "m"(angle), "r"(&__libm_sse2_sincosf_)
        : "rax", "rcx", "rdx", "r8", "r9", "r10", "r11", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "memory"
    );
    source->input.consts[25][0]=sinA;
    source->input.consts[25][1]=cosA;
    source->input.consts[25][2]=frac;
    source->input.consts[25][3]=gameTime;
    ++source->constVersions[25];
}

static void Store_UpdateEntityMaterialTime(const StoreCmdBufContext *context,float materialTime)
{
    GfxCmdBufSourceState *source=context->source;
    if(materialTime<source->materialTime||materialTime>source->materialTime){
        source->materialTime=materialTime;
        Store_SetGameTimeConst(source,source->sceneDef.floatTime-materialTime);
        Store_SetPassVertexShaderStableArgs(context);
    }
}

static void Store_SetPassPixelShaderStableArgs(const StoreCmdBufContext *context)
{
    const MaterialPass *pass=context->state->pass;
    if(pass->stableArgCount!=0){
        StoreCmdBufContext localCtx=*context;
        R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
    }
}

static void Store_SetWorldIndexBuffer(GfxCmdBufState *state)
{
    ID3D11Buffer *worldIb=g_worldDraw->indexBuffer;
    if(state->prim.indexBuffer!=worldIb){
        state->prim.indexBuffer=worldIb;
        Vk_IASetIndexBuffer(state->prim.device,worldIb,57u,0u);  // IASetIndexBuffer
    }
}

// 14072C760  gfx_d3d/rb_backend.cpp:1574 (CoDMPServer_PC 00A516D0)
// Vulkan.
// Original Store MP 14072C760, ZM 14072A310, SP 1405CD820 (server R_ResolveFloatZ 00A516D0).
void R_ResolveFloatZ(const StoreCmdBufContext *context){
    GfxCmdBufSourceState *source=context->source;
    const StoreCmdBufContext localCtx=*context;
    source->viewportBehavior=1;
    source->renderTargetWidth=store_renderTargets[8].width;
    source->renderTargetHeight=store_renderTargets[8].height;
    R_SetRenderTarget(&localCtx,8);
    source->sceneViewport.x=0;
    source->sceneViewport.y=0;
    source->sceneViewport.width=source->renderTargetWidth;
    source->sceneViewport.height=source->renderTargetHeight;
    source->viewMode=VIEW_MODE_NONE;
    source->viewportIsDirty=true;
    R_Set2D(source);
    source->input.codeImages[18]=Image_GetProg(11);
    source->input.codeImageSamplerStates[18]=0x61;
    const unsigned int msType=DX(multiSampleType);
    if(msType==1){
        RB_DrawFullSceneTri(store_resolveFloatZ1);
    }else if(msType==2){
        RB_DrawFullSceneTri(store_resolveFloatZ2);
    }else if(msType==4){
        RB_DrawFullSceneTri(store_resolveFloatZ4);
    }else if(msType==8){
        RB_DrawFullSceneTri(store_resolveFloatZ8);
    }else if(msType==16){
        RB_DrawFullSceneTri(store_resolveFloatZ16);
    }
    RB_EndTessSurface();
    if(store_shaderImageSlotCount>0){
        GfxCmdBufState *state=context->state;
        for(unsigned int i=0;i<store_shaderImageSlotCount;++i){
            void *nullView=nullptr;
            state->samplerTexture[i]=nullptr;
            Vk_PSSetShaderResources(state->prim.device,i,1,&nullView);
        }
    }
    source->input.codeImages[18]=store_renderTargets[8].image;
}

// 14072E9F0  gfx_d3d/rb_backend.cpp:2633 (CoDMPServer_PC 00A538F0)
// Vulkan.
// Original Store MP 14072E9F0, ZM 14072C5A0, SP 1405CFB60 (server R_DrawSurfs 00A538F0).
void R_DrawSurfs(const StoreCmdBufContext *context,GfxDrawSurfListInfo *info){
    GfxCmdBufSourceState *source=context->source;
    Store_Set3DView(source);
    if(source->viewportIsDirty)
        Vk_FlushViewportToHardware(source,context->state);
    Store_CopyCustomCodeConstants(context);
    source->input.consts[0x6a][0]=0.0f;
    source->input.consts[0x6a][1]=0.0f;
    source->input.consts[0x6a][2]=0.0f;
    source->input.consts[0x6a][3]=0.0f;
    ++source->constVersions[0x6a];
    source->input.consts[0xa4][0]=0.0f;
    source->input.consts[0xa4][1]=0.0f;
    source->input.consts[0xa4][2]=0.0f;
    source->input.consts[0xa4][3]=0.0f;
    ++source->constVersions[0xa4];
    float dissolve[4]={0.0f,0.0f,0.0f,0.0f};
    if(r_swrk_override_characterDissolveColor!=nullptr){
        const float *vec=&r_swrk_override_characterDissolveColor->current.value;
        dissolve[0]=vec[0];
        dissolve[1]=vec[1];
        dissolve[2]=vec[2];
        dissolve[3]=vec[3];
    }
    source->input.consts[0xa4][0]=dissolve[0];
    source->input.consts[0xa4][1]=dissolve[1];
    source->input.consts[0xa4][2]=dissolve[2];
    source->input.consts[0xa4][3]=dissolve[3];
    ++source->constVersions[0xa4];
    RB_UI3D_SetShaderConstants(source,info->viewInfo!=nullptr?&info->viewInfo->rbUI3D:nullptr);
    RB_QRCode_SetShaderConstants(source,info->viewInfo!=nullptr?&info->viewInfo->rbQRCode:nullptr);
    GfxDrawSurfListArgs listArgs;
    listArgs.context=*context;
    listArgs.firstDrawSurfIndex=0;
    listArgs.pad=0;
    listArgs.info=info;
    const unsigned int drawSurfCount=info->drawSurfCount;
    while(listArgs.firstDrawSurfIndex!=drawSurfCount)
        listArgs.firstDrawSurfIndex+=R_RenderDrawSurfListMaterial(&listArgs);
    context->source->objectPlacement=nullptr;
    Store_ResetDepthHackNearClip(context->source);
    R_ChangeDepthRange(context->state,context->source->cameraView!=0?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
}

// 14072ED10  gfx_d3d/rb_backend.cpp:2765 (CoDMPServer_PC 00A53B60)
// Vulkan.
// Original Store MP 14072ED10, ZM 14072C8C0, SP 1405CFD60 (server R_DrawSurfsBsp 00A53B60).
void R_DrawSurfsBsp(const StoreCmdBufContext *context,GfxDrawSurfListInfo *info){
    GfxCmdBufSourceState *source=context->source;
    Store_Set3DView(source);
    if(source->viewportIsDirty)
        Vk_FlushViewportToHardware(source,context->state);
    Store_CopyCustomCodeConstants(context);
    R_UpdateMaterialTime(source,0.0f,0.0f);
    R_SetObjectPlacement(source,&gfxDrawConsts.identityPlacement);
    Store_ResetDepthHackNearClip(source);
    GfxCmdBufState *state=context->state;
    R_ChangeDepthRange(state,source->cameraView!=0?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
    if(state->samplerState[0xd]!=0x62u){
        state->samplerState[0xd]=0x62u;
        R_HW_ForceSamplerState(state->prim.device,0xdu,0x62u);
    }
    if(state->samplerState[0xf]!=0x72u){
        state->samplerState[0xf]=0x72u;
        R_HW_ForceSamplerState(state->prim.device,0xfu,0x72u);
    }
    ID3D11Buffer *worldIb=g_worldDraw->indexBuffer;
    if(state->prim.indexBuffer!=worldIb){
        state->prim.indexBuffer=worldIb;
        ID3D11DeviceContext *dev=state->prim.device;
        Vk_IASetIndexBuffer(dev,worldIb,57u,0u);
    }
    unsigned int idx=0;
    const unsigned int drawSurfCount=info->drawSurfCount;
    while(idx!=drawSurfCount){
        StoreCmdBufContext localCtx=*context;
        idx+=R_RenderDrawSurfBspListMaterial(&localCtx,info,idx);
    }
    context->source->objectPlacement=nullptr;
    Store_ResetDepthHackNearClip(context->source);
    R_ChangeDepthRange(context->state,context->source->cameraView!=0?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
}

// 14072F070  gfx_d3d/rb_backend.cpp:2858 (CoDMPServer_PC 00A53DB0)
// Vulkan.
// Original Store MP 14072F070, ZM 14072CC20, SP 1405CFF80 (server R_DrawSurfsStaticModel 00A53DB0 with R_RenderDrawSurfStaticModelListMaterial 00A53070 inlined).
void R_DrawSurfsStaticModel(const StoreCmdBufContext *context,GfxDrawSurfListInfo *info){
    GfxCmdBufSourceState *source=context->source;
    Store_Set3DView(source);
    if(source->viewportIsDirty)
        Vk_FlushViewportToHardware(source,context->state);
    Store_CopyCustomCodeConstants(context);
    R_UpdateMaterialTime(source,0.0f,0.0f);
    Store_ResetDepthHackNearClip(source);
    GfxCmdBufState *state=context->state;
    R_ChangeDepthRange(state,source->cameraView!=0?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
    source->objectPlacement=&s_manualObjectPlacement;
    if(state->samplerState[0xf]!=0x72u){
        state->samplerState[0xf]=0x72u;
        R_HW_ForceSamplerState(state->prim.device,0xfu,0x72u);
    }
    unsigned int idx=0;
    const unsigned int drawSurfCount=info->drawSurfCount;
    while(idx!=drawSurfCount){
        const unsigned int subListCount=info->drawSurfCount-idx;
        const unsigned long long drawSurf=info->drawSurfs[idx];
        StoreCmdBufContext localCtx=*context;
        const unsigned char techType=R_GetTechType(&localCtx,info,info->baseTechType,drawSurf);
        R_SetShadowableLight(context->source,static_cast<unsigned int>((drawSurf>>44)&0xffu));
        const Material *mat=store_sortedMaterials[(drawSurf>>32)&0xfffu];
        const MaterialTechnique *tech=mat->techniqueSet->techniques[techType];
        state->material=mat;
        state->technique=tech;
        unsigned int step=0;
        if(tech==nullptr){
            const unsigned long long key=drawSurf&0xffffffffc0000000ULL;
            while(step<subListCount){
                if((info->drawSurfs[idx+step]&0xffffffffc0000000ULL)!=key)
                    break;
                ++step;
            }
        } else {
            state->techType=techType;
            localCtx=*context;
            R_SetupPass(&localCtx,0);
            const MaterialPass *pass=state->pass;
            if(pass->stableArgCount!=0){
                localCtx=*context;
                R_SetPassPixelShaderStableArguments(&localCtx,pass->stableArgCount,pass->args+pass->perPrimArgCount+pass->perObjArgCount);
            }
            const auto *primDrawSurfPos=reinterpret_cast<const StoreStaticModelDrawSurfList *>(context->source->input.data->primDrawSurfsBuf+(drawSurf&0xffffu)*2u);
            const unsigned int surfType=static_cast<unsigned int>((drawSurf>>52)&0xfu);
            if(surfType==4u){
                localCtx=*context;
                R_DrawStaticModelsSkinnedDrawSurf(primDrawSurfPos,&localCtx,info);
            } else {
                localCtx=*context;
                R_SetupPassPerObjectArgs(&localCtx);
                localCtx=*context;
                R_DrawStaticModelsLit(primDrawSurfPos,&localCtx,info);
            }
            step=1;
        }
        idx+=step;
    }
    context->source->objectPlacement=nullptr;
    Store_ResetDepthHackNearClip(context->source);
    R_ChangeDepthRange(context->state,context->source->cameraView!=0?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL);
}

// 140737520  gfx_d3d/rb_backend.cpp (CoDMPServer_PC R_DrawSurfsDepthOnly 00A5B740)
// Vulkan.
// The depth prepass and shadow map draw: every surface with the depth prepass material (opaque) or its own (alpha
// tested), the first pass of the info's technique type, by surface type. The Store inlines R_SetCustomCodeConstants,
// R_ChangeDepthHackNearClip, R_SetGameTime, R_SetPixelShader and R_DrawXModelSurfCheckBreak, keeps the drawSurf
// compare mask in one 64-bit value, and draws a surface type above 10 never: the loop does not advance (bugs.tsv
// B0085).
void R_DrawSurfsDepthOnly(const StoreCmdBufContext *context,const GfxDrawSurfListInfo *info)
{
    GfxCmdBufSourceState *source=context->source;
    Store_Set3DView(source);
    if(source->viewportIsDirty)
        Vk_FlushViewportToHardware(source,context->state);
    Store_CopyCustomCodeConstants(context);
    RB_UI3D_SetShaderConstants(source,info->viewInfo!=nullptr?&info->viewInfo->rbUI3D:nullptr);
    const GfxDepthRangeType depthRange=source->cameraView!=0?GFX_DEPTH_RANGE_SCENE:GFX_DEPTH_RANGE_FULL;
    Store_ResetDepthHackNearClip(source);
    GfxCmdBufState *const state=context->state;
    R_ChangeDepthRange(state,depthRange);
    source->materialTime=0.0f;  // P0125 (B0036): the time set next is the scene's, not the last entity's
    Store_SetGameTimeConst(source,source->sceneDef.floatTime);
    const unsigned long long *const drawSurfs=info->drawSurfs;
    unsigned int index=0;
    while(index!=info->drawSurfCount){
        unsigned long long drawSurf=drawSurfs[index];
        const unsigned int sortType=static_cast<unsigned int>(drawSurf>>56)&3u;
        if(sortType==2){
            ++index;
            continue;
        }
        unsigned long long mask=0x03f0000000000000ULL;
        const Material *material;
        const char *mode;
        if(sortType!=0){
            mask=0x03f00fff00000000ULL;
            material=rgp.sortedMaterials[(drawSurf>>32)&0xfffu];
            mode="ALPHA";
        }else{
            material=rgp.depthPrepassMaterial;
            mode="STD";
        }
        const unsigned char techType=info->baseTechType;
        const MaterialTechnique *technique=material->techniqueSet->techniques[techType];
        if(technique==nullptr){
            ++index;
            continue;
        }
        R_SetState(state,&material->stateBitsTable[material->stateBitsEntry[techType]]);
        const MaterialPass *pass=&technique->passArray[0];
        const MaterialPixelShader *pixelShader=pass->pixelShader;
        if(state->pixelShader!=pixelShader){  // PSSetShader (slot 9)
            Vk_PSSetShader(state->prim.device,
                        pixelShader?pixelShader->ps:nullptr,nullptr,0u);
            state->pixelShader=pixelShader;
        }
        state->material=material;
        state->technique=technique;
        state->pass=pass;
        R_SetPassShaderStableArguments(context,pass->stableArgCount,pass->args+pass->perObjArgCount+pass->perPrimArgCount);
        source=context->source;
        const GfxBackEndData *const data=source->input.data;
        StoreCmdBufContext localCtx;
        switch(static_cast<unsigned int>(drawSurf>>52)&0xfu){
        case 0:
        case 1:{
            PIXSetMarker(0xffffffffu,"SF_TRIANGLES - %s",mode);
            R_SetObjectPlacement(source,&gfxDrawConsts.identityPlacement);
            Store_SetWorldIndexBuffer(context->state);
            localCtx=*context;
            R_SetupPassPerObjectArgs(&localCtx);
            const unsigned long long key=drawSurf&mask;
            GfxCmdBufState *const drawState=context->state;
            for(;;){
                Store_SetPassPrimVertexShaderArgs(context);
                GfxTrianglesDrawStream stream;
                stream.primDrawSurfPos=&data->primDrawSurfsBuf[static_cast<unsigned int>(drawSurf&0xffffULL)*2u];
                localCtx=*context;
                stream.whiteTexture=reinterpret_cast<GfxTexture *>(localCtx.source);
                stream.sourceState=reinterpret_cast<GfxCmdBufSourceState *>(localCtx.state);
                stream.surfaces=store_world->dpvs.surfaces;
                R_DrawBspDrawSurfs(&stream,drawState);
                ++index;
                drawSurf=drawSurfs[index];
                if(index==info->drawSurfCount||(drawSurf&mask)!=key)
                    break;
            }
            break;
        }
        case 2:
        case 3:{
            PIXSetMarker(0xffffffffu,"SF_STATICMODEL_RIGID - %s",mode);
            Store_SetPassVertexShaderStableArgs(context);
            source=context->source;
            source->objectPlacement=&s_manualObjectPlacement;
            localCtx=*context;
            R_SetupPassPerObjectArgs(&localCtx);
            const unsigned long long key=drawSurf&mask;
            for(;;){
                localCtx=*context;
                R_DrawStaticModels(reinterpret_cast<const StoreStaticModelDrawSurfList *>(
                    &data->primDrawSurfsBuf[static_cast<unsigned int>(drawSurf&0xffffULL)*2u]),&localCtx,info);
                ++index;
                drawSurf=drawSurfs[index];
                if(index==info->drawSurfCount||(drawSurf&mask)!=key)
                    break;
            }
            break;
        }
        case 4:
            PIXSetMarker(0xffffffffu,"SF_STATICMODEL_RIGID - %s",mode);
            Store_SetPassPixelShaderStableArgs(context);
            source->objectPlacement=&s_manualObjectPlacement;
            localCtx=*context;
            R_DrawStaticModelDrawSurfNonOptimized(reinterpret_cast<const StoreStaticModelDrawSurfList *>(
                &data->primDrawSurfsBuf[static_cast<unsigned int>(drawSurf&0xffffULL)*2u]),&localCtx);
            ++index;
            break;
        case 5:{
            PIXSetMarker(0xffffffffu,"SF_BMODEL - %s",mode);
            Store_SetPassPixelShaderStableArgs(context);
            GfxCmdBufState *const drawState=context->state;
            Store_SetWorldIndexBuffer(drawState);
            localCtx=*context;
            R_SetupPassPerObjectArgs(&localCtx);
            const unsigned long long key=drawSurf&mask;
            for(;;){
                const BModelSurface *bSurf=reinterpret_cast<const BModelSurface *>(
                    &data->surfsBuffer[static_cast<unsigned int>(drawSurf&0xffffULL)*4u]);
                const StoreBspSurfNode *surface=bSurf->surf;
                localCtx=*context;
                // (the Store passes whatever rdx holds as the surface: R_SetBModelPlacement does not read it)
                R_SetBModelPlacement(&localCtx,surface,bSurf->placement);
                int worldDecl=4;
                if((drawState->technique->flags&8)!=0)
                    worldDecl=drawState->material->techniqueSet->worldVertFormat+4;
                drawState->prim.vertDeclType=worldDecl;
                R_UpdateVertexDecl(drawState);
                R_SetStreamsForBspSurface(&drawState->prim,&surface->tris);
                Store_SetPassPrimVertexShaderArgs(context);
                GfxDrawPrimArgs args;
                args.vertexCount=surface->tris.vertexCount;
                args.triCount=surface->tris.triCount;
                args.baseIndex=surface->tris.baseIndex;
                R_DrawIndexedPrimitive(context->state,&drawState->prim,&args);
                ++index;
                drawSurf=drawSurfs[index];
                if(index==info->drawSurfCount||(drawSurf&mask)!=key)
                    break;
            }
            break;
        }
        case 6:
        case 7:{
            PIXSetMarker(0xffffffffu,"SF_XMODEL_RIGID - %s",mode);
            source->objectPlacement=&s_manualObjectPlacement;
            if(info->cameraView!=0){
                const GfxModelSkinnedSurface *modelSurf=reinterpret_cast<const GfxModelSkinnedSurface *>(
                    &data->surfsBuffer[static_cast<unsigned int>(drawSurf&0xffffULL)*4u]);
                const unsigned short entIndex=modelSurf->info.gfxEntIndex;
                Store_UpdateEntityMaterialTime(context,entIndex!=0?data->gfxEnts[entIndex].materialTime:0.0f);
            }
            Store_SetPassPixelShaderStableArgs(context);
            localCtx=*context;
            R_SetupPassPerObjectArgs(&localCtx);
            localCtx=*context;
            const unsigned int remaining=info->drawSurfCount-index;
            if(info->cameraView!=0)
                index+=R_DrawXModelSurfCameraInternal(&drawSurfs[index],remaining,&localCtx,info);
            else
                index+=R_DrawXModelSurfInternal(&drawSurfs[index],remaining,&localCtx,info);
            break;
        }
        case 8:{
            const unsigned long long key=drawSurf&mask;
            context->state->prim.vertDeclType=1;
            R_UpdateVertexDecl(context->state);
            for(;;){
                const GfxModelRigidSurface *modelSurf=reinterpret_cast<const GfxModelRigidSurface *>(
                    &data->surfsBuffer[static_cast<unsigned int>(drawSurf&0xffffULL)*4u]);
                if(info->cameraView!=0){
                    const unsigned short entIndex=modelSurf->surf.info.gfxEntIndex;
                    Store_UpdateEntityMaterialTime(context,entIndex!=0?data->gfxEnts[entIndex].materialTime:0.0f);
                    if((drawSurf&0x0300000000000000ULL)!=0)
                        mask|=0x1ff0000u;
                }
                Store_SetPassPixelShaderStableArgs(context);
                const int pieceCount=modelSurf->surf.skinnedCachedOffset>-16?1:-16-modelSurf->surf.skinnedCachedOffset;
                for(int piece=0;piece<pieceCount;++piece){
                    R_SetObjectPlacement(source,&modelSurf->pieces[piece].placement);
                    localCtx=*context;
                    R_SetupPassPerObjectArgs(&localCtx);
                    Store_SetPassPrimVertexShaderArgs(context);
                    source=context->source;
                    const StoreXSurface *xsurf=reinterpret_cast<const StoreXSurface *>(modelSurf->surf.xsurf);
                    localCtx=*context;
                    R_DrawXModelSkinnedUncached(&localCtx,xsurf,xsurf->verts,modelSurf->pieces[piece].baseIndex,
                        modelSurf->pieces[piece].triCount,modelSurf->pieces[piece].vertCount);
                }
                ++index;
                drawSurf=drawSurfs[index];
                if(index==info->drawSurfCount||(drawSurf&mask)!=key)
                    break;
            }
            break;
        }
        case 9:
        case 10:{
            PIXSetMarker(0xffffffffu,"SF_XMODEL_SKINNED - %s",mode);
            R_SetObjectPlacement(source,&source->skinnedPlacement);
            const GfxBackEndData *skinData=source->input.data;
            const GfxModelSkinnedSurface *modelSurf=reinterpret_cast<const GfxModelSkinnedSurface *>(
                &skinData->surfsBuffer[static_cast<unsigned int>(drawSurf&0xffffULL)*4u]);
            const unsigned short firstEntIndex=modelSurf->info.gfxEntIndex;
            float materialTime=0.0f;
            unsigned long long drawMask=mask;
            if(info->cameraView!=0){
                if(firstEntIndex!=0)
                    materialTime=skinData->gfxEnts[firstEntIndex].materialTime;
                Store_UpdateEntityMaterialTime(context,materialTime);
                if(sortType!=0)
                    drawMask|=0x1ff0000u;
            }
            Store_SetPassPixelShaderStableArgs(context);
            unsigned int materialTimeBits;
            __builtin_memcpy(&materialTimeBits,&materialTime,sizeof(materialTimeBits));
            const unsigned long long key=drawMask&drawSurf;
            for(;;){
                Store_SetPassPrimVertexShaderArgs(context);
                localCtx=*context;
                R_SetupPassPerObjectArgs(&localCtx);
                localCtx=*context;
                R_DrawXModelSkinnedModelSurf(&localCtx,modelSurf);
                ++index;
                if(index==info->drawSurfCount)
                    break;
                const unsigned long long next=drawSurfs[index];
                if((drawMask&next)!=key)
                    break;
                if(info->cameraView!=0){
                    // R_DrawXModelSurfCheckBreak, inlined: the surface just drawn's entity, not the next one's
                    const unsigned short entIndex=modelSurf->info.gfxEntIndex;
                    if(entIndex!=firstEntIndex){
                        unsigned int changed;
                        if(entIndex!=0){
                            const GfxEntity *ent=&data->gfxEnts[entIndex];
                            unsigned int entTimeBits;
                            __builtin_memcpy(&entTimeBits,&ent->materialTime,sizeof(entTimeBits));
                            unsigned int burnBits;
                            __builtin_memcpy(&burnBits,&ent->destructibleBurnAmount,sizeof(burnBits));
                            changed=(ent->renderFxFlags&0x40000000u)|(materialTimeBits^entTimeBits)|burnBits;
                        }else{
                            changed=materialTimeBits;
                        }
                        if(changed!=0)
                            break;
                    }
                }
                modelSurf=reinterpret_cast<const GfxModelSkinnedSurface *>(
                    &context->source->input.data->surfsBuffer[static_cast<unsigned int>(next&0xffffULL)*4u]);
            }
            break;
        }
        default:  // P0108 (B0085): no such surface type; the original never got past it
            ++index;
            break;
        }
    }
}
// 14072C680
// Vulkan: the bound target's image resolved into the image's when it is multisampled, or copied when it is not (the
// whole images, as GetResource gives them); the back buffer is copied from the frame's swapchain image.
void R_Resolve(const StoreCmdBufContext *context,GfxImage *image) {
    if(g_hdr)  // P0194
        image=Hdr_ResolveDestination(image,context->state->renderTargetId==2||context->state->renderTargetId==3);
    gfx::PassState *pass=Vk_Pass(context->state->prim.device);
    gfx::TargetView *source=gfx::TargetOf(store_renderTargets[context->state->renderTargetId].colorView);
    gfx::Image *destination=gfx::TextureOf(image);
    if(pass==nullptr||source==nullptr||destination==nullptr)
        return;
    if(source->kind==gfx::TARGET_BACK_BUFFER)
        gfx::CopyBackBuffer(pass,destination);
    else if(source->samples>1)
        gfx::ResolveImage(pass,destination,source->image);
    else
        gfx::CopyImage(pass,destination,source->image);
}

// 140731C40
// Vulkan: the image made again as a 256 x 256 RGBA target with every mip when it is not a 256 x 256 target already
// (the faithful test: not 256 x 256, or not D3D11_USAGE_DEFAULT, which only the targets are; it then makes an
// R8G8B8A8_UNORM shader resource and render target with GENERATE_MIPS), render target 25's first mip copied into its
// first, its mips made, then the command's callback.
void RB_PCCopyImageGenMIPCmd(GfxRenderCommandExecState *execState)
{
    const auto *cmd=static_cast<const GfxCmdPCCopyImageGenMIP *>(execState->cmd);
    GfxImage *image=cmd->image;
    gfx::Renderer *renderer=gfx::g_renderer;
    gfx::Image *texture=gfx::TextureOf(image);
    const gfx::Image *owner=texture!=nullptr&&texture->owner!=nullptr?texture->owner:texture;
    if(owner==nullptr||owner->desc.width!=256||owner->desc.height!=256||!(owner->desc.usage&gfx::IMAGE_COLOR_TARGET)){
        if(texture!=nullptr)
            gfx::ReleaseEngineTexture(&renderer->textures,texture,gfx::ReleaseFrame());
        const gfx::EngineTextureDesc desc={gfx::ENGINE_MAP_2D,256,256,1,0,gfx::ENGINE_IMAGE_TARGET,28};
        texture=gfx::CreateEngineTexture(&renderer->textures,&desc,nullptr);
        gfx::SetTexture(image,texture);
    }
    if(gfx::PassState *pass=Vk_Pass(DX(context))){
        const gfx::TargetView *source=gfx::TargetOf(store_renderTargets[25].colorView);
        if(texture!=nullptr&&source!=nullptr&&source->image!=nullptr){
            gfx::CopyFirstMip(pass,texture,source->image);
            gfx::GenerateMips(pass,texture);
        }
    }
    cmd->callback(cmd->job);
    const auto *cur=static_cast<const unsigned char *>(execState->cmd);
    execState->cmd=cur+reinterpret_cast<const GfxCmdHeader *>(cur)->byteCount;
}

#endif
