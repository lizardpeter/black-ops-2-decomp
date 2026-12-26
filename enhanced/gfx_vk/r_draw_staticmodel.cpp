// Static models in batches (Vulkan and Direct3D 12). Each list shares an XSurface. Keep the Store's order and split at any resource change.
#define T6_SOURCE "gfx_d3d/r_draw_staticmodel.cpp"
#if defined(T6_STORE) && defined(T6_EXPLICIT)
// The Store header models a register as a union named __m128. Keep that
// layout private to the include so lit_batch_simd.h sees the compiler vector.
#include "../simd_cpu.h"
#define __m128 StoreModelRegister
#include "gfx_d3d/r_store_local.h"
#undef __m128
static_assert(sizeof(StoreModelRegister) == sizeof(__m128), "Store register width");
#define T6_GFX_ENGINE_HELPERS
#include "enhanced/gfx_vk/engine_objects.h"
#include "lit_batch_simd.h"

extern const dvar_t *r_vkModelInstancing;

namespace {

static_assert(sizeof(float) * gfx::MODEL_ROWS * 4 == gfx::MODEL_BYTES, "Model cb3 layout");

void SetModel(unsigned char *dst, const GfxStaticModelDrawInst &inst, const float *ref, bool lit)
{
#ifdef __AVX2__
	PlaceModel(dst, inst, ref);
#else
	gfx::ModelPlacement(dst, inst, ref);
#endif
	if (lit)
	{
		float sh[4][4];
		R_SetStaticModelLightingConsts(inst.lightingHandle, inst.visibility, &inst.lightingSH, sh[0], sh[1], sh[2], sh[3]);
		__builtin_memcpy(dst + 64, sh, sizeof(sh));
	}
}

// The renderer owns the allocation until the GPU finishes this recording. After a batch the engine's copy is
// the last model in the run, marked dirty so a subsequent regular draw always uploads the single-record value.
bool TryBatch(GfxCmdBufPrimState &prim, gfx::PassState *pass, const GfxStaticModelDrawInst *models,
              const unsigned short *indices, unsigned count, const float *ref, bool lit, unsigned indexCount)
{
	gfx::Constants allocation;
	if (!gfx::AllocateConstants(pass->context, count * gfx::MODEL_RECORD, &allocation))
		return false;
	for (unsigned slot = 0; slot < 3; ++slot)
	{
		if (!prim.constantsDirty[slot])
			continue;
		if (!gfx::SetConstants(pass, slot, prim.constants[slot], s_constantBufferSize[slot]))
			return false;
		prim.constantsDirty[slot] = false;
	}
	auto *out = static_cast<unsigned char *>(allocation.data);
#ifdef __AVX2__
	if (lit)
		WriteModelBatch<true>(out, prim.constants[3], models, indices, count, ref, modelLightGlob.invImageHeight);
	else
		WriteModelBatch<false>(out, prim.constants[3], models, indices, count, ref, 0.0f);
#else
	for (unsigned i = 0; i < count; ++i)
	{
		SetModel(prim.constants[3], models[indices[i]], ref, lit);
		__builtin_memcpy(out + i * gfx::MODEL_RECORD, prim.constants[3], gfx::MODEL_BYTES);
	}
#endif
	prim.constantsDirty[3] = true;
	R_VkSetDrawCamera(pass);
	return gfx::DrawModelBatch(pass, &gfx::g_renderer->pipelines, indexCount, 0, 0, allocation, count, lit);
}

void DrawModels(const StoreStaticModelDrawSurf *list, const StoreCmdBufContext *context, bool lit,
                const GfxTexture **probeState, const unsigned char *lod)
{
	GfxCmdBufState *state = context->state;
	auto &prim = state->prim;
	const StoreXSurface *surface = list->xsurf;
	GfxDrawPrimArgs args{surface->vertexCount, surface->triCount, 0};
	if (prim.indexBuffer != surface->ib)
	{
		prim.indexBuffer = surface->ib;
		Vk_IASetIndexBuffer(prim.device, surface->ib, 0x39u, 0u);
	}
	const float zero[3] = {};
	const float *ref = list->cullDist != 0.0f ? list->lightingOrigin : zero;
	const auto *models = store_world->dpvs.smodelDrawInsts;
	gfx::PassState *pass = nullptr;
	if (list->instCount > 1 && r_vkModelInstancing && Dvar_GetBool(r_vkModelInstancing))
		pass = Vk_Pass(prim.device);
	bool batch = gfx::CanInstanceModels(pass, lit);
	for (unsigned i = 0; i < list->instCount;)
	{
		const auto *indices = list->instIndices + i;
		const auto &first = models[*indices];
		if (probeState)
		{
			const unsigned index = first.reflectionProbeIndex;
			const GfxTexture *texture = &g_worldDraw->reflectionProbeTextures[index];
			if (*probeState != texture)
			{
				*probeState = texture;
				Vk_PSSetShaderResources(prim.device, 15, 1, texture);
				__builtin_memcpy(prim.constants[3] + 128, &g_worldDraw->reflectionProbes[index].lightingSH, 48);
				prim.constantsDirty[3] = true;
			}
		}
		if (lod)
		{
			const unsigned stride = 4, offset = static_cast<unsigned>(surface->baseVertIndex) * 4;
			const auto &info = first.lmapVertexInfo[lod[*indices]];
			Vk_IASetVertexBuffers(prim.device, 2, 1, &info.lmapVertexColorsVB, &stride, &offset);
		}
		if (batch)
		{
			const unsigned count = gfx::ModelRun(models, indices, list->instCount - i, probeState != nullptr, lod);
			if (count >= 2)
			{
				if (TryBatch(prim, pass, models, indices, count, ref, lit, static_cast<unsigned>(args.triCount) * 3))
				{
					i += count;
					continue;
				}
				// No draw was recorded. Replay this run from its first model with the ordinary shader.
				batch = false;
			}
		}
		SetModel(prim.constants[3], first, ref, lit);
		prim.constantsDirty[3] = true;
		R_DrawIndexedPrimitive(state, &prim, &args);
		++i;
	}
	if (lod)
	{
		prim.streams.strides[2] = 0;
		prim.streams.vbs[2] = nullptr;
		prim.streams.offsets[2] = 0;
		Vk_IASetVertexBuffers(prim.device, 2, 1, &prim.streams.vbs[2], &prim.streams.strides[2], &prim.streams.offsets[2]);
	}
}

} // namespace

// MP 140775820, ZM 140773360
void R_DrawStaticModelLitNoPrepass(StoreStaticModelDrawSurf *list, const StoreCmdBufContext *context)
{
	DrawModels(list, context, true, (list->customSamplerFlags & 1) ? &list->reflectionProbeTexture : nullptr, nullptr);
}

// MP 140775B20, ZM 140773660
void R_DrawStaticModelLitLightmapVCNoPrepass(StoreStaticModelDrawSurf *list, const StoreCmdBufContext *context)
{
	DrawModels(list, context, true, (list->customSamplerFlags & 1) ? &list->reflectionProbeTexture : nullptr,
	           context->source->input.data->lodData[list->viewInfoIndex]);
}

// MP 1407756A0, ZM 1407731E0
void R_DrawStaticModelSurf(const StoreStaticModelDrawSurf *list, const StoreCmdBufContext *context)
{
	DrawModels(list, context, false, nullptr, nullptr);
}
#endif
