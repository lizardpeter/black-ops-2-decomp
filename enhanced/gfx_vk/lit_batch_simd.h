#pragma once
#include "../gfx_d3d/static_lighting_simd.h"
#include "enhanced/gfx_vk/vk_model_batch.h"

namespace {

// Four shader rows. Scale eight axis elements together and transpose the
// packed 3x3 basis. Load exactly three floats from the camera reference.
__attribute__((target("avx2"))) inline void PlaceModel(unsigned char *dst, const GfxStaticModelDrawInst &m, const float *ref)
{
	__m256 axes;
	__builtin_memcpy(&axes, m.axis, sizeof(axes));
	axes = _mm256_mul_ps(axes, _mm256_set1_ps(m.scale));
	const __m128 origin = _mm_setr_ps(m.origin[0], m.origin[1], m.origin[2], 0);
	const __m128 camera = _mm_setr_ps(ref[0], ref[1], ref[2], 0);
	const __m128 t = _mm_sub_ps(origin, camera);
	const __m256 xy = _mm256_permutevar8x32_ps(axes, _mm256_setr_epi32(0, 3, 6, 0, 1, 4, 7, 0));
	const __m256 translation = _mm256_set_m128(_mm_shuffle_ps(t, t, 0x55), _mm_shuffle_ps(t, t, 0));
	const __m256 first = _mm256_blend_ps(xy, translation, 0x88);
	const __m128 z0 = _mm_shuffle_ps(_mm256_castps256_ps128(axes), _mm256_extractf128_ps(axes, 1),
	                                 _MM_SHUFFLE(1, 1, 2, 2));
	const __m128 z1 = _mm_unpacklo_ps(_mm_set_ss(m.axis[2][2] * m.scale), _mm_shuffle_ps(t, t, 0xaa));
	const __m128 z = _mm_shuffle_ps(z0, z1, _MM_SHUFFLE(1, 0, 2, 0));
	const __m256 second = _mm256_set_m128(_mm_setr_ps(0, 0, 0, 1), z);
	__builtin_memcpy(dst, &first, 32);
	__builtin_memcpy(dst + 32, &second, 32);
}

template<bool lit>
__attribute__((target("avx2"))) inline void WriteModel(unsigned char *dst, const GfxStaticModelDrawInst &inst,
                                                         const float *ref, float invHeight)
{
	PlaceModel(dst, inst, ref);
	if constexpr (lit)
	{
		float sh[4][4];
		StaticLookup(inst.lightingHandle, inst.visibility, invHeight, sh[0]);
		DecodeSH8(inst.lightingSH, sh[1], sh[2], sh[3]);
		__builtin_memcpy(dst + 64, sh, sizeof(sh));
	}
}

// Write sequentially into mapped memory. Prepare the last model in the
// engine buffer first so later draws see its state without a GPU readback.
template<bool lit>
__attribute__((target("avx2"))) inline void WriteModelBatch(unsigned char *out, unsigned char *constants,
    const GfxStaticModelDrawInst *models, const unsigned short *indices, unsigned count, const float *ref, float invHeight)
{
	static_assert(gfx::MODEL_BYTES == 192, "cb3 layout");
	constexpr unsigned changed = lit ? 128 : 64;
	// TryBatch only accepts runs of two or more.
	for (unsigned i = 0; i + 1 < count; ++i)
	{
		auto *dst = out + i * gfx::MODEL_RECORD;
		WriteModel<lit>(dst, models[indices[i]], ref, invHeight);
		__builtin_memcpy(dst + changed, constants + changed, gfx::MODEL_BYTES - changed);
	}
	WriteModel<lit>(constants, models[indices[count - 1]], ref, invHeight);
	__builtin_memcpy(out + (count - 1) * gfx::MODEL_RECORD, constants, gfx::MODEL_BYTES);
}

} // namespace
