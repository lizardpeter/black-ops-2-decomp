#pragma once
#include "../gfx_d3d/static_lighting_simd.h"
#include "enhanced/gfx_vk/vk_model_batch.h"

namespace {

// One dispatch per lit run. Write directly to the mapped ring, preserving
// the last four constant rows and the API-specific record padding.
__attribute__((target("avx2"))) inline void WriteLitBatch(unsigned char *out, unsigned char *constants,
    const GfxStaticModelDrawInst *models, const unsigned short *indices, unsigned count, const float *ref, float invHeight)
{
	static_assert(gfx::MODEL_BYTES == 192, "cb3 layout");
	for (unsigned i = 0; i < count; ++i)
	{
		const auto &inst = models[indices[i]];
		auto *dst = out + i * gfx::MODEL_RECORD;
		gfx::ModelPlacement(dst, inst, ref);
		float sh[4][4];
		StaticLookup(inst.lightingHandle, inst.visibility, invHeight, sh[0]);
		DecodeSH8(inst.lightingSH, sh[1], sh[2], sh[3]);
		__builtin_memcpy(dst + 64, sh, sizeof(sh));
		__builtin_memcpy(dst + 128, constants + 128, 64);
		// Never read back write-combined GPU memory.
		if (i + 1 == count)
		{
			gfx::ModelPlacement(constants, inst, ref);
			__builtin_memcpy(constants + 64, sh, sizeof(sh));
		}
	}
}

} // namespace
