// enhanced/gfx_vk/vk_shader.cpp: the engine's shaders and vertex declarations (vk_shader.h).
#ifdef T6_EXPLICIT
#include "enhanced/gfx_vk/vk_shader.h"
#include "enhanced/gfx_vk/vk_lock.h"
#include "enhanced/gfx_vk/sweep_table.h"

#include <string.h>

namespace gfx {
namespace {

uint32_t Read32(const uint8_t *p)
{
	return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}

constexpr uint32_t FourCC(char a, char b, char c, char d)
{
	return uint32_t(uint8_t(a)) | uint32_t(uint8_t(b)) << 8 | uint32_t(uint8_t(c)) << 16 | uint32_t(uint8_t(d)) << 24;
}

// Semantics compare without case, as D3D11 compares them.
bool SameSemantic(const char *a, const char *b)
{
	for (;; ++a, ++b)
	{
		char x = *a, y = *b;
		if (x >= 'a' && x <= 'z')
			x = static_cast<char>(x - 'a' + 'A');
		if (y >= 'a' && y <= 'z')
			y = static_cast<char>(y - 'a' + 'A');
		if (x != y)
			return false;
		if (x == 0)
			return true;
	}
}

}  // namespace

namespace {

uint64_t PoolId(ShaderStore *store, uint32_t slot)
{
	return ++store->lastId << POOL_ID_SLOT_BITS | slot;
}

void Released(ShaderStore *store)
{
	++store->releases;
	store->releaseFrame = store->device->frameNumber;
}

}  // namespace

bool ReadInputSignature(const void *dxbcData, size_t size, SignatureElement *elements, uint32_t max, uint32_t *count)
{
	*count = 0;
	const uint8_t *dxbc = static_cast<const uint8_t *>(dxbcData);
	if (size < 32 || Read32(dxbc) != FourCC('D', 'X', 'B', 'C'))
		return false;
	const uint32_t chunks = Read32(dxbc + 28);
	if (chunks > 64 || 32 + size_t(chunks) * 4 > size)
		return false;
	for (uint32_t i = 0; i < chunks; ++i)
	{
		const uint32_t offset = Read32(dxbc + 32 + 4 * i);
		if (offset > size || size - offset < 8 || Read32(dxbc + offset) != FourCC('I', 'S', 'G', 'N'))
			continue;
		const uint32_t length = Read32(dxbc + offset + 4);
		if (length > size - offset - 8 || length < 8)
			return false;
		const uint8_t *chunk = dxbc + offset + 8;
		const uint32_t n = Read32(chunk);
		if (n > max || 8 + size_t(n) * 24 > length)
			return false;
		for (uint32_t e = 0; e < n; ++e)
		{
			const uint8_t *element = chunk + 8 + e * 24;
			SignatureElement &out = elements[e];
			memset(&out, 0, sizeof(out));
			const uint32_t nameOffset = Read32(element);
			if (nameOffset >= length)
				return false;
			// the name, bounded by the chunk and by the field
			uint32_t c = 0;
			while (c + 1 < sizeof(out.name) && nameOffset + c < length && chunk[nameOffset + c] != 0)
			{
				out.name[c] = static_cast<char>(chunk[nameOffset + c]);
				++c;
			}
			out.index = Read32(element + 4);
			out.systemValue = Read32(element + 8);
			out.componentType = Read32(element + 12);
			out.reg = Read32(element + 16);
			out.mask = element[20];
		}
		*count = n;
		return true;
	}
	return false;
}

void InitShaderStore(ShaderStore *store, Device *device, void *arena, size_t arenaSize)
{
	memset(store, 0, sizeof(*store));
	store->device = device;
	store->arena.base = static_cast<uint8_t *>(arena);
	store->arena.size = arenaSize;
	for (uint32_t i = 0; i < SHADER_POOL_SIZE; ++i)
		store->freeShaders[i] = SHADER_POOL_SIZE - 1 - i;
	store->freeShaderCount = SHADER_POOL_SIZE;
	for (uint32_t i = 0; i < LAYOUT_POOL_SIZE; ++i)
		store->freeLayouts[i] = LAYOUT_POOL_SIZE - 1 - i;
	store->freeLayoutCount = LAYOUT_POOL_SIZE;
}

void DestroyShaderStore(ShaderStore *store)
{
	if (store->device == nullptr)
		return;
	for (uint32_t i = 0; i < SHADER_POOL_SIZE; ++i)
	{
		DestroyEngineShader(store->device, &store->shaders[i]);
	}
	memset(store, 0, sizeof(*store));
}

Shader *CreateEngineShader(ShaderStore *store, const void *dxbc, size_t size, ShaderStage stage)
{
	Lock lock(&store->lock);
	if (store->freeShaderCount == 0)
		return nullptr;
	Shader *shader = &store->shaders[store->freeShaders[store->freeShaderCount - 1]];
	memset(shader, 0, sizeof(*shader));
	if (!CompileEngineShader(store, dxbc, size, stage, shader))
	{
		++store->failures;
		memset(shader, 0, sizeof(*shader));
		return nullptr;
	}
	shader->id = PoolId(store, static_cast<uint32_t>(shader - store->shaders));
	--store->freeShaderCount;
	if (stage == SHADER_STAGE_VERTEX && !ReadInputSignature(dxbc, size, shader->inputs, SIGNATURE_MAX, &shader->inputCount))
		shader->inputCount = 0;  // a shader without inputs (it builds its vertices from SV_VertexID)
	return shader;
}

void ReleaseEngineShader(ShaderStore *store, Shader *shader)
{
	if (shader == nullptr)
		return;
	Lock lock(&store->lock);
	DestroyEngineShader(store->device, shader);
	memset(shader, 0, sizeof(*shader));
	store->freeShaders[store->freeShaderCount++] = static_cast<uint32_t>(shader - store->shaders);
	Released(store);
}

bool BuildVertexLayout(const VertexElement *elements, uint32_t count, const Shader *vertexShader, VertexLayout *layout)
{
	memset(layout, 0, sizeof(*layout));
	for (uint32_t s = 0; s < vertexShader->inputCount; ++s)
	{
		const SignatureElement &input = vertexShader->inputs[s];
		if (input.systemValue != 0)
			continue;  // SV_VertexID, SV_InstanceID: the GPU supplies them
		const VertexElement *found = nullptr;
		for (uint32_t e = 0; e < count && found == nullptr; ++e)
			if (elements[e].semanticIndex == input.index && SameSemantic(elements[e].semantic, input.name))
				found = &elements[e];
		if (found == nullptr)
			return false;  // CreateInputLayout fails on an input the declaration doesn't supply
		if (layout->attributeCount == PIPELINE_MAX_VERTEX_ATTRIBUTES || !AddVertexAttribute(layout, input, *found))
			return false;
		// one binding per vertex buffer slot the declaration reads; the stride comes with the buffer
		bool known = false;
		for (uint32_t b = 0; b < layout->bindingCount; ++b)
			known |= layout->bindings[b].binding == found->slot;
		if (!known)
		{
			if (layout->bindingCount == PIPELINE_MAX_VERTEX_BINDINGS)
				return false;
			layout->bindings[layout->bindingCount++].binding = found->slot;  // (its other fields 0: no stride, per vertex)
		}
	}
	return true;
}

VertexLayout *CreateEngineVertexLayout(ShaderStore *store, const VertexElement *elements, uint32_t count, const Shader *vertexShader)
{
	if (vertexShader == nullptr)
		return nullptr;
	VertexLayout built;
	if (!BuildVertexLayout(elements, count, vertexShader, &built))
		return nullptr;
	Lock lock(&store->lock);
	if (store->freeLayoutCount == 0)
		return nullptr;
	VertexLayout *layout = &store->layouts[store->freeLayouts[--store->freeLayoutCount]];
	*layout = built;
	layout->id = PoolId(store, static_cast<uint32_t>(layout - store->layouts));
	return layout;
}

void ReleaseEngineVertexLayout(ShaderStore *store, VertexLayout *layout)
{
	if (layout == nullptr)
		return;
	Lock lock(&store->lock);
	memset(layout, 0, sizeof(*layout));
	store->freeLayouts[store->freeLayoutCount++] = static_cast<uint32_t>(layout - store->layouts);
	Released(store);
}

uint32_t CollectReleasedPipelines(PipelineTable *table, ShaderStore *store, uint32_t finished)
{
	if (__atomic_load_n(&store->releases, __ATOMIC_RELAXED) == store->swept)
		return 0;
	// the store stays locked: a shader released meanwhile may be in a frame the GPU hasn't finished
	Lock storeLock(&store->lock);
	if (static_cast<int32_t>(finished - store->releaseFrame) < 0)
		return 0;
	store->swept = store->releases;
	Lock lock(&table->lock);
	const uint32_t slots = (1u << POOL_ID_SLOT_BITS) - 1;
	return SweepTable(table->entries, PIPELINE_TABLE_SIZE, &table->count,
		[&](const PipelineDesc &desc) {
			// (an id of 0: no pixel shader, or a caller's own objects)
			const uint64_t vertex = desc.vertexId & ~static_cast<uint64_t>(MODEL_VARIANT_ID);
			return (vertex == 0 || store->shaders[vertex & slots].id == vertex) &&
			       (desc.pixelId == 0 || store->shaders[desc.pixelId & slots].id == desc.pixelId) &&
			       (desc.layoutId == 0 || store->layouts[desc.layoutId & slots].id == desc.layoutId);
		},
		[](const PipelineDesc &desc) { return HashDesc(&desc); },
		[&](PipelineEntry &entry) { DestroyTablePipeline(table, &entry); });
}

}  // namespace gfx
#endif  // T6_EXPLICIT
