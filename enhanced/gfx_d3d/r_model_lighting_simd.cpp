// Enhanced Store model lighting (P0069). Both renderers use the same 56-sample shell and pitches.
#define T6_SOURCE "gfx_d3d/r_model_lighting.cpp"
#if defined(T6_STORE) && !defined(T6_STORE_SP)
#include <immintrin.h>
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
	const __m128i centered = _mm_sub_epi32(codes, _mm_set1_epi32(32768));
	const __m128i packed = _mm_xor_si128(_mm_packs_epi32(centered, centered), _mm_set1_epi16(-32768));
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

__attribute__((target("avx2"))) void ConvertAVX2(const GfxDecodedLightGridColors *colors, unsigned char *out,
                                               unsigned row, unsigned delta)
{
	alignas(32) unsigned pixels[56];
	for (unsigned i = 0; i < 56; i += 8)
	{
		__m256i pair[4];
		for (unsigned j = 0; j < 4; ++j)
		{
			const __m256 v = _mm256_loadu_ps(colors->rgb[i + 2 * j]);
			const __m256 rgb = _mm256_blend_ps(v, _mm256_setzero_ps(), 0x88);
			const __m256 linear = _mm256_mul_ps(_mm256_min_ps(rgb, _mm256_set1_ps(32.0f)), _mm256_set1_ps(0.03125f));
			pair[j] = _mm256_cvttps_epi32(_mm256_mul_ps(_mm256_sqrt_ps(linear), _mm256_set1_ps(255.0f)));
		}
		const __m256i ab = _mm256_packs_epi32(pair[0], pair[1]), cd = _mm256_packs_epi32(pair[2], pair[3]);
		// Packing acts within 128-bit lanes, so undo the even/odd split.
		const __m256i rgba = _mm256_or_si256(_mm256_packus_epi16(ab, cd), _mm256_set1_epi32(-16777216));
		_mm256_store_si256(reinterpret_cast<__m256i *>(pixels + i),
		                   _mm256_permutevar8x32_epi32(rgba, _mm256_setr_epi32(0, 4, 1, 5, 2, 6, 3, 7)));
	}
	StoreShell(pixels, out, row, delta);
}

// No CRT CPU-dispatch runtime in the hybrid DLL. The OS must save both XMM and YMM state.
bool HasAVX2()
{
	unsigned a, b, c, d;
	__asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(0u), "c"(0u));
	if (a < 7)
		return false;
	__asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(1u), "c"(0u));
	if ((c & 0x18000000u) != 0x18000000u)
		return false;
	__asm__ volatile("xgetbv" : "=a"(a), "=d"(d) : "c"(0u));
	if ((a & 6u) != 6u)
		return false;
	__asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(7u), "c"(0u));
	return (b & 32u) != 0;
}

} // namespace

void R_EncodeLightingSH(const GfxLightingSH &lightingSH, GfxLightingSHQuantized *encoded)
{
	EncodeRow(lightingSH.V0, encoded->V0);
	EncodeRow(lightingSH.V1, encoded->V1);
	EncodeRow(lightingSH.V2, encoded->V2);
}

namespace {

inline bool UseAVX2()
{
	static int mode;
	int selected = __atomic_load_n(&mode, __ATOMIC_RELAXED);
	if (!selected)
	{
		selected = HasAVX2() ? 2 : 1;
		__atomic_store_n(&mode, selected, __ATOMIC_RELAXED);
	}
	return selected == 2;
}

inline __m128 DecodeFour(const unsigned short *src)
{
	const __m128i codes = _mm_loadl_epi64(reinterpret_cast<const __m128i *>(src));
	const __m128 v = _mm_cvtepi32_ps(_mm_unpacklo_epi16(codes, _mm_setzero_si128()));
	// Multiplying the reciprocal by 32 only changes its exponent. All
	// nonzero intermediates are normal. CheckDecode exhausts all 16-bit codes.
	return _mm_sub_ps(_mm_mul_ps(v, _mm_set1_ps(32.0f / 65535.0f)), _mm_set1_ps(16.0f));
}

__attribute__((target("avx2"))) void DecodeSH8(const GfxLightingSHQuantized &sh, float *x, float *y, float *z)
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

} // namespace

// MP 1407556B0, ZM 1407531F0. Shared by DX11 and the Vulkan/DX12 model batches.
void R_SetStaticModelLightingConsts(unsigned short handle, unsigned char visibility,
                                   const GfxLightingSHQuantized *sh, float *lookup, float *x, float *y, float *z)
{
	const unsigned index = static_cast<unsigned>(handle) - 1u;
	lookup[0] = static_cast<float>((index & 0x7fu) << 2) * 0.001953125f + 0.00390625f;
	lookup[1] = (static_cast<float>((index >> 5) & 0x7fffffcu) + 2.0f) * modelLightGlob.invImageHeight;
	lookup[2] = 0.5f;
	lookup[3] = static_cast<float>(visibility) * 0.003921568859368563f;
	if (UseAVX2())
		DecodeSH8(*sh, x, y, z);
	else
		DecodeSH4(*sh, x, y, z);
}

void R_ConvertModelLightingSample(const GfxDecodedLightGridColors *colors, unsigned char *out)
{
	if (UseAVX2())
		ConvertAVX2(colors, out, s_modelLightingRowPitch, s_modelLightingDepthDelta);
	else
		ConvertSSE2(colors, out, s_modelLightingRowPitch, s_modelLightingDepthDelta);
}
#endif
