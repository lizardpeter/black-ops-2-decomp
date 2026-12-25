// enhanced/gfx_vk/vk_pipeline.cpp: the pipeline layout, the state bits, the pipelines and their cache (vk_pipeline.h).
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_pipeline.h"
#include "enhanced/gfx_vk/vk_shader.h"
#include "enhanced/gfx_vk/vk_lock.h"

#include <string.h>

namespace gfx {
namespace {

// The engine's state tables (include/gfx_d3d/r_store_local.h, read from the Store exe's state decoders): D3D11 enum
// values, 0 where the engine's table has no valid entry.
const uint8_t CULL_TABLE[4] = {1, 1, 3, 2};
const uint8_t BLEND_TABLE[16] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 0, 1, 1, 3, 2};
const uint8_t BLEND_OP_TABLE[8] = {1, 1, 2, 3, 4, 5, 0, 0};
const uint8_t DEPTH_TEST_TABLE[4] = {8, 5, 3, 7};
const uint8_t STENCIL_OP_TABLE[8] = {1, 2, 3, 4, 5, 6, 7, 8};
const uint8_t STENCIL_FUNC_TABLE[8] = {1, 2, 3, 4, 5, 6, 7, 8};


// D3D11_BLEND (1-10) as a Vulkan factor; false for 0, which CreateBlendState rejects. An alpha factor may not be a
// colour one (D3D11 rejects SRC_COLOR, INV_SRC_COLOR, DEST_COLOR and INV_DEST_COLOR there).
bool BlendFactor(uint32_t d3d, bool alpha, VkBlendFactor *factor)
{
	static const VkBlendFactor FACTORS[11] = {
		VK_BLEND_FACTOR_ZERO, VK_BLEND_FACTOR_ZERO, VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_SRC_COLOR,
		VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR, VK_BLEND_FACTOR_SRC_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
		VK_BLEND_FACTOR_DST_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA, VK_BLEND_FACTOR_DST_COLOR,
		VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR};
	if (d3d == 0 || d3d > 10)
		return false;
	if (alpha && (d3d == 3 || d3d == 4 || d3d == 9 || d3d == 10))
		return false;
	*factor = FACTORS[d3d];
	return true;
}

// D3D11_BLEND_OP (1-5); false for 0.
bool BlendOp(uint32_t d3d, VkBlendOp *op)
{
	static const VkBlendOp OPS[6] = {VK_BLEND_OP_ADD, VK_BLEND_OP_ADD, VK_BLEND_OP_SUBTRACT, VK_BLEND_OP_REVERSE_SUBTRACT, VK_BLEND_OP_MIN, VK_BLEND_OP_MAX};
	if (d3d == 0 || d3d > 5)
		return false;
	*op = OPS[d3d];
	return true;
}

// D3D11_COMPARISON_FUNC and D3D11_STENCIL_OP both run 1-8 in Vulkan's order from 0.
VkCompareOp Compare(uint32_t d3d)
{
	return static_cast<VkCompareOp>(d3d - 1);
}

VkStencilOp StencilOp(uint32_t d3d)
{
	return static_cast<VkStencilOp>(d3d - 1);
}

uint32_t Hash(const uint8_t key[PIPELINE_SAMPLERS])
{
	uint32_t hash = 2166136261u;
	for (uint32_t i = 0; i < PIPELINE_SAMPLERS; ++i)
		hash = (hash ^ key[i]) * 16777619u;
	return hash;
}

}  // namespace

ShaderBindings PipelineShaderBindings()
{
	ShaderBindings bindings;
	bindings.constantSet = 0;
	bindings.constantBinding = 0;
	bindings.textureSet = 0;
	bindings.textureBinding = PIPELINE_TEXTURE_BINDING;
	bindings.samplerSet = 1;
	bindings.samplerBinding = 0;
	bindings.cameraBinding = PIPELINE_CAMERA_BINDING;
	return bindings;
}

