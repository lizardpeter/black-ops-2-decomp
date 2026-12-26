// enhanced/gfx_vk/r_material.cpp: gfx_d3d/r_material.cpp's resource functions for the Vulkan renderer. A
// MaterialVertexShader / MaterialPixelShader holds the renderer's Shader where the Direct3D build keeps its shader
// object, a MaterialVertexDeclaration's routing.decl[] the vertex layouts where it keeps input layouts, and GfxStateBits'
// three state objects are the renderer's (vk_state.h), which carry the state bits that select the pipeline. The faithful versions are in
// src/gfx_d3d/r_material_store.cpp; each keeps its bookkeeping here.
#define T6_SOURCE "gfx_d3d/r_material.cpp"
#if defined(T6_STORE) && defined(T6_EXPLICIT)
#include "gfx_d3d/r_store_local.h"
#include "enhanced/hdr.h"
#include "enhanced/gfx_vk/vk_renderer.h"

namespace {

gfx::ShaderStore *Shaders()
{
	return &gfx::g_renderer->shaders;
}

template <typename T>
gfx::Shader *ShaderOf(T *engineShader)
{
	return reinterpret_cast<gfx::Shader *>(engineShader);
}

}  // namespace

void Load_CreateStateBits()
{
	GfxStateBits *stateBits = varGfxStateBits;
	if (!Dvar_GetBool(store_imageCreateDvar))
	{
		stateBits->rasterizerState = nullptr;
		stateBits->blendState = nullptr;
		stateBits->depthStencilState = nullptr;
		return;
	}
	gfx::StateStore *states = &gfx::g_renderer->states;
	const unsigned bits0 = stateBits->loadBits[0], bits1 = stateBits->loadBits[1];
	// the rasterizer's depth bias as the faithful function computes it: the shadow maps' (offset 3) from the dvars when
	// the material loads, negated for reversed depth
	const unsigned polygonOffset = (bits1 >> 4) & 3u;
	float bias, slope;
	if (polygonOffset == 3u)
	{
		bias = static_cast<float>(static_cast<int>(0u - static_cast<unsigned>(Dvar_GetInt(sm_polygonOffsetBias))));
		slope = -Dvar_GetFloat(sm_polygonOffsetScale);
	}
	else
	{
		bias = static_cast<float>(static_cast<int>(polygonOffset << 8));
		slope = static_cast<float>(polygonOffset);
	}
	stateBits->rasterizerState = reinterpret_cast<ID3D11RasterizerState *>(const_cast<gfx::StateObject *>(gfx::RasterState(states, bits0, bits1, bias, slope)));
	stateBits->blendState = R_HW_CreateBlendState(bits0);
	stateBits->depthStencilState = R_HW_CreateDepthStencilState(bits1, 0xff);
}

// 140211020, Vulkan: nothing to release. The faithful Material_ReleaseMaterialResources (src/gfx_d3d/r_material_store.cpp)
// gives back the material's references to its blend, depth-stencil and rasterizer states; the renderer's state
// objects are interned, one per set of bits for the renderer's life (vk_state.h), as Direct3D 11 keeps one object per
// description, and are not counted, so the material's go with nothing to do. Release on them would be a call into
// the state object itself.
void Material_ReleaseMaterialResources(Material *)
{
}

void Load_CreateMaterialPixelShader(GfxPixelShaderLoadDef *loadDef, MaterialPixelShader *mtlShader)
{
	if (!Dvar_GetBool(store_imageCreateDvar))
	{
		mtlShader->ps = nullptr;
		return;
	}
	unsigned int size = loadDef->programSize;
	const void *const program = Hdr_PixelShader(loadDef->program, &size);  // P0194
	mtlShader->ps = reinterpret_cast<ID3D11PixelShader *>(gfx::CreateEngineShader(Shaders(), program, size, gfx::SHADER_STAGE_PIXEL));
	__atomic_fetch_add(&store_totalExternalBytes, 10000, __ATOMIC_SEQ_CST);
}

