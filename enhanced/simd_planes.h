#pragma once
#include "simd_cpu.h"

namespace {

template<class Plane>
__attribute__((target("avx2"))) inline __m256 PlanePair(const Plane &plane, unsigned j)
{
	__m128 a, b;
	__builtin_memcpy(&a, plane(j), 16);
	__builtin_memcpy(&b, plane(j + 4), 16);
	return _mm256_insertf128_ps(_mm256_castps128_ps256(a), b, 1);
}

// Pair the low and high groups of four and transpose within each half.
// Read exactly 16 bytes per plane. DPVS planes have extra trailing bytes.
template<class Plane>
__attribute__((target("avx2"))) inline void LoadPlanes8(const Plane &plane, __m256 &x, __m256 &y, __m256 &z, __m256 &d)
{
	// Constant offsets avoid a temporary row array and a second load loop.
	const __m256 a = PlanePair(plane, 0), b = PlanePair(plane, 1);
	const __m256 c = PlanePair(plane, 2), e = PlanePair(plane, 3);
	const __m256 ab = _mm256_unpacklo_ps(a, b), cd = _mm256_unpacklo_ps(c, e);
	const __m256 ef = _mm256_unpackhi_ps(a, b), gh = _mm256_unpackhi_ps(c, e);
	x = _mm256_shuffle_ps(ab, cd, 0x44);
	y = _mm256_shuffle_ps(ab, cd, 0xee);
	z = _mm256_shuffle_ps(ef, gh, 0x44);
	d = _mm256_shuffle_ps(ef, gh, 0xee);
}

} // namespace
