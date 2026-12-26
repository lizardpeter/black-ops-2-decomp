// enhanced/include/enhanced/gfx_vk/vk_pipeline.h: the pipeline layout, the engine's state bits as pipeline state, and
// the pipelines with their on-disk cache (docs/vulkan-renderer.md, "Pipelines are made when materials load").
//
// Bindings. Across every shader of the multiplayer zones (3923), vertex shaders declare cb0-cb3 and nothing else, and
// pixel shaders cb0-cb3, t0-t15 and s0-s15: 36 bindings, more than the 32 push descriptors every device guarantees.
// So set 0 is pushed and holds the constant buffers (bindings 0-3) and the textures (4-19), which change per draw;
// binding 20 is the late latch's camera block, which vertex shaders read their camera matrices through (vk_latch.h).
// Set 1 holds the samplers (0-15), whose combinations are few (56 distinct samplers), as descriptor sets made the first
// time a combination is used and kept. The shader compiler is given the same layout (PipelineShaderBindings).
//
// State. A GfxStateBits' two load words become the pipeline's rasterizer, blend and depth-stencil state exactly as
// the engine's own decoders build their D3D11 descriptions (Load_CreateStateBits 140719AB0, R_HW_CreateBlendState
// 1407665C0, R_HW_CreateDepthStencilState 1407666D0), through the same tables, with the quirks kept: stencil is on only
// when the front face asks for it, a one-sided stencil gives the back face the front's operations, and a blend whose
// tables give an invalid D3D11 value fails as CreateBlendState does, leaving the default state. Viewport, scissor,
// depth bias (the shadow maps' comes from sm_polygonOffsetBias/Scale), stencil reference and stencil write mask are
// dynamic, as the engine sets them per draw, and so are the vertex buffers' strides.
//
// Freestanding: no C++ library.
#pragma once
#ifdef T6_D3D12
#include "enhanced/gfx_dx12/dx_pipeline.h"  // the Direct3D 12 renderer's
#endif
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_context.h"
#include "enhanced/gfx_vk/vk_sampler.h"
#include "enhanced/gfx_vk/vk_latch.h"
#include "enhanced/gfx_vk/dxbc_spirv.h"

