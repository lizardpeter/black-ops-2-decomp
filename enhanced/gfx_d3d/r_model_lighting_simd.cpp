// Enhanced Store model lighting (P0069). Both renderers use the same 56-sample shell and pitches.
#define T6_SOURCE "gfx_d3d/r_model_lighting.cpp"
#ifdef T6_STORE
#include "../simd_cpu.h"
#include <d3d11.h>
#include "gfx_d3d/r_pipeline_state_store.h"

extern GfxModelLightGlob modelLightGlob;
extern unsigned int s_modelLightingRowPitch;
extern unsigned int s_modelLightingDepthDelta;

namespace {

// Subtract the unsigned midpoint before SSE2's signed pack, then flip the high bit back.
inline void EncodeRow(const float *in, unsigned short *out)
{
	const __m128 low = _mm_set1_ps(-16.0f);
	const __m128 v = _mm_min_ps(_mm_max_ps(_mm_loadu_ps(in), low), _mm_set1_ps(16.0f));
	const __m128 scaled = _mm_mul_ps(_mm_sub_ps(v, low), _mm_set1_ps(2047.96875f));
	const __m128i codes = _mm_cvttps_epi32(_mm_add_ps(scaled, _mm_set1_ps(0.5f)));
#ifdef __AVX2__
	const __m128i packed = _mm_packus_epi32(codes, codes);
#else
	const __m128i centered = _mm_sub_epi32(codes, _mm_set1_epi32(32768));
	const __m128i packed = _mm_xor_si128(_mm_packs_epi32(centered, centered), _mm_set1_epi16(-32768));
#endif
	_mm_storel_epi64(reinterpret_cast<__m128i *>(out), packed);
}

// A 4x4x4 volume minus the eight interior texels. Store writes each interior pair as a zero qword.
// The input has no holes. The delta is from the last row of one slice to the first row of the next.
inline void StoreShell(const unsigned *pixels, unsigned char *out, unsigned row, unsigned delta)
{
	for (unsigned z = 0; z < 4; ++z)
	{
		for (unsigned y = 0; y < 4; ++y)
		{
			if ((z == 1 || z == 2) && (y == 1 || y == 2))
			{
				__builtin_memcpy(out, pixels, 4);
				__builtin_memset(out + 4, 0, 8);
				__builtin_memcpy(out + 12, pixels + 1, 4);
				pixels += 2;
			}
			else
			{
				__builtin_memcpy(out, pixels, 16);
				pixels += 4;
			}
			if (y != 3)
				out += row;
		}
		if (z != 3)
			out += delta;
	}
}

// Store uses minss(value, 32), sqrtss, multiply, truncate, low byte. Ignore the fourth float entirely.
inline __m128i Sample(const float *src)
{
	const __m128 rgb = _mm_and_ps(_mm_loadu_ps(src), _mm_castsi128_ps(_mm_set_epi32(0, -1, -1, -1)));
	const __m128 linear = _mm_mul_ps(_mm_min_ps(rgb, _mm_set1_ps(32.0f)), _mm_set1_ps(0.03125f));
	return _mm_cvttps_epi32(_mm_mul_ps(_mm_sqrt_ps(linear), _mm_set1_ps(255.0f)));
}

void ConvertSSE2(const GfxDecodedLightGridColors *colors, unsigned char *out, unsigned row, unsigned delta)
{
	alignas(16) unsigned pixels[56];
	for (unsigned i = 0; i < 56; i += 4)
	{
		const __m128i ab = _mm_packs_epi32(Sample(colors->rgb[i]), Sample(colors->rgb[i + 1]));
		const __m128i cd = _mm_packs_epi32(Sample(colors->rgb[i + 2]), Sample(colors->rgb[i + 3]));
		const __m128i rgba = _mm_or_si128(_mm_packus_epi16(ab, cd), _mm_set1_epi32(-16777216));
		_mm_store_si128(reinterpret_cast<__m128i *>(pixels + i), rgba);
	}
	StoreShell(pixels, out, row, delta);
}

__attribute__((target("avx2"))) inline __m256i SamplePair(const float *src)
{
	const __m256 rgb = _mm256_blend_ps(_mm256_loadu_ps(src), _mm256_setzero_ps(), 0x88);
	const __m256 linear = _mm256_mul_ps(_mm256_min_ps(rgb, _mm256_set1_ps(32.0f)), _mm256_set1_ps(0.03125f));
	return _mm256_cvttps_epi32(_mm256_mul_ps(_mm256_sqrt_ps(linear), _mm256_set1_ps(255.0f)));
}

__attribute__((target("avx2"))) inline __m256i PackEight(const GfxDecodedLightGridColors *colors, unsigned i)
{
	const __m256i ab = _mm256_packs_epi32(SamplePair(colors->rgb[i]), SamplePair(colors->rgb[i + 2]));
	const __m256i cd = _mm256_packs_epi32(SamplePair(colors->rgb[i + 4]), SamplePair(colors->rgb[i + 6]));
	// Packing acts within 128-bit lanes, so undo the even/odd split.
	const __m256i rgba = _mm256_or_si256(_mm256_packus_epi16(ab, cd), _mm256_set1_epi32(-16777216));
	return _mm256_permutevar8x32_epi32(rgba, _mm256_setr_epi32(0, 4, 1, 5, 2, 6, 3, 7));
}

inline void FullRow(unsigned char *dst, __m128i row)
{
	_mm_storeu_si128(reinterpret_cast<__m128i *>(dst), row);
}

// Each middle row has just the two outside pixels. Expand four inputs to
// two rows, with the interior texels cleared before writing mapped memory.
__attribute__((target("avx2"))) inline void MiddleRows(unsigned char *dst, unsigned pitch, __m128i edges)
{
	FullRow(dst, _mm_shuffle_epi8(edges, _mm_setr_epi32(0x03020100, -1, -1, 0x07060504)));
	FullRow(dst + pitch, _mm_shuffle_epi8(edges, _mm_setr_epi32(0x0b0a0908, -1, -1, 0x0f0e0d0c)));
}

__attribute__((target("avx2"))) void ConvertAVX2(const GfxDecodedLightGridColors *colors, unsigned char *out,
                                               unsigned row, unsigned delta)
{
	// The shell has 16, 12, 12 and 16 samples per slice. The fourth
	// group of eight spans the two middle slices. Write each row once.
	auto *b = out + 3 * row + delta;
	auto *c = b + 3 * row + delta;
	auto *d = c + 3 * row + delta;
	const __m256i a0 = PackEight(colors, 0);
	FullRow(out, _mm256_castsi256_si128(a0));
	FullRow(out + row, _mm256_extracti128_si256(a0, 1));
	const __m256i a1 = PackEight(colors, 8);
	FullRow(out + 2 * row, _mm256_castsi256_si128(a1));
	FullRow(out + 3 * row, _mm256_extracti128_si256(a1, 1));
	const __m256i b0 = PackEight(colors, 16);
	FullRow(b, _mm256_castsi256_si128(b0));
	MiddleRows(b + row, row, _mm256_extracti128_si256(b0, 1));
	const __m256i bc = PackEight(colors, 24);
	FullRow(b + 3 * row, _mm256_castsi256_si128(bc));
	FullRow(c, _mm256_extracti128_si256(bc, 1));
	const __m256i c1 = PackEight(colors, 32);
	MiddleRows(c + row, row, _mm256_castsi256_si128(c1));
	FullRow(c + 3 * row, _mm256_extracti128_si256(c1, 1));
	const __m256i d0 = PackEight(colors, 40);
	FullRow(d, _mm256_castsi256_si128(d0));
	FullRow(d + row, _mm256_extracti128_si256(d0, 1));
	const __m256i d1 = PackEight(colors, 48);
	FullRow(d + 2 * row, _mm256_castsi256_si128(d1));
	FullRow(d + 3 * row, _mm256_extracti128_si256(d1, 1));
}

} // namespace

