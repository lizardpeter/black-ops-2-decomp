// enhanced/include/enhanced/gfx_vk/vk_pass.h: what a command context has bound, and the render passes that follow from
// it. Direct3D 11 binds targets and textures and lets the driver work out passes and layouts; Vulkan wants both
// explicit. A PassState keeps the context's bound targets (OMSetRenderTargets), shader resources (PSSetShaderResources)
// and viewport (RSSetViewports) as the engine sets them, and opens a dynamic-rendering pass only when something is
// drawn or cleared into them:
// - images are moved between layouts per mip, outside any pass: an attachment's mip to its attachment layout, a bound
//   texture's mips to shader-read (a pass open over a target that is now to be read is ended first and reopened);
// - a clear of a bound view before its pass opens becomes the pass's clear load operation; a clear of a view that is
//   not bound is a pass of its own, as ClearRenderTargetView and ClearDepthStencilView work on any view;
// - a pass is ended when the targets change, before anything that has to happen outside one, and at the end of the
//   frame.
// Bound state outlives the frame, as Direct3D's does; a pass never does. Freestanding, like the rest.
#pragma once
#ifdef T6_D3D12
#include "enhanced/gfx_dx12/dx_pass.h"  // the Direct3D 12 renderer's
#endif
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_context.h"
#include "enhanced/gfx_vk/vk_target.h"
#include "enhanced/gfx_vk/vk_pipeline.h"
#include "enhanced/gfx_vk/vk_shader.h"
#include "enhanced/gfx_vk/vk_buffer.h"
#include "enhanced/gfx_vk/vk_state.h"

namespace gfx {

enum : uint32_t { PASS_SHADER_RESOURCES = 16, PASS_LOCAL_LAYOUTS = 512 };

// A worker's (deferred context's) view of a target mip's layout. A worker records before the render thread executes
// what it recorded, and in no fixed order with other workers, so it can't move images from where they are now: it
// records from where its own commands first want each mip, and the render thread brings the mip there from wherever
// it then is just before executing the worker's commands (ExecuteCommandList), then takes the worker's last layout
// as the mip's own.
struct LocalLayout
{
	Image *owner;
	uint32_t mip;
	VkImageLayout first;    // the layout the worker's commands start it in
	VkImageLayout current;  // where they leave it
};

// D3D11_CLEAR_FLAG
enum : uint32_t { CLEAR_DEPTH = 1, CLEAR_STENCIL = 2 };

// Only the commands already emitted into this recording. Never copied by SaveBindings/RestoreBindings.
struct DrawBindings
{
	const PipelineTable *table;
	uint32_t epoch;
	PipelineDesc pipeline;
	VkViewport viewport;
	VkRect2D scissor;
	float bias, slope;
	uint32_t reference, mask;
	VkDescriptorSet set;
	// Actual set 0 values, including temporary model records. Reset with the recording.
	bool descriptorsValid;
	VkDescriptorBufferInfo buffers[PIPELINE_CONSTANT_BUFFERS], camera;
	VkDescriptorImageInfo images[PIPELINE_TEXTURES];
	uint8_t samplers[PIPELINE_SAMPLERS];
	VkBuffer vertices[PIPELINE_MAX_VERTEX_BINDINGS], index;
	VkDeviceSize offsets[PIPELINE_MAX_VERTEX_BINDINGS], strides[PIPELINE_MAX_VERTEX_BINDINGS], indexOffset;
};

struct DrawStats
{
	uint32_t attempts, pipelineLookups, samplerLookups, dynamicWrites, vertexBinds, indexBinds;
	uint32_t modelBatches, batchedModels;
	uint32_t descriptorPushes, descriptorsWritten;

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
		descriptorPushes += other.descriptorPushes;
		descriptorsWritten += other.descriptorsWritten;
	}
};

