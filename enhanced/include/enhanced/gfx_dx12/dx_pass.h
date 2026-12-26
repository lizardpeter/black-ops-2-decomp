// enhanced/include/enhanced/gfx_dx12/dx_pass.h: what a command context has bound, and drawing with it: vk_pass.h's
// counterpart, where each call is described.
//
// Direct3D 12 has no passes to keep open: targets are set on the list when something is drawn into them, a clear is
// recorded where it is called, and a mip changes state wherever it needs to. A worker still can't know the state its
// first use of a target's mip will find it in (LocalLayout), which the render thread sees to before the worker's lists run.
#pragma once
#ifdef T6_D3D12
#include "enhanced/gfx_dx12/dx_context.h"
#include "enhanced/gfx_dx12/dx_pipeline.h"
#include "enhanced/gfx_vk/vk_target.h"
#include "enhanced/gfx_vk/vk_shader.h"
#include "enhanced/gfx_vk/vk_buffer.h"
#include "enhanced/gfx_vk/vk_state.h"

namespace gfx {

enum : uint32_t { PASS_SHADER_RESOURCES = 16, PASS_LOCAL_LAYOUTS = 512 };

struct LocalLayout
{
	Image *owner;
	uint32_t mip;
	D3D12_RESOURCE_STATES first, current;
};

enum : uint32_t { CLEAR_DEPTH = 1, CLEAR_STENCIL = 2 };

struct Viewport
{
	float x, y, width, height, minDepth, maxDepth;
};
struct Scissor
{
	struct { int32_t x, y; } offset;
	Extent extent;
};

// What the list being recorded already has.
struct DrawBindings
{
	const PipelineTable *table;
	uint32_t epoch;                 // the context's listEpoch
	bool targets;                   // OMSetRenderTargets was given the bound ones
	PipelineDesc pipeline;
	ID3D12PipelineState *state;
	Viewport viewport;
	Scissor scissor;
	uint32_t reference;
	uint32_t topology;
	D3D12_GPU_VIRTUAL_ADDRESS constants[ROOT_TEXTURES];
	ViewHandle textures[PIPELINE_TEXTURES];
	uint8_t samplers[PIPELINE_SAMPLERS];
	D3D12_VERTEX_BUFFER_VIEW vertices[PIPELINE_MAX_VERTEX_BINDINGS];
	D3D12_GPU_VIRTUAL_ADDRESS index;
};

struct DrawStats
{
	uint32_t attempts, pipelineLookups, samplerLookups, dynamicWrites, vertexBinds, indexBinds;
	uint32_t modelBatches, batchedModels;

