// enhanced/gfx_dx12/dx_latch.cpp: the late latch by way of the constant buffers (dx_latch.h).
#ifdef T6_D3D12
#include "enhanced/gfx_dx12/dx_latch.h"
#include "enhanced/gfx_vk/dxbc_spirv.h"

#include <string.h>

namespace gfx {
namespace {

// The matrices CameraRow names, by constant buffer and first row.
struct Place
{
	uint32_t buffer, row;
};
const Place PLACES[] = {{0, 32}, {0, 36}, {0, 44}, {1, 4}};

bool Grow(LatchLog *log)
{
	const uint32_t capacity = log->capacity != 0 ? log->capacity * 2 : 512;
	LatchEntry *const entries = static_cast<LatchEntry *>(VirtualAlloc(nullptr, capacity * sizeof(LatchEntry), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
	if (entries == nullptr)
		return false;
	if (log->entries != nullptr)
	{
		memcpy(entries, log->entries, log->count * sizeof(LatchEntry));
		VirtualFree(log->entries, 0, MEM_RELEASE);
	}
	log->entries = entries;
	log->capacity = capacity;
	return true;
}

// A row holds a column of the matrix (the shaders take dot products with rows): row j of one that ends in clip space
// gives clip j, and turned it is the rows weighed by clip[j]; a row of one that starts there is weighed itself.
void Turn(const LatchEntry &entry, const CameraLatchMatrices &turn)
{
	float out[4][4];
	for (int j = 0; j < 4; ++j)
		for (int c = 0; c < 4; ++c)
		{
			float sum = 0.0f;
			for (int k = 0; k < 4; ++k)
				sum += entry.fromClip ? turn.inverseClip[c][k] * entry.rows[j][k] : turn.clip[j][k] * entry.rows[k][c];
			out[j][c] = sum;
		}
	memcpy(entry.place, out, sizeof(out));
}

}  // namespace

bool CreateLatch(CameraLatch *latch, Resources *resources)
{
	memset(latch, 0, sizeof(*latch));
	latch->resources = resources;
	BufferDesc desc = {};
	desc.size = 64u << 10;
	desc.kind = BUFFER_DYNAMIC;
	if (!CreateBuffer(resources, &desc, &latch->zeros))
		return false;
	memset(latch->zeros.memory.mapped, 0, desc.size);
	return true;
}

void DestroyLatch(CameraLatch *latch)
{
	if (latch->resources != nullptr)
		DestroyBuffer(latch->resources, &latch->zeros);
	memset(latch, 0, sizeof(*latch));
}

void DestroyLatchLog(LatchLog *log)
{
	if (log->entries != nullptr)
		VirtualFree(log->entries, 0, MEM_RELEASE);
	*log = {};
}

void BeginLatch(CameraLatch *latch, Commands, uint32_t, uint32_t mode, const CameraLatchParams &params)
{
	latch->mode = mode;
	latch->params = params;
}

bool LogLatch(CameraLatch *latch, LatchLog *log, uint32_t buffer, const void *data, uint32_t size, void *copy)
{
	for (const Place &place : PLACES)
	{
		if (place.buffer != buffer || (place.row + 4) * 16 > size)
			continue;
		if (log->count == log->capacity && !Grow(log))
			return false;
		LatchEntry &entry = log->entries[log->count++];
		entry.place = reinterpret_cast<float *>(static_cast<unsigned char *>(copy) + place.row * 16);
		entry.fromClip = CameraRow(buffer, place.row).kind == CAMERA_ROW_FROM_CLIP;
		memcpy(entry.rows, static_cast<const unsigned char *>(data) + place.row * 16, sizeof(entry.rows));
	}
	if (!log->listed)
	{
		log->listed = true;
		latch->logs[__atomic_fetch_add(&latch->logCount, 1, __ATOMIC_ACQ_REL)] = log;
	}
	return true;
}

void FinishLatch(CameraLatch *latch, uint32_t)
{
	CameraLatchMatrices turn;
	CameraLatch_Identity(&turn);
	if (latch->mode != CAMERA_LATCH_OFF && latch->mouseNow != nullptr)
	{
		int x, y;
		latch->mouseNow(&x, &y);
		CameraLatch_Matrices(latch->params, x, y, &turn);
	}
	for (uint32_t i = 0; i < latch->logCount; ++i)
	{
		LatchLog *const log = latch->logs[i];
		for (uint32_t e = 0; e < log->count; ++e)
			Turn(log->entries[e], turn);
		log->count = 0;
		log->listed = false;
	}
	latch->logCount = 0;
	latch->mode = CAMERA_LATCH_OFF;
}

}  // namespace gfx
#endif  // T6_D3D12
