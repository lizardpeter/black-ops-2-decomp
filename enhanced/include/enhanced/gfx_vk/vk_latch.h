// enhanced/include/enhanced/gfx_vk/vk_latch.h: the late latch's buffers on the renderer's side (P0165;
// docs/late-latch.md). Every vertex shader reads its camera matrices through a block of CameraLatchMatrices
// (enhanced/camera_latch.h): the identity for whatever the camera's latest turn doesn't apply to, and the turn for the
// frame's view. The turn is worked out as late as it can be, long after the draws that read it were recorded:
// - CAMERA_LATCH_CPU: by the render thread, as it submits the frame (FinishLatch);
// - CAMERA_LATCH_GPU: by a one-invocation compute shader recorded just ahead of the view (BeginLatch), which reads the
//   mouse's totals from memory the raw input thread keeps writing after the frame was submitted.
#pragma once
#ifdef T6_D3D12
#include "enhanced/gfx_dx12/dx_latch.h"  // the Direct3D 12 renderer's
#endif
#ifdef T6_VULKAN
#include "enhanced/camera_latch.h"
#include "enhanced/gfx_vk/vk_resources.h"

namespace gfx {

struct CameraLatch
{
	Resources *resources;
	Buffer shared;      // written by the CPU: the identity, then each frame slot's parameters and its CPU-made matrices
	Buffer turned;      // each frame slot's matrices as the compute shader wrote them (device-local)
	Buffer live;        // the mouse's totals (CameraLatchLive), in memory the CPU caches: written at every mouse report
	VkDescriptorSetLayout setLayout;
	VkPipelineLayout layout;
	VkPipeline pipeline;  // null: no compute on the renderer's queue, CAMERA_LATCH_GPU isn't to be had
	// the frame being recorded
	uint32_t mode;        // CameraLatchMode
	CameraLatchParams params;
	void (*mouseNow)(int *x, int *y);  // the totals now, asked as the frame is submitted
};

bool CreateLatch(CameraLatch *latch, Resources *resources);
void DestroyLatch(CameraLatch *latch);
inline bool LatchOnGpu(const CameraLatch *latch) { return latch->pipeline != VK_NULL_HANDLE; }
inline CameraLatchLive *LatchLive(const CameraLatch *latch) { return static_cast<CameraLatchLive *>(latch->live.memory.mapped); }

// The frame's view is about to be drawn (outside any render pass): its parameters, and in GPU mode the dispatch.
void BeginLatch(CameraLatch *latch, VkCommandBuffer commands, uint32_t slot, uint32_t mode, const CameraLatchParams &params);
// Just before the frame's submission: the matrices in CPU mode, the counts to fall back on in GPU mode.
void FinishLatch(CameraLatch *latch, uint32_t slot);
// What a draw's camera block is, for CameraLatchMode `mode` (CAMERA_LATCH_OFF: the identity) in frame slot `slot`.
VkDescriptorBufferInfo LatchBinding(const CameraLatch *latch, uint32_t slot, uint32_t mode);

}  // namespace gfx
#endif  // T6_VULKAN
