// P0205. Store MP 14073DFE0, ZM 14073BB10, Campaign 1405E0950.
#define T6_SOURCE "gfx_d3d/r_drawsurf.cpp"
#ifdef T6_STORE
#include <immintrin.h>

namespace {
using Key = unsigned long long;

#ifdef __AVX2__
// Bias unsigned keys for signed AVX2 comparisons. Each network stage
// compares two pairs and places the larger keys in the selected lanes.
template<int order, int high>
inline __m256i Stage(__m256i v)
{
	const __m256i peer = _mm256_permute4x64_epi64(v, order);
	const __m256i gt = _mm256_cmpgt_epi64(v, peer);
	const __m256i mask = _mm256_blend_epi32(gt, _mm256_xor_si256(gt, _mm256_set1_epi32(-1)), high);
	return _mm256_blendv_epi8(v, peer, mask);
}

inline __m256i SortFour(__m256i v)
{
	v = Stage<0xb1, 0xcc>(v); // (0,1) (2,3)
	v = Stage<0x4e, 0xf0>(v); // (0,2) (1,3)
	return Stage<0xd8, 0x30>(v); // (1,2)
}

inline void SortEight(Key *data)
{
	const __m256i sign = _mm256_set1_epi64x(-9223372036854775807LL - 1);
	auto *p = reinterpret_cast<__m256i *>(data);
	const __m256i a = SortFour(_mm256_xor_si256(_mm256_loadu_si256(p), sign));
	const __m256i b = SortFour(_mm256_xor_si256(_mm256_loadu_si256(p + 1), sign));
	// Reverse the second ascending run to form a bitonic sequence.
	const __m256i other = _mm256_permute4x64_epi64(b, 0x1b);
	const __m256i mask = _mm256_cmpgt_epi64(a, other);
	const __m256i low = _mm256_blendv_epi8(a, other, mask);
	const __m256i high = _mm256_blendv_epi8(other, a, mask);
	const __m256i first = Stage<0xb1, 0xcc>(Stage<0x4e, 0xf0>(low));
	const __m256i last = Stage<0xb1, 0xcc>(Stage<0x4e, 0xf0>(high));
	_mm256_storeu_si256(p, _mm256_xor_si256(first, sign));
	_mm256_storeu_si256(p + 1, _mm256_xor_si256(last, sign));
}

inline bool Ordered(const Key *data, int n)
{
	const __m256i sign = _mm256_set1_epi64x(-9223372036854775807LL - 1);
	int i = 0;
	for (; i < n - 4; i += 4)
	{
		const __m256i a = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(data + i));
		const __m256i b = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(data + i + 1));
		const __m256i gt = _mm256_cmpgt_epi64(_mm256_xor_si256(a, sign), _mm256_xor_si256(b, sign));
		if (_mm256_movemask_epi8(gt))
			return false;
	}
	for (; i < n - 1; ++i)
		if (data[i] > data[i + 1])
			return false;
	return true;
}
#endif

inline void Small(Key *data, int n)
{
	int i = 1;
#ifdef __AVX2__
	if (n >= 8)
	{
		SortEight(data);
		i = 8;
	}
	else if (n >= 4)
	{
		const __m256i sign = _mm256_set1_epi64x(-9223372036854775807LL - 1);
		const __m256i v = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(data));
		const __m256i sorted = SortFour(_mm256_xor_si256(v, sign));
		_mm256_storeu_si256(reinterpret_cast<__m256i *>(data), _mm256_xor_si256(sorted, sign));
		i = 4;
	}
#endif
	for (; i < n; ++i)
	{
		const Key value = data[i];
		int j = i;
		while (j && data[j - 1] > value)
		{
			data[j] = data[j - 1];
			--j;
		}
		data[j] = value;
	}
}

inline void SwapKeys(Key &a, Key &b)
{
	const Key tmp = a;
	a = b;
	b = tmp;
}

void SortRange(Key *data, int n)
{
	// Recurse only into the smaller half to bound stack depth.
	while (n > 14)
	{
		Key &a = data[0], &b = data[n / 2], &c = data[n - 1];
		if (a > b)
			SwapKeys(a, b);
		if (b > c)
			SwapKeys(b, c);
		if (a > b)
			SwapKeys(a, b);
		const Key pivot = b;
		int left = 1, right = n - 2;
		for (;;)
		{
			while (data[left] < pivot)
				++left;
			while (data[right] > pivot)
				--right;
			if (left >= right)
				break;
			SwapKeys(data[left++], data[right--]);
		}
		if (left < n - left)
		{
			SortRange(data, left);
			data += left;
			n -= left;
		}
		else
		{
			SortRange(data + left, n - left);
			n = left;
		}
	}
	Small(data, n);
}
} // namespace

void R_SortDrawSurfs(unsigned long long *drawSurfList, int surfCount)
{
	if (surfCount < 2)
		return;
#ifdef __AVX2__
	if (surfCount >= 8 && Ordered(drawSurfList, surfCount))
		return;
#endif
	SortRange(drawSurfList, surfCount);
}
#endif
