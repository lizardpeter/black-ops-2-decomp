// enhanced/gfx_vk/r_shade.cpp: gfx_d3d/r_shade.cpp's pass set-up and dynamic geometry for the Vulkan renderer. The
// shaders and vertex declarations a pass names are the renderer's (vk_shader.h); the frame's dynamic vertex and index
// buffers are engine buffers mapped as Direct3D maps them (vk_buffer.h). The faithful versions are in
// src/gfx_d3d/r_shade_store.cpp.
#define T6_SOURCE "gfx_d3d/r_shade.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "gfx_d3d/r_store_local.h"
#include "enhanced/gfx_vk/engine_objects.h"
#include <string.h>

void R_SetPassShaderStableArguments(const StoreCmdBufContext *context, unsigned int argCount, const MaterialShaderArgument *arg);

namespace {

gfxvk::PassState *PassOf(GfxCmdBufState *state)
{
	return gfxvk::RendererPass(gfxvk::g_renderer, state->prim.device);
}

// Map with WRITE_NO_OVERWRITE (`used` non-zero: the copy being filled) or WRITE_DISCARD (the next copy).
void *Map(ID3D11Buffer *buffer, int used)
{
	gfxvk::Renderer *renderer = gfxvk::g_renderer;
	return gfxvk::MapEngineBuffer(&renderer->buffers, reinterpret_cast<gfxvk::EngineBuffer *>(buffer), used == 0, renderer->device.frameNumber);
}

}  // namespace

// 1407743E0 (MP; ZM 140771F20, SP 140615BA0), Vulkan.
int R_SetIndexDataIndexCount(GfxCmdBufState *state, const unsigned short *indices, int indexCount)
{
	GfxIndexBufferState *ib = state->backEndData->dynamicIndexBuffer;
	Sys_EnterCriticalSection(CRITSECT_DXCONTEXT);
	GfxIndexBufferState *locked = state->backEndData->dynamicIndexBuffer;
	if (locked->used + indexCount > locked->total)
		locked->used = 0;
	const int baseIndex = locked->used;
	const int used = ib->used;
	ID3D11Buffer *buffer = ib->buffer;
	unsigned char *mapped = static_cast<unsigned char *>(Map(buffer, used));
	unsigned char *dest = mapped != nullptr ? mapped + static_cast<long long>(used * 2) : nullptr;
	if (dest != nullptr)
		memcpy(dest, indices, static_cast<size_t>(indexCount * 2));
	if (state->prim.indexBuffer != buffer)
	{
		state->prim.indexBuffer = buffer;
		if (gfxvk::PassState *pass = PassOf(state))
			gfxvk::SetIndexBuffer(pass, reinterpret_cast<gfxvk::EngineBuffer *>(buffer), 0);
	}
	if (dest != nullptr)
		ib->used += indexCount;
	Sys_LeaveCriticalSection(CRITSECT_DXCONTEXT);
	return baseIndex;
}

// 140774530 (MP; ZM 140772070, SP 140615CC0), Vulkan.
void R_UpdateVertexDecl(GfxCmdBufState *state)
{
	const MaterialPass *pass = state->pass;
	const MaterialVertexDeclaration *decl = pass->vertexDecl;
	const MaterialVertexShader *shader = pass->vertexShader;
	gfxvk::PassState *bound = PassOf(state);
	ID3D11InputLayout *layout = decl ? decl->routing.decl[state->prim.vertDeclType] : nullptr;
	if (state->prim.vertexDecl != layout)
	{
		if (bound != nullptr)
			gfxvk::SetVertexLayout(bound, reinterpret_cast<const gfxvk::VertexLayout *>(layout));
		state->prim.vertexDecl = layout;
		decl = pass->vertexDecl;
	}
	if (decl->routing.decl[state->prim.vertDeclType] == nullptr)
	{
		Com_Error(ERR_FATAL, "Vertex type %i doesn't have the information used by shader %s in material %s\n",
			state->prim.vertDeclType, shader->name, state->material->name);
	}
	if (state->vertexShader != shader)
	{
		if (bound != nullptr)
			bound->vertexShader = shader ? reinterpret_cast<const gfxvk::Shader *>(shader->vs) : nullptr;
		state->vertexShader = shader;
	}
}

// 140774620 (MP; ZM 140772160, SP 140615DB0), Vulkan.
void R_SetupPass(const StoreCmdBufContext *context, unsigned int passIndex)
{
	GfxCmdBufState *state = context->state;
	const MaterialPass *pass = &state->technique->passArray[passIndex];
	state->pass = pass;
	state->passIndex = passIndex;
	const Material *material = state->material;
	R_SetState(state, &material->stateBitsTable[passIndex + material->stateBitsEntry[state->techType]]);
	const MaterialPixelShader *pixelShader = pass->pixelShader;
	if (state->pixelShader != pixelShader)
	{
		if (gfxvk::PassState *bound = PassOf(state))
			bound->pixelShader = pixelShader ? reinterpret_cast<const gfxvk::Shader *>(pixelShader->ps) : nullptr;
		state->pixelShader = pixelShader;
	}
	if (pass->stableArgCount != 0)
	{
		const MaterialShaderArgument *args = pass->args + pass->perPrimArgCount + pass->perObjArgCount;
		R_SetPassShaderStableArguments(context, pass->stableArgCount, args);
	}
}

// 140774700 (MP; ZM 140772240, SP 140615E90), Vulkan: 32-byte vertices appended to the frame's dynamic vertex buffer;
// nothing starts it over (bugs.tsv B0030, kept).
int R_SetVertexData(GfxCmdBufState *state, const void *data, int vertexCount)
{
	Sys_EnterCriticalSection(CRITSECT_DXCONTEXT);
	const int bytes = vertexCount << 5;
	GfxVertexBufferState *vb = state->backEndData->dynamicVertexBuffer;
	const int used = vb->used;
	unsigned char *mapped = static_cast<unsigned char *>(Map(vb->buffer, used));
	unsigned char *dest = mapped != nullptr ? mapped + static_cast<long long>(used) : nullptr;
	if (dest != nullptr)
		memcpy(dest, data, static_cast<size_t>(bytes));
	const int offset = vb->used;
	vb->used = offset + bytes;
	Sys_LeaveCriticalSection(CRITSECT_DXCONTEXT);
	return offset;
}
#endif