bool CreatePipelineLayout(PipelineLayout *layout, Device *device, const SamplerTable *samplers, const CameraLatch *latch)
{
	memset(layout, 0, sizeof(*layout));
	layout->device = device;
	layout->samplers = samplers;
	layout->latch = latch;
	VkDescriptorSetLayoutBinding pushed[PIPELINE_CONSTANT_BUFFERS + PIPELINE_TEXTURES + 1] = {};
	for (uint32_t i = 0; i < PIPELINE_CONSTANT_BUFFERS; ++i)
	{
		pushed[i].binding = i;
		pushed[i].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
		pushed[i].descriptorCount = 1;
		pushed[i].stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
	}
	for (uint32_t i = 0; i < PIPELINE_TEXTURES; ++i)
	{
		VkDescriptorSetLayoutBinding &binding = pushed[PIPELINE_CONSTANT_BUFFERS + i];
		binding.binding = PIPELINE_TEXTURE_BINDING + i;
		binding.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
		binding.descriptorCount = 1;
		binding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
	}
	VkDescriptorSetLayoutBinding &camera = pushed[PIPELINE_CONSTANT_BUFFERS + PIPELINE_TEXTURES];
	camera.binding = PIPELINE_CAMERA_BINDING;
	camera.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
	camera.descriptorCount = 1;
	camera.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
	VkDescriptorSetLayoutCreateInfo info = {};
	info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
	info.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT_KHR;
	info.bindingCount = PIPELINE_CONSTANT_BUFFERS + PIPELINE_TEXTURES + 1;
	info.pBindings = pushed;
	VkDescriptorSetLayoutBinding sampled[PIPELINE_SAMPLERS] = {};
	for (uint32_t i = 0; i < PIPELINE_SAMPLERS; ++i)
	{
		sampled[i].binding = i;
		sampled[i].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
		sampled[i].descriptorCount = 1;
		sampled[i].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
	}
	VkDescriptorSetLayoutCreateInfo samplerInfo = {};
	samplerInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
	samplerInfo.bindingCount = PIPELINE_SAMPLERS;
	samplerInfo.pBindings = sampled;
	if (device->vk.CreateDescriptorSetLayout(device->handle, &info, nullptr, &layout->pushed) != VK_SUCCESS
		|| device->vk.CreateDescriptorSetLayout(device->handle, &samplerInfo, nullptr, &layout->sampled) != VK_SUCCESS)
	{
		DestroyPipelineLayout(layout);
		return false;
	}
	const VkDescriptorSetLayout sets[2] = {layout->pushed, layout->sampled};
	VkPipelineLayoutCreateInfo layoutInfo = {};
	layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
	layoutInfo.setLayoutCount = 2;
	layoutInfo.pSetLayouts = sets;
	VkDescriptorPoolSize poolSize = {VK_DESCRIPTOR_TYPE_SAMPLER, SAMPLER_SET_CACHE * PIPELINE_SAMPLERS};
	VkDescriptorPoolCreateInfo poolInfo = {};
	poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
	poolInfo.maxSets = SAMPLER_SET_CACHE;
	poolInfo.poolSizeCount = 1;
	poolInfo.pPoolSizes = &poolSize;
	if (device->vk.CreatePipelineLayout(device->handle, &layoutInfo, nullptr, &layout->handle) != VK_SUCCESS
		|| device->vk.CreateDescriptorPool(device->handle, &poolInfo, nullptr, &layout->pool) != VK_SUCCESS)
	{
		DestroyPipelineLayout(layout);
		return false;
	}
	return true;
}

void DestroyPipelineLayout(PipelineLayout *layout)
{
	Device *device = layout->device;
	if (device == nullptr)
		return;
	if (layout->pool != VK_NULL_HANDLE)
		device->vk.DestroyDescriptorPool(device->handle, layout->pool, nullptr);  // and every set from it
	if (layout->handle != VK_NULL_HANDLE)
		device->vk.DestroyPipelineLayout(device->handle, layout->handle, nullptr);
	if (layout->pushed != VK_NULL_HANDLE)
		device->vk.DestroyDescriptorSetLayout(device->handle, layout->pushed, nullptr);
	if (layout->sampled != VK_NULL_HANDLE)
		device->vk.DestroyDescriptorSetLayout(device->handle, layout->sampled, nullptr);
	memset(layout, 0, sizeof(*layout));
}

