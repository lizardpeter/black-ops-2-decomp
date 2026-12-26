// Store MP 1404614B0, Zombies 1404621A0, Campaign 1403F10E0.
#define T6_SOURCE "universal/com_math.cpp"
#ifdef T6_STORE
#include "universal/q_shared.h"
#include <immintrin.h>

int BoxInPlanes(const vec4_t *planes, unsigned, const vec3_t &mins, const vec3_t &maxs)
{
	// B0504. Store assumes six planes. Keep its early exit and strict
	// negative test, including for degenerate boxes and unordered values.
#ifdef __AVX2__
	const __m256 x = _mm256_blend_ps(_mm256_set1_ps(mins.x), _mm256_set1_ps(maxs.x), 0xf0);
	const __m256 y = _mm256_blend_ps(_mm256_set1_ps(mins.y), _mm256_set1_ps(maxs.y), 0xcc);
	const __m256 z = _mm256_blend_ps(_mm256_set1_ps(mins.z), _mm256_set1_ps(maxs.z), 0xaa);
	for (unsigned i = 0; i < 6; ++i)
	{
		const vec4_t &p = planes[i];
		const __m256 xy = _mm256_add_ps(_mm256_mul_ps(_mm256_set1_ps(p.x), x), _mm256_mul_ps(_mm256_set1_ps(p.y), y));
		const __m256 xyz = _mm256_add_ps(xy, _mm256_mul_ps(_mm256_set1_ps(p.z), z));
		const __m256 d = _mm256_add_ps(xyz, _mm256_set1_ps(p.w));
		if (!_mm256_movemask_ps(_mm256_cmp_ps(d, _mm256_setzero_ps(), _CMP_LT_OQ)))
			return 0;
	}
#else
	for (unsigned i = 0; i < 6; ++i)
	{
		const vec4_t &p = planes[i];
		bool inside = false;
		for (unsigned corner = 0; corner < 8; ++corner)
		{
			const float x = corner & 4 ? maxs.x : mins.x;
			const float y = corner & 2 ? maxs.y : mins.y;
			const float z = corner & 1 ? maxs.z : mins.z;
			if (p.x * x + p.y * y + p.z * z + p.w < 0.0f)
				inside = true;
		}
		if (!inside)
			return 0;
	}
#endif
	return 1;
}

// MP 1404616B0, Zombies 1404623A0, Campaign 1403F12E0.
int SphereInPlanes(const vec4_t *planes, unsigned count, const vec3_t &center, float radius)
{
	// Preserve early rejection on the first two planes. For a short count
	// keep the original one-at-a-time access pattern and six-plane contract.
	const unsigned leading = count < 6 ? 6 : 2;
	for (unsigned i = 0; i < leading; ++i)
	{
		const vec4_t &p = planes[i];
		if ((center.y * p.y + center.x * p.x + center.z * p.z + p.w) - radius > 0.0f)
			return 0;
	}
	if (leading == 6)
		return 1;
	__m128 x = _mm_loadu_ps(planes[2].v), y = _mm_loadu_ps(planes[3].v);
	__m128 z = _mm_loadu_ps(planes[4].v), d = _mm_loadu_ps(planes[5].v);
	_MM_TRANSPOSE4_PS(x, y, z, d);
	const __m128 xy = _mm_add_ps(_mm_mul_ps(_mm_set1_ps(center.y), y), _mm_mul_ps(_mm_set1_ps(center.x), x));
	const __m128 xyz = _mm_add_ps(xy, _mm_mul_ps(_mm_set1_ps(center.z), z));
	const __m128 dist = _mm_sub_ps(_mm_add_ps(xyz, d), _mm_set1_ps(radius));
	return !_mm_movemask_ps(_mm_cmpgt_ps(dist, _mm_setzero_ps()));
}
#endif