	void Add(const DrawStats &other)
	{
		attempts += other.attempts;
		pipelineLookups += other.pipelineLookups;
		samplerLookups += other.samplerLookups;
		dynamicWrites += other.dynamicWrites;
		vertexBinds += other.vertexBinds;
		indexBinds += other.indexBinds;
		modelBatches += other.modelBatches;
		batchedModels += other.batchedModels;
	}
};

struct PassState
{
	CommandContext *context;
	uint32_t colorCount;
	TargetView *colors[CONTEXT_MAX_COLOR_TARGETS];
	TargetView *depth;
	bool open;
	Viewport viewport;
	Image *textures[PASS_SHADER_RESOURCES];
	const Shader *vertexShader;
	const Shader *pixelShader;
	const VertexLayout *vertexLayout;
	uint32_t stateBits0, stateBits1;
	uint32_t stencilRef, stencilWriteMask;
	const StateObject *blendState, *depthStencilState, *rasterState;
	float depthBiasConstant, depthBiasSlope;
	Scissor scissor;
	uint8_t samplers[PIPELINE_SAMPLERS];
	struct
	{
		EngineBuffer *buffer;
		uint32_t offset, stride;
	} streams[PIPELINE_MAX_VERTEX_BINDINGS];
	EngineBuffer *indexBuffer;
	uint32_t indexOffset;
	struct
	{
		const void *data;
		uint32_t size;
		uint32_t epoch;
		const Buffer *buffer;
		DeviceSize offset;
		D3D12_GPU_VIRTUAL_ADDRESS latched;      // the copy whose camera may still turn, of the contents at `latchedFrom`
		D3D12_GPU_VIRTUAL_ADDRESS latchedFrom;
		uint32_t latchedEpoch;
	} constants[PIPELINE_CONSTANT_BUFFERS];
	LatchLog latchLog;
	uint32_t cameraMode;
	const void *drawSource;
	Commands boundCommands;
	DrawBindings bound;
	DrawStats stats;
	uint32_t draws;
	uint32_t skippedDraws;
	uint32_t passes;
	bool deferred;
	bool finished;
	uint32_t localCount;
	uint32_t localOverflow;
	LocalLayout local[PASS_LOCAL_LAYOUTS];
	uint32_t conflicts;
};

void InitPassState(PassState *state, CommandContext *context);

void SetTargets(PassState *state, TargetView *const *colors, uint32_t colorCount, TargetView *depth);
void SetViewport(PassState *state, float x, float y, float width, float height, float minDepth, float maxDepth);
void SetShaderResource(PassState *state, uint32_t slot, Image *image);

void ClearColor(PassState *state, TargetView *view, const float color[4]);
void ClearDepthStencil(PassState *state, TargetView *view, uint32_t flags, float depth, uint8_t stencil);

Commands PrepareDraw(PassState *state, PassFormats *formats);
void EndPass(PassState *state);

void SetShaders(PassState *state, const Shader *vertexShader, const Shader *pixelShader);
void SetVertexLayout(PassState *state, const VertexLayout *layout);
void SetStateBits(PassState *state, uint32_t stateBits0, uint32_t stateBits1);
void BindState(PassState *state, const StateObject *object, uint32_t stencilRef);
void ResetStates(PassState *state);
void SetStencil(PassState *state, uint32_t reference, uint32_t writeMask);
void SetDepthBias(PassState *state, float constant, float slope);
void SetScissor(PassState *state, int32_t left, int32_t top, int32_t right, int32_t bottom);
void SetSampler(PassState *state, uint32_t slot, uint8_t sampler);
void SetVertexStream(PassState *state, uint32_t stream, EngineBuffer *buffer, uint32_t offset, uint32_t stride);
void SetIndexBuffer(PassState *state, EngineBuffer *buffer, uint32_t offset);
bool SetConstants(PassState *state, uint32_t slot, const void *data, uint32_t size);
bool UploadConstants(PassState *state, uint32_t slot);
void DrawIndexed(PassState *state, PipelineTable *pipelines, uint32_t indexCount, uint32_t firstIndex, int32_t baseVertex);
bool CanInstanceModels(const PassState *state, bool lit);
bool DrawModelBatch(PassState *state, PipelineTable *pipelines, uint32_t indexCount, uint32_t firstIndex,
                    int32_t baseVertex, const Constants &records, uint32_t count, bool lit);
void Draw(PassState *state, PipelineTable *pipelines, DrawTopology topology, uint32_t vertexCount, uint32_t firstVertex);

struct PassBindings
{
	uint32_t colorCount;
	TargetView *colors[CONTEXT_MAX_COLOR_TARGETS];
	TargetView *depth;
	Viewport viewport;
	Scissor scissor;
	Image *textures[PASS_SHADER_RESOURCES];
	uint8_t samplers[PIPELINE_SAMPLERS];  // indices in the renderer's immutable sampler table
	const Shader *vertexShader, *pixelShader;
	const VertexLayout *vertexLayout;
	uint32_t stateBits0, stateBits1, stencilRef, stencilWriteMask;
	const StateObject *blendState, *depthStencilState, *rasterState;
	float depthBiasConstant, depthBiasSlope;
	EngineBuffer *streamBuffers[PIPELINE_MAX_VERTEX_BINDINGS];
	uint32_t streamOffsets[PIPELINE_MAX_VERTEX_BINDINGS], streamStrides[PIPELINE_MAX_VERTEX_BINDINGS];
	EngineBuffer *indexBuffer;
	uint32_t indexOffset;
};
void SaveBindings(const PassState *state, PassBindings *bindings);
void RestoreBindings(PassState *state, const PassBindings *bindings);

void CopyStagingToImage(PassState *state, StagingTexture *source, Image *destination);
void RecordDynamicUploads(PassState *state, TextureStore *textures);
void CopyImageToStaging(PassState *state, StagingTexture *destination, Image *source);
void CopyImage(PassState *state, Image *destination, Image *source);
void CopyFirstMip(PassState *state, Image *destination, Image *source);
void ResolveImage(PassState *state, Image *destination, Image *source);
void CopyBackBuffer(PassState *state, Image *destination);
void GenerateMips(PassState *state, Image *view);

bool FinishCommandList(PassState *worker);
void ExecuteCommandList(PassState *immediate, PassState *worker);

}  // namespace gfx
#endif  // T6_D3D12