VkDescriptorSet SamplerSet(PipelineLayout *layout, const VkSampler samplers[PIPELINE_SAMPLERS])
{
	// the key: each register's sampler as its place among the table's distinct samplers; an unbound register gets
	// the first (a descriptor must be valid whether or not the shader reads it)
	const SamplerTable *table = layout->samplers;
	uint8_t key[PIPELINE_SAMPLERS];
	for (uint32_t r = 0; r < PIPELINE_SAMPLERS; ++r)
	{
		key[r] = 0;
		for (uint32_t u = 0; u < table->uniqueCount; ++u)
		{
			if (table->unique[u] == samplers[r])
			{
				key[r] = static_cast<uint8_t>(u);
				break;
			}
		}
	}
	return SamplerSetByIndex(layout, key);
}

VkDescriptorSet SamplerSetByIndex(PipelineLayout *layout, const uint8_t (&key)[PIPELINE_SAMPLERS])
{
	const SamplerTable *table = layout->samplers;
	const Device *device = layout->device;
	Lock lock(&layout->lock);
	uint32_t slot = Hash(key) & (SAMPLER_SET_CACHE - 1);
	for (uint32_t probe = 0; probe < SAMPLER_SET_CACHE; ++probe, slot = (slot + 1) & (SAMPLER_SET_CACHE - 1))
	{
		SamplerSetEntry &entry = layout->entries[slot];
		if (entry.set != VK_NULL_HANDLE)
		{
			if (memcmp(entry.samplers, key, sizeof(key)) == 0)
				return entry.set;
			continue;
		}
		// a new combination: a set from the pool, written once
		VkDescriptorSetAllocateInfo allocate = {};
		allocate.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
		allocate.descriptorPool = layout->pool;
		allocate.descriptorSetCount = 1;
		allocate.pSetLayouts = &layout->sampled;
		VkDescriptorSet set = VK_NULL_HANDLE;
		if (device->vk.AllocateDescriptorSets(device->handle, &allocate, &set) != VK_SUCCESS)
			return VK_NULL_HANDLE;
		VkDescriptorImageInfo images[PIPELINE_SAMPLERS] = {};
		VkWriteDescriptorSet writes[PIPELINE_SAMPLERS] = {};
		for (uint32_t r = 0; r < PIPELINE_SAMPLERS; ++r)
		{
			images[r].sampler = table->unique[key[r]];
			writes[r].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
			writes[r].dstSet = set;
			writes[r].dstBinding = r;
			writes[r].descriptorCount = 1;
			writes[r].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
			writes[r].pImageInfo = &images[r];
		}
		device->vk.UpdateDescriptorSets(device->handle, PIPELINE_SAMPLERS, writes, 0, nullptr);
		memcpy(entry.samplers, key, sizeof(key));
		entry.set = set;
		++layout->entryCount;
		return set;
	}
	return VK_NULL_HANDLE;
}

void PushConstantBuffer(const PipelineLayout *layout, VkCommandBuffer commands, uint32_t reg, VkBuffer buffer, VkDeviceSize offset, VkDeviceSize range)
{
	VkDescriptorBufferInfo info = {buffer, offset, range};
	VkWriteDescriptorSet write = {};
	write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
	write.dstBinding = reg;
	write.descriptorCount = 1;
	write.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
	write.pBufferInfo = &info;
	layout->device->vk.CmdPushDescriptorSetKHR(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, layout->handle, 0, 1, &write);
}

void PushTexture(const PipelineLayout *layout, VkCommandBuffer commands, uint32_t reg, VkImageView view, VkImageLayout imageLayout)
{
	VkDescriptorImageInfo info = {VK_NULL_HANDLE, view, imageLayout};
	VkWriteDescriptorSet write = {};
	write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
	write.dstBinding = PIPELINE_TEXTURE_BINDING + reg;
	write.descriptorCount = 1;
	write.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
	write.pImageInfo = &info;
	layout->device->vk.CmdPushDescriptorSetKHR(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, layout->handle, 0, 1, &write);
}

void BindSamplerSet(const PipelineLayout *layout, VkCommandBuffer commands, VkDescriptorSet set)
{
	layout->device->vk.CmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, layout->handle, 1, 1, &set, 0, nullptr);
}