struct PassState
{
	CommandContext *context;
	uint32_t colorCount;
	TargetView *colors[CONTEXT_MAX_COLOR_TARGETS];
	TargetView *depth;
	bool open;                      // a pass over the bound targets is being recorded
	// clears waiting for the pass to open (its load operations)
	bool clearColor[CONTEXT_MAX_COLOR_TARGETS];
	VkClearColorValue colorValue[CONTEXT_MAX_COLOR_TARGETS];
	uint32_t clearDepthFlags;       // CLEAR_DEPTH | CLEAR_STENCIL
	VkClearDepthStencilValue depthValue;
	VkViewport viewport;            // as Direct3D gives it (y down); flipped when it is set on the command buffer
	Image *textures[PASS_SHADER_RESOURCES];  // the pixel shader's resources
	// what the next draw draws with (vk_draw.cpp)
	const Shader *vertexShader;
	const Shader *pixelShader;      // null: no pixel shader (depth only)
	const VertexLayout *vertexLayout;
	uint32_t stateBits0, stateBits1;
	uint32_t stencilRef, stencilWriteMask;
	const StateObject *blendState, *depthStencilState, *rasterState;  // the engine's, last bound (BindState)
	float depthBiasConstant, depthBiasSlope;  // the rasterizer state's (used when the state bits ask for an offset)
	VkRect2D scissor;
	uint8_t samplers[PIPELINE_SAMPLERS];  // indices in the renderer's immutable sampler table
	struct
	{
		EngineBuffer *buffer;       // the copy drawn from is the buffer's current one when the draw is recorded
		uint32_t offset, stride;
	} streams[PIPELINE_MAX_VERTEX_BINDINGS];
	EngineBuffer *indexBuffer;
	uint32_t indexOffset;
	struct
	{
		const void *data;           // the engine's copy (it stays where it is): uploaded again in a later recording
		uint32_t size;
		uint32_t epoch;             // the context recording the upload was made in
		VkBuffer buffer;
		VkDeviceSize offset;
	} constants[PIPELINE_CONSTANT_BUFFERS];
	// The late latch (vk_latch.h): the CameraLatchMode of the next draws' camera, CAMERA_LATCH_OFF for anything the
	// camera's latest turn doesn't apply to. `drawSource` is what the engine side works it out from: the draw's
	// GfxCmdBufSourceState, null for the render thread's own.
	uint32_t cameraMode;
	const void *drawSource;
	VkCommandBuffer boundCommands;  // the command buffer boundPipeline was bound in
	VkPipeline boundPipeline;
	DrawBindings bound;
	DrawStats stats;
	uint32_t draws;
	uint32_t skippedDraws;          // draws with no pipeline (one that can't be made), no constants or no frame
	uint32_t passes;                // passes begun (for tests and statistics)
	// a worker's (vk_context.h CONTEXT_DEFERRED): its layouts, kept until its commands are executed
	bool deferred;
	bool finished;                  // FinishCommandList called, ExecuteCommandList not yet
	uint32_t localCount;
	uint32_t localOverflow;         // mips past PASS_LOCAL_LAYOUTS (their layouts are then moved as the immediate's)
	LocalLayout local[PASS_LOCAL_LAYOUTS];
	uint32_t conflicts;             // textures that were also bound as targets: not bound (Direct3D unbinds them)
};

void InitPassState(PassState *state, CommandContext *context);

// The context's command buffer must be recording (the frame begun) for everything below that records.

// OMSetRenderTargets: up to CONTEXT_MAX_COLOR_TARGETS colour views and a depth view, any of them null. Ends the open
// pass when they change (after giving it any clears it was waiting for).
void SetTargets(PassState *state, TargetView *const *colors, uint32_t colorCount, TargetView *depth);
void SetViewport(PassState *state, float x, float y, float width, float height, float minDepth, float maxDepth);
void SetShaderResource(PassState *state, uint32_t slot, Image *image);

// ClearRenderTargetView / ClearDepthStencilView, of the whole view whatever the viewport.
void ClearColor(PassState *state, TargetView *view, const float color[4]);
void ClearDepthStencil(PassState *state, TargetView *view, uint32_t flags, float depth, uint8_t stencil);

// Before a draw: the bound textures readable and the pass open. The command buffer to draw into, or null when there is
// no frame. `formats` (may be null) receives the pass's attachment formats, which select the pipeline.
VkCommandBuffer PrepareDraw(PassState *state, PassFormats *formats);
// Ends the open pass (and records the clears it was waiting for): before a copy, a query outside a pass, the end of
// the frame.
void EndPass(PassState *state);

// What draws draw with, as the engine sets it: shaders (R_SetupPass, R_UpdateVertexDecl), the vertex declaration, the
// state bits and stencil (R_SetState, R_HW_SetDepthStencilState), the scissor rectangle, samplers by register, vertex
// streams (IASetVertexBuffers: an engine buffer, an offset into it and the stride) and the 16-bit index buffer.
void SetShaders(PassState *state, const Shader *vertexShader, const Shader *pixelShader);
void SetVertexLayout(PassState *state, const VertexLayout *layout);
void SetStateBits(PassState *state, uint32_t stateBits0, uint32_t stateBits1);
// OMSetBlendState / OMSetDepthStencilState (with its stencil reference) / RSSetState with the engine's state objects
// (vk_state.h): the state bits, stencil write mask and depth bias put together from the three last bound. A null object
// is Direct3D's default state for its part (nothing written to the bits: blending off, depth test LESS... as bits 0).
void BindState(PassState *state, const StateObject *object, uint32_t stencilRef);
// The three bound with null (R_InitCmdBufState): state bits 0, stencil reference 0, write mask 0xFF, no depth bias.
// Not Direct3D's default depth state (depth written, LESS), which the engine never draws with: it binds a material's
// states before every draw.
void ResetStates(PassState *state);
void SetStencil(PassState *state, uint32_t reference, uint32_t writeMask);
void SetDepthBias(PassState *state, float constant, float slope);
void SetScissor(PassState *state, int32_t left, int32_t top, int32_t right, int32_t bottom);
void SetSampler(PassState *state, uint32_t slot, uint8_t sampler);
void SetVertexStream(PassState *state, uint32_t stream, EngineBuffer *buffer, uint32_t offset, uint32_t stride);
void SetIndexBuffer(PassState *state, EngineBuffer *buffer, uint32_t offset);
// A constant buffer's contents for the next draws (R_DrawIndexedPrimitive's re-upload of a dirty one): copied into the
// context's ring now. `data` is the engine's own copy, which stays put: a draw in a later recording (the next frame)
// uploads it again, since the ring memory of an earlier one is reused, while Direct3D's buffer keeps its contents.
// False when the ring can't be grown (the draw is then skipped).
bool SetConstants(PassState *state, uint32_t slot, const void *data, uint32_t size);
// The same contents copied again, into the current recording's ring.
bool UploadConstants(PassState *state, uint32_t slot);
// DrawIndexed: the pass opened, the pipeline found (made if new), the bindings recorded and the draw.
void DrawIndexed(PassState *state, PipelineTable *pipelines, uint32_t indexCount, uint32_t firstIndex, int32_t baseVertex);
// A batch varies the four placement rows and, on lit surfaces, four lighting rows. The pixel shader
// sees the first record, so every row it uses must be shared by the whole batch.
bool CanInstanceModels(const PassState *state, bool lit);
bool DrawModelBatch(PassState *state, PipelineTable *pipelines, uint32_t indexCount, uint32_t firstIndex,
                    int32_t baseVertex, const Constants &records, uint32_t count, bool lit);
