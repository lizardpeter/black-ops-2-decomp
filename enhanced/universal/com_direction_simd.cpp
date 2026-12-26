// Store MP 140460C30, Zombies 140461920, Campaign 1403F0860.
#define T6_SOURCE "universal/com_math.cpp"
#ifdef T6_STORE
#include "universal/q_shared.h"
#include <immintrin.h>

extern vec3_t bytedirs[162];

#ifdef __AVX2__
namespace {
// Two packed groups of four xyz triples. Read exactly 96 bytes, including
// on the last vector iteration. No cached copy of the engine table.
inline __m256 Block(const unsigned char *p)
{
	__m128 lo, hi;
	__builtin_memcpy(&lo, p, 16);
	__builtin_memcpy(&hi, p + 48, 16);
	return _mm256_set_m128(hi, lo);
}

inline __m256 DotEight(const vec3_t *dirs, __m256 dx, __m256 dy, __m256 dz)
{
	static_assert(sizeof(vec3_t) == 12);
	const auto *p = reinterpret_cast<const unsigned char *>(dirs);
	const __m256 a = Block(p), b = Block(p + 16), c = Block(p + 32);
	// Per half, a = x0 y0 z0 x1, b = y1 z1 x2 y2, c = z2 x3 y3 z3.
	const __m256 yz = _mm256_shuffle_ps(a, b, _MM_SHUFFLE(1, 0, 2, 1));
	const __m256 xy = _mm256_shuffle_ps(b, c, _MM_SHUFFLE(2, 1, 3, 2));
	const __m256 x = _mm256_shuffle_ps(a, xy, _MM_SHUFFLE(2, 0, 3, 0));
	const __m256 y = _mm256_shuffle_ps(yz, xy, _MM_SHUFFLE(3, 1, 2, 0));
	const __m256 z = _mm256_shuffle_ps(yz, c, _MM_SHUFFLE(3, 0, 3, 1));
	return _mm256_add_ps(_mm256_add_ps(_mm256_mul_ps(dy, y), _mm256_mul_ps(dx, x)), _mm256_mul_ps(dz, z));
}
} // namespace
#endif

unsigned char DirToByte(const vec3_t *dir)
{
	if (!dir)
		return 0;
	float bestDot = 0.0f;
	unsigned best = 0, i = 0;
#ifdef __AVX2__
	const __m256 dx = _mm256_set1_ps(dir->x), dy = _mm256_set1_ps(dir->y), dz = _mm256_set1_ps(dir->z);
	__m256 scores = _mm256_setzero_ps();
	__m256i indices = _mm256_setzero_si256();
	__m256i ids = _mm256_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7);
	for (; i < 160; i += 8)
	{
		const __m256 dots = DotEight(bytedirs + i, dx, dy, dz);
		const __m256 better = _mm256_cmp_ps(dots, scores, _CMP_GT_OQ);
		indices = _mm256_blendv_epi8(indices, ids, _mm256_castps_si256(better));
		scores = _mm256_max_ps(dots, scores);
		ids = _mm256_add_epi32(ids, _mm256_set1_epi32(8));
	}
	// Reduce scores first, then select the earliest table index among
	// equal winners. MAXPS keeps the old score for unordered inputs.
	__m128 peak = _mm_max_ps(_mm256_castps256_ps128(scores), _mm256_extractf128_ps(scores, 1));
	peak = _mm_max_ps(peak, _mm_movehl_ps(peak, peak));
	peak = _mm_max_ss(peak, _mm_shuffle_ps(peak, peak, 0x55));
	bestDot = _mm_cvtss_f32(peak);
	const __m256 match = _mm256_cmp_ps(scores, _mm256_set1_ps(bestDot), _CMP_EQ_OQ);
	const __m256i winners = _mm256_or_si256(indices, _mm256_andnot_si256(_mm256_castps_si256(match), _mm256_set1_epi32(-1)));
	__m128i low = _mm_min_epu32(_mm256_castsi256_si128(winners), _mm256_extracti128_si256(winners, 1));
	low = _mm_min_epu32(low, _mm_shuffle_epi32(low, 0x4e));
	low = _mm_min_epu32(low, _mm_shuffle_epi32(low, 0xb1));
	best = static_cast<unsigned>(_mm_cvtsi128_si32(low));
#endif
	for (; i < 162; ++i)
	{
		const vec3_t &p = bytedirs[i];
		const float dot = dir->y * p.y + dir->x * p.x + dir->z * p.z;
		if (dot > bestDot)
		{
			bestDot = dot;
			best = i;
		}
	}
	return static_cast<unsigned char>(best);
}
#endif