namespace gfx {

enum : uint32_t
{
	PIPELINE_CONSTANT_BUFFERS = 4,
	PIPELINE_TEXTURES = 16,
	PIPELINE_SAMPLERS = 16,
	PIPELINE_TEXTURE_BINDING = PIPELINE_CONSTANT_BUFFERS,  // t0 is binding 4 of set 0
	PIPELINE_CAMERA_BINDING = PIPELINE_TEXTURE_BINDING + PIPELINE_TEXTURES,  // the camera block of set 0
	SAMPLER_SET_CACHE = 4096,                              // sampler combinations kept (a power of two)
};

// The layout the shader compiler emits bindings for.
ShaderBindings PipelineShaderBindings();

struct SamplerSetEntry
{
	uint8_t samplers[PIPELINE_SAMPLERS];  // indices into the sampler table's unique samplers
	VkDescriptorSet set;                  // null: the entry is free
};

struct PipelineLayout
{
	Device *device;
	const SamplerTable *samplers;
	const CameraLatch *latch;       // what the camera block is bound to
	VkDescriptorSetLayout pushed;   // set 0
	VkDescriptorSetLayout sampled;  // set 1
	VkPipelineLayout handle;
	VkDescriptorPool pool;          // set 1's descriptor sets
	SamplerSetEntry entries[SAMPLER_SET_CACHE];
	uint32_t entryCount;
	volatile int lock;              // the workers look combinations up at the same time
};

bool CreatePipelineLayout(PipelineLayout *layout, Device *device, const SamplerTable *samplers, const CameraLatch *latch);
void DestroyPipelineLayout(PipelineLayout *layout);

// The set 1 holding these samplers (each one of the table's, or null for a register the pass leaves unbound),
// made the first time the combination is asked for. Null when the cache is full.
VkDescriptorSet SamplerSet(PipelineLayout *layout, const VkSampler samplers[PIPELINE_SAMPLERS]);

// The engine already knows each register's index from CreateSamplers. Zero also serves an unbound slot.
VkDescriptorSet SamplerSetByIndex(PipelineLayout *layout, const uint8_t (&key)[PIPELINE_SAMPLERS]);

// Binding one constant buffer (cb register) or texture (t register) of set 0 in a command buffer.
void PushConstantBuffer(const PipelineLayout *layout, VkCommandBuffer commands, uint32_t reg, VkBuffer buffer, VkDeviceSize offset, VkDeviceSize range);
void PushTexture(const PipelineLayout *layout, VkCommandBuffer commands, uint32_t reg, VkImageView view, VkImageLayout imageLayout);
void BindSamplerSet(const PipelineLayout *layout, VkCommandBuffer commands, VkDescriptorSet set);

// The engine's state bits decoded into Vulkan terms.
struct StateDescription
{
	VkPolygonMode polygonMode;
	VkCullModeFlags cullMode;
	uint32_t polygonOffset;      // 0 none, 1 and 2 fixed (DepthBias 256 or 512, slope 1 or 2), 3 the shadow maps'
	float depthBiasConstant;     // for 1 and 2; for 3 the draw sets it from the dvars
	float depthBiasSlope;
	bool blendCreated;           // false: the D3D11 description is invalid and the default state stands
	VkPipelineColorBlendAttachmentState blend;
	bool depthTest;
	bool depthWrite;
	VkCompareOp depthCompare;
	bool stencilTest;
	VkStencilOpState front, back;  // compare mask 0xFF; write mask and reference are dynamic
};
bool DescribeState(uint32_t stateBits0, uint32_t stateBits1, StateDescription *state);

using ShaderHandle = VkShaderModule;

enum : uint32_t { PIPELINE_MAX_VERTEX_BINDINGS = 4, PIPELINE_MAX_VERTEX_ATTRIBUTES = 16 };

// A vertex declaration: streams and their elements (the engine's MaterialVertexDeclaration, vk_shader.h). Strides
// are dynamic state, bound with the buffers (vkCmdBindVertexBuffers2); a binding's stride here is not used.
struct VertexLayout
{
	uint32_t bindingCount;
	VkVertexInputBindingDescription bindings[PIPELINE_MAX_VERTEX_BINDINGS];
	uint32_t attributeCount;
	VkVertexInputAttributeDescription attributes[PIPELINE_MAX_VERTEX_ATTRIBUTES];
	uint64_t id;  // a pooled one's (vk_shader.h, PoolId)
};

struct PipelineDesc
{
	uint64_t vertexId, pixelId, layoutId;  // what tells the shaders and the layout from later ones with the same handles; 0 for
	                                       // none, or a caller's own
	VkShaderModule vertex;
	VkShaderModule pixel;              // null for a depth-only pass
	const VertexLayout *vertexLayout;
	VkPrimitiveTopology topology;
	uint32_t stateBits0, stateBits1;   // GfxStateBits.loadBits
	PassFormats pass;                  // the targets' formats and sample count
};

struct PipelineCache
{
	Device *device;
	VkPipelineCache handle;
};

// `data`/`size`: what GetPipelineCacheData saved last time, or nothing. Data from another driver or GPU is ignored by
// the driver (the header says whose it is), never trusted.
bool CreatePipelineCache(PipelineCache *cache, Device *device, const void *data, size_t size);
void DestroyPipelineCache(PipelineCache *cache);
// The cache's contents to save: the size when `data` is null, else copies up to *size bytes.
bool GetPipelineCacheData(const PipelineCache *cache, void *data, size_t *size);

bool CreateShaderModule(Device *device, const uint32_t *words, uint32_t wordCount, VkShaderModule *module);
bool CreatePipeline(PipelineCache *cache, const PipelineLayout *layout, const PipelineDesc *desc, VkPipeline *pipeline);

// The pipelines made so far, by everything that selects one (PipelineDesc). Drawing looks them up here; the ones a
// material can use go in when its zone loads (docs/vulkan-renderer.md), and any other is made the first time it is
// drawn with. Shared by every thread that draws.
enum : uint32_t { PIPELINE_TABLE_SIZE = 32768 };  // a power of two; the multiplayer zones have about 11000 passes

struct PipelineEntry
{
	PipelineDesc desc;         // the key (vertexLayout compared by address: layouts are pooled)
	VkPipeline pipeline;       // null: free
	bool failed;               // could not be made: not tried again
};

struct PipelineTable
{
	PipelineCache *cache;
	PipelineLayout *layout;    // its sampler sets are made as draws ask for them
	volatile int lock;
	PipelineEntry entries[PIPELINE_TABLE_SIZE];
	uint32_t count;
	uint32_t failures;         // descriptions that could not be made into pipelines
};

void InitPipelineTable(PipelineTable *table, PipelineCache *cache, PipelineLayout *layout);
// Destroys every pipeline made (the GPU must be done with them).
void DestroyPipelineTable(PipelineTable *table);
// The pipeline for `desc`, made now if it is new; null when it can't be made or the table is full.
VkPipeline GetPipeline(PipelineTable *table, const PipelineDesc *desc);
// CollectReleasedPipelines's (vk_shader.h)
uint64_t HashDesc(const PipelineDesc *desc);
void DestroyTablePipeline(PipelineTable *table, PipelineEntry *entry);

}  // namespace gfx
#endif  // T6_VULKAN