bool DescribeState(uint32_t bits0, uint32_t bits1, StateDescription *state)
{
	memset(state, 0, sizeof(*state));
	// Load_CreateStateBits' rasterizer: bit 31 wireframe, cull from bits 14-15, polygon offset from bits1 4-5
	state->polygonMode = (bits0 >> 31) ? VK_POLYGON_MODE_LINE : VK_POLYGON_MODE_FILL;
	const uint32_t cull = CULL_TABLE[(bits0 >> 14) & 3];
	state->cullMode = cull == 3 ? VK_CULL_MODE_BACK_BIT : cull == 2 ? VK_CULL_MODE_FRONT_BIT : VK_CULL_MODE_NONE;
	state->polygonOffset = (bits1 >> 4) & 3;
	if (state->polygonOffset != 3)
	{
		state->depthBiasConstant = static_cast<float>(state->polygonOffset << 8);
		state->depthBiasSlope = static_cast<float>(state->polygonOffset);
	}
	// R_HW_CreateBlendState: blending on when the colour op (bits 8-10) is not 0; write RGB with bit 27, A with bit 28
	VkPipelineColorBlendAttachmentState &blend = state->blend;
	blend.blendEnable = (bits0 & 0x700) ? VK_TRUE : VK_FALSE;
	blend.colorWriteMask = ((bits0 & 0x08000000u) ? 7u : 0u) | ((bits0 >> 25) & 8u);
	state->blendCreated = true;
	if (blend.blendEnable)
	{
		state->blendCreated = BlendFactor(BLEND_TABLE[bits0 & 0xF], false, &blend.srcColorBlendFactor)
			&& BlendFactor(BLEND_TABLE[(bits0 >> 4) & 0xF], false, &blend.dstColorBlendFactor)
			&& BlendOp(BLEND_OP_TABLE[(bits0 >> 8) & 7], &blend.colorBlendOp)
			&& BlendFactor(BLEND_TABLE[(bits0 >> 16) & 0xF], true, &blend.srcAlphaBlendFactor)
			&& BlendFactor(BLEND_TABLE[(bits0 >> 20) & 0xF], true, &blend.dstAlphaBlendFactor)
			&& BlendOp(BLEND_OP_TABLE[(bits0 >> 24) & 7], &blend.alphaBlendOp);
	}
	if (!state->blendCreated)
	{
		// CreateBlendState failed: the engine binds no blend state, which is D3D11's default (no blending, every
		// channel written)
		memset(&blend, 0, sizeof(blend));
		blend.colorWriteMask = 0xF;
	}
	// R_HW_CreateDepthStencilState
	state->depthTest = ((bits1 >> 1) & 1) == 0;
	state->depthWrite = state->depthTest && (bits1 & 1);
	state->depthCompare = Compare(DEPTH_TEST_TABLE[(bits1 >> 2) & 3]);
	if (bits1 & 0xC0)
	{
		const bool front = (bits1 & 0x40) != 0;
		state->stencilTest = front;  // a back-face-only stencil leaves stencil off
		uint32_t bits = front ? bits1 : (bits1 & 0x7F);
		if ((bits & 0x80) == 0)
		{
			// one-sided: the back face takes the front face's operations
			bits &= 0xFFFFF;
			bits |= (bits & 0xFFFFFF00u) << 12;
		}
		state->front.failOp = StencilOp(STENCIL_OP_TABLE[(bits >> 11) & 7]);
		state->front.depthFailOp = StencilOp(STENCIL_OP_TABLE[(bits >> 14) & 7]);
		state->front.passOp = StencilOp(STENCIL_OP_TABLE[(bits >> 8) & 7]);
		state->front.compareOp = Compare(STENCIL_FUNC_TABLE[(bits >> 17) & 7]);
		state->back.failOp = StencilOp(STENCIL_OP_TABLE[(bits >> 23) & 7]);
		state->back.depthFailOp = StencilOp(STENCIL_OP_TABLE[(bits >> 26) & 7]);
		state->back.passOp = StencilOp(STENCIL_OP_TABLE[(bits >> 20) & 7]);
		state->back.compareOp = Compare(STENCIL_FUNC_TABLE[(bits >> 29) & 7]);
	}
	state->front.compareMask = state->back.compareMask = 0xFF;
	state->front.writeMask = state->back.writeMask = 0xFF;
	return true;
}

