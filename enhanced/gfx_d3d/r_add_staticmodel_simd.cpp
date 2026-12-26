// P0205. Store MP 140739BA0, ZM 140737750, Campaign 1405FE040.
#define T6_SOURCE "gfx_d3d/r_add_staticmodel.cpp"
#ifdef T6_STORE
#include <immintrin.h>

namespace {
inline void ExchangeSort(unsigned short *list, float *dists, unsigned count)
{
	for (unsigned i = 0; i < count; ++i)
		for (unsigned j = i + 1; j < count; ++j)
			if (dists[j] > dists[i])
			{
				const float d = dists[i];
				const unsigned short id = list[i];
				dists[i] = dists[j];
				list[i] = list[j];
				dists[j] = d;
				list[j] = id;
			}
}

#ifdef __AVX2__
inline bool Unordered(const float *dists, unsigned count)
{
	unsigned i = 0;
	for (; count - i >= 8; i += 8)
	{
		const __m256 v = _mm256_loadu_ps(dists + i);
		if (_mm256_movemask_ps(_mm256_cmp_ps(v, v, _CMP_UNORD_Q)))
			return true;
	}
	for (; i < count; ++i)
		if (dists[i] != dists[i])
			return true;
	return false;
}
#endif
} // namespace

void R_StaticModelCameraDistSort(unsigned short *list, float *dists, unsigned count)
{
#ifdef __AVX2__
	if (count < 12 || Unordered(dists, count))
		return ExchangeSort(list, dists, count);
	// Reordering comparisons (i,j) by j then i only interchanges disjoint
	// pairs. Each new model therefore meets a descending prefix. Only the
	// FIRST member of each smaller equal-distance run is displaced.
	for (unsigned j = 1; j < count; ++j)
	{
		const float value = dists[j];
		if (value <= dists[j - 1])
			continue;
		const unsigned short id = list[j];
		const __m256 key = _mm256_set1_ps(value);
		unsigned k = j;
		while (k >= 9)
		{
			const __m256 block = _mm256_loadu_ps(dists + k - 8);
			const __m256 before = _mm256_loadu_ps(dists + k - 9);
			const __m256 ties = _mm256_cmp_ps(block, before, _CMP_EQ_OQ);
			if (_mm256_movemask_ps(_mm256_or_ps(ties, _mm256_cmp_ps(block, key, _CMP_GE_OQ))))
				break;
			const __m128i ids = _mm_loadu_si128(reinterpret_cast<const __m128i *>(list + k - 8));
			_mm256_storeu_ps(dists + k - 7, block);
			_mm_storeu_si128(reinterpret_cast<__m128i *>(list + k - 7), ids);
			k -= 8;
		}
		while (k && dists[k - 1] < value)
		{
			unsigned first = k - 1;
			while (first && dists[first - 1] == dists[first])
				--first;
			dists[k] = dists[first];
			list[k] = list[first];
			k = first;
		}
		dists[k] = value;
		list[k] = id;
	}
#else
	ExchangeSort(list, dists, count);
#endif
}
#endif