// Draw (non-indexed) with the topology IASetPrimitiveTopology set: the same binding as DrawIndexed, no index buffer.
void Draw(PassState *state, PipelineTable *pipelines, VkPrimitiveTopology topology, uint32_t vertexCount, uint32_t firstVertex);

// What a draw is made with, as a caller that draws with its own state reads it out of the immediate context first and
// sets it back afterwards (the OM/RS/IA/VS/PS Get and Set calls): targets, viewport, scissor, textures, samplers,
// shaders, layout, states and vertex streams.
struct PassBindings
{
	uint32_t colorCount;
	TargetView *colors[CONTEXT_MAX_COLOR_TARGETS];
	TargetView *depth;
	VkViewport viewport;
	VkRect2D scissor;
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

// The copies below are recorded outside any pass (the open one ends). A target's mips are left in the transfer layouts
// (the next pass moves them where it wants them); any other image goes back to its resting layout.
//
// CopyResource from a staging texture into an image of the same size and format (Bink's frames, the model lighting
// volume).
void CopyStagingToImage(PassState *state, StagingTexture *source, Image *destination);
// The dynamic textures' contents unmapped since the last call copied into their images (vk_texture.h); cheap when
// there are none. The renderer calls it before handing out the render thread's pass state.
void RecordDynamicUploads(PassState *state, TextureStore *textures);
// CopyResource from an image into a readback staging texture of its size and format: its first mip and layer.
void CopyImageToStaging(PassState *state, StagingTexture *destination, Image *source);
// CopyResource between two images of the same size, format family, mips and samples: every mip and layer.
void CopyImage(PassState *state, Image *destination, Image *source);
// CopySubresourceRegion(destination, 0, 0, 0, 0, source, 0, nullptr): the first mip of the source's image (a view's
// owner, as GetResource gives it) into the first mip of the destination's at its corner, as much of it as fits (Direct3D leaves a copy that does not fit undefined).
void CopyFirstMip(PassState *state, Image *destination, Image *source);
// ResolveSubresource(destination, 0, source, 0, format): a multisampled image's first mip and layer averaged into a
// single-sampled image of the same size.
void ResolveImage(PassState *state, Image *destination, Image *source);
// CopyResource or ResolveSubresource from the frame's swapchain image (the back buffer) into an image of its size: a
// blit, which also swaps the channels where the swapchain's format is BGRA and the image's RGBA. Nothing when the
// surface can't be read from. The swapchain image stays an attachment, as it is for the whole frame.
void CopyBackBuffer(PassState *state, Image *destination);
// GenerateMips on a view: each of the view's mips after its first filtered down from the one before (a linear blit,
// the 2x2 box Direct3D drivers use for even sizes).
void GenerateMips(PassState *state, Image *view);

// ID3D11DeviceContext::FinishCommandList on a worker's state: the pass ended and its commands closed. The worker's
// bound state goes back to its defaults, as FinishCommandList(FALSE) leaves a deferred context.
bool FinishCommandList(PassState *worker);
// ExecuteCommandList on the render thread's state: the worker's mips brought into the layouts its commands start
// from, its commands executed (outside any pass: a worker's passes are its own), and the mips left where they finish.
void ExecuteCommandList(PassState *immediate, PassState *worker);

// The view's image as an attachment (the swapchain image for the back buffer).
VkImageView AttachmentView(const PassState *state, const TargetView *view);

}  // namespace gfx
#endif  // T6_VULKAN