bool CreatePipelineCache(PipelineCache *cache, Device *device, const void *data, size_t size)
{
	memset(cache, 0, sizeof(*cache));
	cache->device = device;
	VkPipelineCacheCreateInfo info = {};
	info.sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO;
	info.initialDataSize = data != nullptr ? size : 0;
	info.pInitialData = data;
	if (device->vk.CreatePipelineCache(device->handle, &info, nullptr, &cache->handle) == VK_SUCCESS)
		return true;
	// some drivers refuse data they don't like instead of ignoring it: start empty
	info.initialDataSize = 0;
	info.pInitialData = nullptr;
	return device->vk.CreatePipelineCache(device->handle, &info, nullptr, &cache->handle) == VK_SUCCESS;
}

void DestroyPipelineCache(PipelineCache *cache)
{
	if (cache->device != nullptr && cache->handle != VK_NULL_HANDLE)
		cache->device->vk.DestroyPipelineCache(cache->device->handle, cache->handle, nullptr);
	memset(cache, 0, sizeof(*cache));
}

bool GetPipelineCacheData(const PipelineCache *cache, void *data, size_t *size)
{
	const VkResult result = cache->device->vk.GetPipelineCacheData(cache->device->handle, cache->handle, size, data);
	return result == VK_SUCCESS || (data != nullptr && result == VK_INCOMPLETE);
}

bool CreateShaderModule(Device *device, const uint32_t *words, uint32_t wordCount, VkShaderModule *module)
{
	VkShaderModuleCreateInfo info = {};
	info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
	info.codeSize = static_cast<size_t>(wordCount) * 4;
	info.pCode = words;
	return device->vk.CreateShaderModule(device->handle, &info, nullptr, module) == VK_SUCCESS;
}

