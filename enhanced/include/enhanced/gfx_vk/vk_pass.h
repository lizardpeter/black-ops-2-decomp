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
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_context.h"
#include "enhanced/gfx_vk/vk_target.h"

namespace gfxvk {

enum : uint32_t { PASS_SHADER_RESOURCES = 16 };

// D3D11_CLEAR_FLAG
enum : uint32_t { CLEAR_DEPTH = 1, CLEAR_STENCIL = 2 };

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
	uint32_t passes;                // passes begun (for tests and statistics)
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

// The view's image as an attachment (the swapchain image for the back buffer).
VkImageView AttachmentView(const PassState *state, const TargetView *view);

}  // namespace gfxvk
#endif  // T6_VULKAN
