// Store MP 140571CB0, Zombies 140573010, Campaign 1404FBBC0.
#define T6_SOURCE "sound/snd_utils.cpp"
#ifdef T6_STORE
#include "sound/snd_mix_store.h"
#include <immintrin.h>

// Test export only. The runtime has no verified entry span for the Store
// leaf. Keep the original in use until runtime_link can verify all targets.
float Enhanced_TestDistanceCurve(const SndCurve *curve, float dist, float minDist, float maxDist)
{
	// B0775. Preserve division even for a zero-width range, including its
	// unordered result at exactly the minimum distance.
	float x = (dist - minDist) / (maxDist - minDist);
	if (x >= 1.0f)
		x = 1.0f;
	else if (!(x > 0.0f))
		x = 0.0f;
	const vec2_t *points = curve->points;
	if (!(x > points[0].x))
		return points[0].y;
	if (x >= points[7].x)
		return points[7].y;
	unsigned i = 1;
	if (x > points[1].x)
	{
#ifdef __AVX2__
		// The two interleaved xy blocks shuffle within 128-bit halves.
		// Restore point order before choosing the first matching upper bound.
		__m256 first, second;
		__builtin_memcpy(&first, points, sizeof(first));
		__builtin_memcpy(&second, points + 4, sizeof(second));
		const __m256 pairs = _mm256_shuffle_ps(first, second, 0x88);
		const __m256 limits = _mm256_castsi256_ps(_mm256_permute4x64_epi64(_mm256_castps_si256(pairs), 0xd8));
		const unsigned mask = _mm256_movemask_ps(_mm256_cmp_ps(_mm256_set1_ps(x), limits, _CMP_NGT_UQ));
		// Point 0 was strictly lower and point 7 matched or was unordered.
		// Every point before the first set bit is strictly below x.
		i = __builtin_ctz(mask);
#else
		i = 2;
		while (i < 7 && x > points[i].x)
			++i;
#endif
	}
	const vec2_t &a = points[i - 1], &b = points[i];
	const float t = (x - a.x) / (b.x - a.x);
	return (1.0f - t) * a.y + t * b.y;
}
#endif