bool CreatePipeline(PipelineCache *cache, const PipelineLayout *layout, const PipelineDesc *desc, VkPipeline *pipeline)
{
	const Device *device = layout->device;
	StateDescription state;
	DescribeState(desc->stateBits0, desc->stateBits1, &state);
	VkPipelineShaderStageCreateInfo stages[2] = {};
	stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
	stages[0].module = desc->vertex;
	stages[0].pName = "main";
	stages[1] = stages[0];
	stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
	stages[1].module = desc->pixel;
	VkPipelineVertexInputStateCreateInfo vertexInput = {};
	vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
	if (desc->vertexLayout != nullptr)
	{
		vertexInput.vertexBindingDescriptionCount = desc->vertexLayout->bindingCount;
		vertexInput.pVertexBindingDescriptions = desc->vertexLayout->bindings;
		vertexInput.vertexAttributeDescriptionCount = desc->vertexLayout->attributeCount;
		vertexInput.pVertexAttributeDescriptions = desc->vertexLayout->attributes;
	}
	VkPipelineInputAssemblyStateCreateInfo assembly = {};
	assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
	assembly.topology = desc->topology;
	VkPipelineViewportStateCreateInfo viewport = {};
	viewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
	viewport.viewportCount = 1;
	viewport.scissorCount = 1;
	VkPipelineRasterizationStateCreateInfo raster = {};
	raster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
	// a device without non-solid fill draws a wireframe state filled (a debug view's only)
	raster.polygonMode = state.polygonMode == VK_POLYGON_MODE_LINE && device->fillModeNonSolid ? VK_POLYGON_MODE_LINE : VK_POLYGON_MODE_FILL;
	raster.cullMode = state.cullMode;
	raster.frontFace = VK_FRONT_FACE_CLOCKWISE;  // D3D11's FrontCounterClockwise 0, with the viewport flipped
	raster.depthBiasEnable = state.polygonOffset != 0 ? VK_TRUE : VK_FALSE;
	raster.lineWidth = 1.0f;
	VkPipelineMultisampleStateCreateInfo multisample = {};
	multisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
	multisample.rasterizationSamples = desc->pass.samples != 0 ? desc->pass.samples : VK_SAMPLE_COUNT_1_BIT;
	VkPipelineDepthStencilStateCreateInfo depthStencil = {};
	depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
	depthStencil.depthTestEnable = state.depthTest ? VK_TRUE : VK_FALSE;
	depthStencil.depthWriteEnable = state.depthWrite ? VK_TRUE : VK_FALSE;
	depthStencil.depthCompareOp = state.depthCompare;
	depthStencil.stencilTestEnable = state.stencilTest ? VK_TRUE : VK_FALSE;
	depthStencil.front = state.front;
	depthStencil.back = state.back;
	// the same blend for every target: D3D11's IndependentBlendEnable is off, so RenderTarget[0] applies to all
	VkPipelineColorBlendAttachmentState blends[CONTEXT_MAX_COLOR_TARGETS];
	for (uint32_t i = 0; i < desc->pass.colorCount && i < CONTEXT_MAX_COLOR_TARGETS; ++i)
		blends[i] = state.blend;
	VkPipelineColorBlendStateCreateInfo blend = {};
	blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
	blend.attachmentCount = desc->pass.colorCount;
	blend.pAttachments = blends;
	// the vertex buffers' strides too: a D3D11 input layout has none, they come with IASetVertexBuffers
	// (vkCmdBindVertexBuffers2)
	const VkDynamicState dynamic[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_DEPTH_BIAS,
		VK_DYNAMIC_STATE_STENCIL_REFERENCE, VK_DYNAMIC_STATE_STENCIL_WRITE_MASK, VK_DYNAMIC_STATE_VERTEX_INPUT_BINDING_STRIDE};
	VkPipelineDynamicStateCreateInfo dynamicState = {};
	dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
	dynamicState.dynamicStateCount = sizeof(dynamic) / sizeof(dynamic[0]);
	dynamicState.pDynamicStates = dynamic;
	VkPipelineRenderingCreateInfo rendering = {};
	rendering.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
	rendering.colorAttachmentCount = desc->pass.colorCount;
	rendering.pColorAttachmentFormats = desc->pass.colors;
	rendering.depthAttachmentFormat = desc->pass.depth;
	rendering.stencilAttachmentFormat = desc->pass.stencil;
	VkGraphicsPipelineCreateInfo info = {};
	info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
	info.pNext = &rendering;
	info.stageCount = desc->pixel != VK_NULL_HANDLE ? 2 : 1;
	info.pStages = stages;
	info.pVertexInputState = &vertexInput;
	info.pInputAssemblyState = &assembly;
	info.pViewportState = &viewport;
	info.pRasterizationState = &raster;
	info.pMultisampleState = &multisample;
	info.pDepthStencilState = &depthStencil;
	info.pColorBlendState = &blend;
	info.pDynamicState = &dynamicState;
	info.layout = layout->handle;
	return device->vk.CreateGraphicsPipelines(device->handle, cache != nullptr ? cache->handle : VK_NULL_HANDLE, 1, &info, nullptr, pipeline) == VK_SUCCESS;
}

namespace {

struct TableLock
{
	volatile int *flag;
	explicit TableLock(volatile int *f) : flag(f)
	{
		while (__atomic_exchange_n(flag, 1, __ATOMIC_ACQUIRE) != 0)
		{
			while (__atomic_load_n(flag, __ATOMIC_RELAXED) != 0)
			{
			}
		}
	}
	~TableLock() { __atomic_store_n(flag, 0, __ATOMIC_RELEASE); }
};

// The description's bytes that select the pipeline (PipelineDesc is all plain values with no padding but at the end
// of PassFormats, which is zeroed by whoever fills it).
uint64_t HashDesc(const PipelineDesc *desc)
{
	const unsigned char *bytes = reinterpret_cast<const unsigned char *>(desc);
	uint64_t hash = 0xCBF29CE484222325ull;  // FNV-1a
	for (size_t i = 0; i < sizeof(*desc); ++i)
		hash = (hash ^ bytes[i]) * 0x100000001B3ull;
	return hash;
}

bool SameDesc(const PipelineDesc *a, const PipelineDesc *b)
{
	return memcmp(a, b, sizeof(*a)) == 0;
}

}  // namespace

