#pragma once
#include "simd_cpu.h"

namespace {

// Pair the low and high groups of four and transpose within each half.
// Read exactly 16 bytes per plane. DPVS planes have extra trailing bytes.
template<class Plane>
__attribute__((target("avx2"))) inline void LoadPlanes8(const Plane &plane, __m256 &x, __m256 &y, __m256 &z, __m256 &d)
{
	__m256 row[4];
	for (unsigned j = 0; j < 4; ++j)
	{
		__m128 a, b;
		__builtin_memcpy(&a, plane(j), 16);
		__builtin_memcpy(&b, plane(j + 4), 16);
		row[j] = _mm256_insertf128_ps(_mm256_castps128_ps256(a), b, 1);
	}
	const __m256 ab = _mm256_unpacklo_ps(row[0], row[1]), cd = _mm256_unpacklo_ps(row[2], row[3]);
	const __m256 ef = _mm256_unpackhi_ps(row[0], row[1]), gh = _mm256_unpackhi_ps(row[2], row[3]);
	x = _mm256_shuffle_ps(ab, cd, 0x44);
	y = _mm256_shuffle_ps(ab, cd, 0xee);
	z = _mm256_shuffle_ps(ef, gh, 0x44);
	d = _mm256_shuffle_ps(ef, gh, 0xee);
}

} // namespace
