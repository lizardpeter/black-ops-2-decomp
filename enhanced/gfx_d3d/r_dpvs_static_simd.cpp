// Store MP 140756090 and ZM 140753BD0. Test independent clipping planes without changing the caller's box order.
#define T6_SOURCE "gfx_d3d/r_dpvs_static.cpp"
#ifdef T6_STORE
#include "../simd_planes.h"
#include <d3d11.h>
#include "gfx_d3d/r_pipeline_state_store.h"

namespace {

inline __m128 Corner(__m128 coefficient, float lo, float hi)
{
	const __m128 negative = _mm_cmplt_ps(coefficient, _mm_setzero_ps());
#ifdef __AVX2__
	return _mm_blendv_ps(_mm_set1_ps(hi), _mm_set1_ps(lo), negative);
#else
	return _mm_or_ps(_mm_and_ps(negative, _mm_set1_ps(lo)), _mm_andnot_ps(negative, _mm_set1_ps(hi)));
#endif
}

__attribute__((target("avx2"))) inline __m256 Corner8(__m256 coefficient, float lo, float hi)
{
	return _mm256_blendv_ps(_mm256_set1_ps(hi), _mm256_set1_ps(lo),
	                       _mm256_cmp_ps(coefficient, _mm256_setzero_ps(), _CMP_LT_OQ));
}

__attribute__((target("avx2"), noinline)) int CullWide(const float *mins, const float *maxs, const DpvsPlane *planes, unsigned count)
{
	for (unsigned i = 0; i < count; i += 8)
	{
		__m256 x, y, z, d;
		LoadPlanes8([&](unsigned j) { return planes[i + j].coeffs; }, x, y, z, d);
		d = _mm256_add_ps(d, _mm256_mul_ps(x, Corner8(x, mins[0], maxs[0])));
		d = _mm256_add_ps(d, _mm256_mul_ps(y, Corner8(y, mins[1], maxs[1])));
		d = _mm256_add_ps(d, _mm256_mul_ps(z, Corner8(z, mins[2], maxs[2])));
		if (_mm256_movemask_ps(_mm256_cmp_ps(d, _mm256_setzero_ps(), _CMP_NGT_UQ)))
			return 1;
	}
	return 0;
}

} // namespace

int R_CullBoxLeaf(const float *mins, const float *maxs, const DpvsClipPlanes *clip)
{
	const unsigned count = clip->count;
	unsigned i = 0;
	// Test the remainder first so a leading reject can avoid all vector preparation.
	for (; i < (count & 3u); ++i)
	{
		const float *c = clip->planes[i].coeffs;
		const float x = c[0] < 0 ? mins[0] : maxs[0];
		const float y = c[1] < 0 ? mins[1] : maxs[1];
		const float z = c[2] < 0 ? mins[2] : maxs[2];
		if (!(c[3] + c[0] * x + c[1] * y + c[2] * z > 0.0f))
			return 1;
	}
	for (; i < count; i += 4)
	{
		// Keep the leading four-plane reject for 12–15 planes.
		if (((count - i) & 7u) == 0 && UseAVX2())
			return CullWide(mins, maxs, clip->planes + i, count - i);
		// Each record has 16 coefficient bytes and four side/padding bytes. Load only the coefficients.
		__m128 x = _mm_loadu_ps(clip->planes[i].coeffs);
		__m128 y = _mm_loadu_ps(clip->planes[i + 1].coeffs);
		__m128 z = _mm_loadu_ps(clip->planes[i + 2].coeffs);
		__m128 d = _mm_loadu_ps(clip->planes[i + 3].coeffs);
		_MM_TRANSPOSE4_PS(x, y, z, d);
		d = _mm_add_ps(d, _mm_mul_ps(x, Corner(x, mins[0], maxs[0])));
		d = _mm_add_ps(d, _mm_mul_ps(y, Corner(y, mins[1], maxs[1])));
		d = _mm_add_ps(d, _mm_mul_ps(z, Corner(z, mins[2], maxs[2])));
		// The original COMISS/JBE also rejects unordered results.
		if (_mm_movemask_ps(_mm_cmpngt_ps(d, _mm_setzero_ps())))
			return 1;
	}
	return 0;
}
#endif
