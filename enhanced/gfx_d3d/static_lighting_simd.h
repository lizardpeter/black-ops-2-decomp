#pragma once
#include "../simd_cpu.h"

namespace {

inline __m128 DecodeFour(const unsigned short *src)
{
	const __m128i codes = _mm_loadl_epi64(reinterpret_cast<const __m128i *>(src));
	const __m128 v = _mm_cvtepi32_ps(_mm_unpacklo_epi16(codes, _mm_setzero_si128()));
	// Multiplying the reciprocal by 32 only changes its exponent. All
	// nonzero intermediates are normal. CheckDecode exhausts all 16-bit codes.
	return _mm_sub_ps(_mm_mul_ps(v, _mm_set1_ps(32.0f / 65535.0f)), _mm_set1_ps(16.0f));
}

__attribute__((target("avx2"))) inline void DecodeSH8(const GfxLightingSHQuantized &sh, float *x, float *y, float *z)
{
	// Only the inputs are contiguous. The game can pass three separate output rows.
	static_assert(offsetof(GfxLightingSHQuantized, V1) == 8, "SH row stride");
	__m128i codes;
	__builtin_memcpy(&codes, &sh, sizeof(codes));
	const __m256 v = _mm256_cvtepi32_ps(_mm256_cvtepu16_epi32(codes));
	const __m256 result = _mm256_sub_ps(_mm256_mul_ps(v, _mm256_set1_ps(32.0f / 65535.0f)), _mm256_set1_ps(16.0f));
	_mm_storeu_ps(x, _mm256_castps256_ps128(result));
	_mm_storeu_ps(y, _mm256_extractf128_ps(result, 1));
	_mm_storeu_ps(z, DecodeFour(sh.V2));
}

inline void DecodeSH4(const GfxLightingSHQuantized &sh, float *x, float *y, float *z)
{
	_mm_storeu_ps(x, DecodeFour(sh.V0));
	_mm_storeu_ps(y, DecodeFour(sh.V1));
	_mm_storeu_ps(z, DecodeFour(sh.V2));
}

inline void StaticLookup(unsigned short handle, unsigned char visibility, float invHeight, float *lookup)
{
	const unsigned index = static_cast<unsigned>(handle) - 1u;
	lookup[0] = static_cast<float>((index & 0x7fu) << 2) * 0.001953125f + 0.00390625f;
	lookup[1] = (static_cast<float>((index >> 5) & 0x7fffffcu) + 2.0f) * invHeight;
	lookup[2] = 0.5f;
	lookup[3] = static_cast<float>(visibility) * 0.003921568859368563f;
}

} // namespace
