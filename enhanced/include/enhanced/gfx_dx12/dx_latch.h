// enhanced/include/enhanced/gfx_dx12/dx_latch.h: the late latch in Direct3D 12 (P0165; docs/late-latch.md).
//
// The Vulkan renderer turns the camera in the vertex shaders, whose code it makes itself. Here the shaders are the
// game's own, so what they read is turned instead: the camera's matrices are in fixed places of two constant buffers
// (CameraRow, dxbc_spirv.h), and a draw whose camera may still turn gives its vertex shader copies of those two. The
// copies' matrices are written as the frame is submitted, turned by the mouse's newest movement (CAMERA_LATCH_CPU). There
// is no GPU mode: LatchOnGpu says so and the game's setting falls back to this one.
#pragma once
#ifdef T6_D3D12
#include "enhanced/camera_latch.h"
#include "enhanced/gfx_dx12/dx_resources.h"

namespace gfx {

enum : uint32_t { LATCH_LOGS = 4 * 33 + 1 };

// A copied matrix waiting for the turn.
struct LatchEntry
{
	float *place;       // its four rows in constant memory
	bool fromClip;      // it starts from clip space (inverseViewProjectionMatrix); otherwise it ends there
	float rows[4][4];   // as the frame has them
};

// One context's, written by the thread that records it.
struct LatchLog
{
	LatchEntry *entries;
	uint32_t count, capacity;
	bool listed;
};

struct CameraLatch
{
	Resources *resources;
	uint32_t mode;
	CameraLatchParams params;
	void (*mouseNow)(int *x, int *y);
	CameraLatchLive live;
	Buffer zeros;                 // a constant buffer of zeros, for a draw that gives none
	LatchLog *logs[LATCH_LOGS];   // the ones with entries in the frame being recorded
	volatile uint32_t logCount;
};

bool CreateLatch(CameraLatch *latch, Resources *resources);
void DestroyLatch(CameraLatch *latch);
inline bool LatchOnGpu(const CameraLatch *) { return false; }
inline CameraLatchLive *LatchLive(const CameraLatch *latch) { return const_cast<CameraLatchLive *>(&latch->live); }
void BeginLatch(CameraLatch *latch, Commands commands, uint32_t slot, uint32_t mode, const CameraLatchParams &params);
void FinishLatch(CameraLatch *latch, uint32_t slot);
// The matrices of constant buffer `buffer` (`size` bytes of it, copied to `copy` from `data`) join the log.
bool LogLatch(CameraLatch *latch, LatchLog *log, uint32_t buffer, const void *data, uint32_t size, void *copy);
void DestroyLatchLog(LatchLog *log);

}  // namespace gfx
#endif  // T6_D3D12