void R_EncodeLightingSH(const GfxLightingSH &lightingSH, GfxLightingSHQuantized *encoded)
{
#ifdef __AVX2__
	static_assert(offsetof(GfxLightingSH, V1) == 16 && offsetof(GfxLightingSHQuantized, V1) == 8);
	__m256 rows;
	__builtin_memcpy(&rows, &lightingSH, sizeof(rows));
	const __m256 low = _mm256_set1_ps(-16.0f);
	const __m256 v = _mm256_min_ps(_mm256_max_ps(rows, low), _mm256_set1_ps(16.0f));
	const __m256 scaled = _mm256_mul_ps(_mm256_sub_ps(v, low), _mm256_set1_ps(2047.96875f));
	const __m256i codes = _mm256_cvttps_epi32(_mm256_add_ps(scaled, _mm256_set1_ps(0.5f)));
	const __m128i packed = _mm_packus_epi32(_mm256_castsi256_si128(codes), _mm256_extracti128_si256(codes, 1));
	__builtin_memcpy(encoded, &packed, sizeof(packed));
#else
	EncodeRow(lightingSH.V0, encoded->V0);
	EncodeRow(lightingSH.V1, encoded->V1);
#endif
	EncodeRow(lightingSH.V2, encoded->V2);
}

#include "static_lighting_simd.h"

// Single models use the short SSE2 path without per-model feature checks.
void R_SetStaticModelLightingConsts(unsigned short handle, unsigned char visibility,
                                   const GfxLightingSHQuantized *sh, float *lookup, float *x, float *y, float *z)
{
	StaticLookup(handle, visibility, modelLightGlob.invImageHeight, lookup);
	DecodeSH4(*sh, x, y, z);
}

void R_ConvertModelLightingSample(const GfxDecodedLightGridColors *colors, unsigned char *out)
{
	if constexpr (UseAVX2())
		ConvertAVX2(colors, out, s_modelLightingRowPitch, s_modelLightingDepthDelta);
	else
		ConvertSSE2(colors, out, s_modelLightingRowPitch, s_modelLightingDepthDelta);
}
#endif