void InitPipelineTable(PipelineTable *table, PipelineCache *cache, PipelineLayout *layout)
{
	memset(table, 0, sizeof(*table));
	table->cache = cache;
	table->layout = layout;
}

void DestroyPipelineTable(PipelineTable *table)
{
	if (table->layout == nullptr)
		return;
	const Device *device = table->layout->device;
	for (PipelineEntry &entry : table->entries)
		if (entry.pipeline != VK_NULL_HANDLE)
			device->vk.DestroyPipeline(device->handle, entry.pipeline, nullptr);
	memset(table, 0, sizeof(*table));
}

VkPipeline GetPipeline(PipelineTable *table, const PipelineDesc *desc)
{
	TableLock lock(&table->lock);
	uint32_t index = static_cast<uint32_t>(HashDesc(desc)) & (PIPELINE_TABLE_SIZE - 1);
	for (uint32_t probe = 0; probe < PIPELINE_TABLE_SIZE; ++probe, index = (index + 1) & (PIPELINE_TABLE_SIZE - 1))
	{
		PipelineEntry &entry = table->entries[index];
		const bool used = entry.pipeline != VK_NULL_HANDLE || entry.failed;
		if (used)
		{
			if (SameDesc(&entry.desc, desc))
				return entry.pipeline;
			continue;
		}
		// new: made under the lock (another thread asking for the same one waits for it rather than making it twice)
		if (table->count >= PIPELINE_TABLE_SIZE - PIPELINE_TABLE_SIZE / 8)
			return VK_NULL_HANDLE;  // keep the table sparse enough to probe
		entry.desc = *desc;
		if (!CreatePipeline(table->cache, table->layout, desc, &entry.pipeline))
		{
			entry.pipeline = VK_NULL_HANDLE;
			entry.failed = true;
			++table->failures;
		}
		++table->count;
		return entry.pipeline;
	}
	return VK_NULL_HANDLE;
}

bool CompileEngineShader(ShaderStore *store, const void *dxbc, size_t size, ShaderStage stage, Shader *shader)
{
	const Host &host = store->device->host;
	store->arena.used = 0;
	ShaderResult result;
	if (!DxbcToSpirv(dxbc, size, PipelineShaderBindings(), store->arena, result))
	{
		if (host.message != nullptr)
			host.message(result.error != nullptr ? result.error : "a shader could not be compiled");
		return false;
	}
	if (result.info.stage != stage)
	{
		if (host.message != nullptr)
			host.message("a shader is not the stage it was loaded as");
		return false;
	}
	if (!CreateShaderModule(store->device, result.words, result.wordCount, &shader->module))
		return false;
	shader->info = result.info;
	// Keep normal draws on their original module. Only shaders reading a placement can benefit.
	if (SupportsModelVariant(shader->info))
	{
		store->arena.used = 0;
		ShaderResult variant;
		if (DxbcToSpirv(dxbc, size, PipelineShaderBindings(), store->arena, variant, true))
		{
			VkShaderModule module;
			if (CreateShaderModule(store->device, variant.words, variant.wordCount, &module))
				shader->modelModule = module;
		}
	}
	return true;
}

void DestroyEngineShader(Device *device, Shader *shader)
{
	if (shader->module != VK_NULL_HANDLE)
		device->vk.DestroyShaderModule(device->handle, shader->module, nullptr);
	if (shader->modelModule != VK_NULL_HANDLE)
		device->vk.DestroyShaderModule(device->handle, shader->modelModule, nullptr);
}

bool AddVertexAttribute(VertexLayout *layout, const SignatureElement &input, const VertexElement &element)
{
	FormatInfo format;
	if (!DescribeDxgiFormat(element.dxgiFormat, &format) || format.blockSize != 1 || format.depth)
		return false;
	VkVertexInputAttributeDescription &attribute = layout->attributes[layout->attributeCount++];
	attribute.location = input.reg;
	attribute.binding = element.slot;
	attribute.format = format.format;
	attribute.offset = element.offset;
	return true;
}

}  // namespace gfx
#endif  // T6_VULKAN