void Load_CreateMaterialVertexShader(GfxVertexShaderLoadDef *loadDef, MaterialVertexShader *mtlShader)
{
	if (!Dvar_GetBool(store_imageCreateDvar))
	{
		mtlShader->vs = nullptr;
		return;
	}
	mtlShader->vs = reinterpret_cast<ID3D11VertexShader *>(
		gfx::CreateEngineShader(Shaders(), loadDef->program, loadDef->programSize, gfx::SHADER_STAGE_VERTEX));
	__atomic_fetch_add(&store_totalExternalBytes, 10000, __ATOMIC_SEQ_CST);
}

// The faithful element table (the routing's sources in the declaration type's stream table), matched against the
// vertex shader's own input signature, read from the same bytecode the Direct3D build hands to CreateInputLayout.
ID3D11InputLayout *Material_BuildVertexDecl(const MaterialStreamRouting *routingData, int streamCount, const unsigned char *sourceTable,
	const void *program, unsigned int programSize)
{
	gfx::VertexElement elements[16];
	unsigned count = 0;
	for (int i = 0; i < streamCount && count < 16; ++i)
	{
		const unsigned char *srcInfo = sourceTable + routingData[i].source * 3u;
		const unsigned char streamIndex = srcInfo[0];
		if (streamIndex == 0xFF)
			return nullptr;  // a source this declaration type doesn't have
		if (streamIndex == 0xFE)
			continue;
		const StreamDestInfo &dest = s_streamDestInfo[routingData[i].dest];
		elements[count++] = {dest.semanticName, dest.semanticIndex, srcInfo[2], streamIndex, srcInfo[1]};
	}
	if (gfx::g_renderer == nullptr)
		return nullptr;
	gfx::Shader signature = {};
	if (!gfx::ReadInputSignature(program, programSize, signature.inputs, gfx::SIGNATURE_MAX, &signature.inputCount))
		signature.inputCount = 0;
	return reinterpret_cast<ID3D11InputLayout *>(gfx::CreateEngineVertexLayout(Shaders(), elements, count, &signature));
}

void Material_ReleaseTechniqueSetResources(MaterialTechniqueSet *techniqueSet)
{
	for (int techIndex = 0; techIndex < 36; ++techIndex)
	{
		MaterialTechnique *technique = techniqueSet->techniques[techIndex];
		if (technique == nullptr)
			continue;
		for (int passIndex = 0; passIndex < static_cast<int>(technique->passCount); ++passIndex)
		{
			MaterialPass &pass = technique->passArray[passIndex];
			if (pass.pixelShader->ps != nullptr)
			{
				gfx::ReleaseEngineShader(Shaders(), ShaderOf(pass.pixelShader->ps));
				pass.pixelShader->ps = nullptr;
			}
			if (pass.vertexShader->vs != nullptr)
			{
				gfx::ReleaseEngineShader(Shaders(), ShaderOf(pass.vertexShader->vs));
				pass.vertexShader->vs = nullptr;
			}
			MaterialVertexDeclaration *decl = pass.vertexDecl;
			if (decl->isLoaded)
			{
				decl->isLoaded = false;
				for (int declIndex = 0; declIndex < 20; ++declIndex)
				{
					if (decl->routing.decl[declIndex] != nullptr)
					{
						gfx::ReleaseEngineVertexLayout(Shaders(), reinterpret_cast<gfx::VertexLayout *>(decl->routing.decl[declIndex]));
						decl->routing.decl[declIndex] = nullptr;
					}
				}
			}
		}
	}
}

// The Direct3D build draws with every shader once so its driver compiles them before they are needed. The Vulkan
// renderer compiles at load, so only the bookkeeping is kept: the same number of materials a frame, and r_warmShaders
// turned off at the end.
void Material_WarmAllShaders()
{
	int perFrame = store_materialWarmPerFrame + Dvar_GetInt(r_shaderWarmingPerFrame);
	if (perFrame > 50)
		perFrame = 50;
	store_materialWarmPerFrame = perFrame;
	int end = DX(lastMaterialWarmed) + store_materialWarmPerFrame;
	if (end > store_materialCount)
		end = store_materialCount;
	DX(lastMaterialWarmed) = end;
	if (end == store_materialCount)
	{
		store_materialWarmPerFrame = 0;
		DX(lastMaterialWarmed) = 0;
		Dvar_SetBoolFromSource(r_warmShaders, false, DVAR_SOURCE_INTERNAL);
	}
}
#endif
