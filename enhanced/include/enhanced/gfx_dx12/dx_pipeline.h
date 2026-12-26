// enhanced/include/enhanced/gfx_dx12/dx_pipeline.h: samplers, the root signature, the engine's state bits as pipeline
// state, shaders, and the pipelines (vk_sampler.h's and vk_pipeline.h's counterparts).
//
// The root signature. Constant buffers are root views: b0 and b1 one for each stage (the late latch gives the vertex
// shader its own, dx_latch.h), b2 and b3 for both. Each texture and each sampler register is a table of one
// descriptor, pointed straight at the texture's own, so a draw sets only the registers that changed and copies
// nothing. 44 of the 64 words there are.
//
// Direct3D 12 has depth bias and the stencil write mask in the pipeline, so they are in its description here.
#pragma once
#ifdef T6_D3D12
#include "enhanced/gfx_dx12/dx_context.h"
#include "enhanced/gfx_dx12/dx_latch.h"
#include "enhanced/gfx_vk/dxbc_spirv.h"
#include "enhanced/gfx_vk/state_tables.h"

namespace gfx {

enum : uint32_t { SAMPLER_QUALITIES = 3, SAMPLER_STATES = 256, SAMPLER_MAX_UNIQUE = 64 };

struct SamplerTable
{
	Device *device;
	uint8_t byState[SAMPLER_QUALITIES][SAMPLER_STATES];
	ViewHandle unique[SAMPLER_MAX_UNIQUE];
	D3D12_SAMPLER_DESC uniqueInfo[SAMPLER_MAX_UNIQUE];
	uint32_t uniqueCount;
};
void DescribeSampler(uint32_t quality, uint32_t samplerState, D3D12_SAMPLER_DESC *info);
bool CreateSamplers(SamplerTable *table, Device *device);
void DestroySamplers(SamplerTable *table);
inline uint8_t GetSamplerIndex(const SamplerTable *table, uint32_t quality, uint32_t samplerState)
{
	return table->byState[quality < SAMPLER_QUALITIES ? quality : SAMPLER_QUALITIES - 1][samplerState & 0xFF];
}

enum : uint32_t { PIPELINE_CONSTANT_BUFFERS = 4, PIPELINE_TEXTURES = 16, PIPELINE_SAMPLERS = 16 };
enum : uint32_t { PIPELINE_MAX_VERTEX_BINDINGS = 4, PIPELINE_MAX_VERTEX_ATTRIBUTES = 16 };

// The root signature's parameters.
enum RootParameter : uint32_t
{
	ROOT_VERTEX_CONSTANTS = 0,   // b0, b1 of the vertex shader
	ROOT_PIXEL_CONSTANTS = 2,    // b0, b1 of the pixel shader
	ROOT_CONSTANTS = 4,          // b2, b3 of both
	ROOT_MODEL = ROOT_CONSTANTS + 1,  // b3: the model drawn
	ROOT_TEXTURES = 6,           // t0-t15
	ROOT_SAMPLERS = ROOT_TEXTURES + PIPELINE_TEXTURES,
	ROOT_PARAMETERS = ROOT_SAMPLERS + PIPELINE_SAMPLERS,
};

// What GenerateMips draws with (dx_pass.cpp). A view it makes is not made again until frames that read it are done.
enum : uint32_t { MIP_VIEWS = 16 * (FRAME_SLOTS + 1), MIP_PIPELINES = 8 };
struct MipMaker
{
	ViewHandle views[MIP_VIEWS], target, sampler;
	uint32_t next;
	struct { DXGI_FORMAT format; ID3D12PipelineState *pipeline; } pipelines[MIP_PIPELINES];
};

struct PipelineLayout
{
	Device *device;
	const SamplerTable *samplers;
	CameraLatch *latch;
	ID3D12RootSignature *handle;
	MipMaker mips;
	ViewHandle empty[7];         // by ShaderTextureDim: a texture that reads as zeros, for a register with none bound
};
bool CreatePipelineLayout(PipelineLayout *layout, Device *device, const SamplerTable *samplers, CameraLatch *latch);
void DestroyPipelineLayout(PipelineLayout *layout);

// A shader's bytecode, kept: a pipeline is made from it when something is first drawn with it.
struct ShaderCode
{
	size_t size;
	uint8_t code[8];
};
using ShaderHandle = ShaderCode *;

struct VertexAttribute
{
	char name[24];
	uint32_t index;
	DXGI_FORMAT format;
	uint32_t slot, offset;
};
struct VertexBinding
{
	uint32_t binding;
};
struct VertexLayout
{
	uint32_t bindingCount;
	VertexBinding bindings[PIPELINE_MAX_VERTEX_BINDINGS];
	uint32_t attributeCount;
	VertexAttribute attributes[PIPELINE_MAX_VERTEX_ATTRIBUTES];
	uint64_t id;       // a pooled one's (vk_shader.h, PoolId)
};

// The engine's state bits in Direct3D's terms, by the tables of the engine's own decoders.
void DescribeState(uint32_t stateBits0, uint32_t stateBits1, uint8_t stencilWriteMask, D3D12_BLEND_DESC *blend,
                   D3D12_RASTERIZER_DESC *raster, D3D12_DEPTH_STENCIL_DESC *depth);

struct PipelineDesc
{
	uint64_t vertexId, pixelId, layoutId;  // Shader::id and VertexLayout::id; 0 for none
	uint32_t topology;                 // D3D12_PRIMITIVE_TOPOLOGY_TYPE
	uint32_t stateBits0, stateBits1;
	uint32_t stencilWriteMask;
	int32_t depthBias;
	float depthBiasSlope;
	PassFormats pass;
};

struct PipelineCache
{
	Device *device;
};
bool CreatePipelineCache(PipelineCache *cache, Device *device, const void *data, size_t size);
void DestroyPipelineCache(PipelineCache *cache);
bool GetPipelineCacheData(const PipelineCache *cache, void *data, size_t *size);

enum : uint32_t { PIPELINE_TABLE_SIZE = 32768 };
struct PipelineEntry
{
	PipelineDesc desc;
	ID3D12PipelineState *pipeline;
	bool failed;
};
struct PipelineTable
{
	PipelineCache *cache;
	PipelineLayout *layout;
	volatile int lock;
	PipelineEntry entries[PIPELINE_TABLE_SIZE];
	uint32_t count;
	uint32_t failures;
};
void InitPipelineTable(PipelineTable *table, PipelineCache *cache, PipelineLayout *layout);
void DestroyPipelineTable(PipelineTable *table);
// The pipeline for `desc`, made from the shaders and layout it names if it is new; null when it can't be made.
ID3D12PipelineState *GetPipeline(PipelineTable *table, const PipelineDesc *desc, const ShaderCode *vertex, const ShaderCode *pixel, const VertexLayout *layout);

// CollectReleasedPipelines's (vk_shader.h)
uint64_t HashDesc(const PipelineDesc *desc);
void DestroyTablePipeline(PipelineTable *table, PipelineEntry *entry);

}  // namespace gfx
#endif  // T6_D3D12
