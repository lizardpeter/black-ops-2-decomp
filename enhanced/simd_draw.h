#pragma once
#include <stdint.h>
#include <immintrin.h>

namespace gfx {
namespace {

// The descriptor table lives only for this renderer instance. Lookup and
// shader eviction both call HashDesc. A slot match always needs full equality.
template<class Desc>
inline uint64_t PipelineBucketKey(const Desc &desc)
{
	const auto *p = reinterpret_cast<const unsigned char *>(&desc);
#ifdef __AVX2__
	static_assert(sizeof(Desc) == 96 || sizeof(Desc) == 112, "review pipeline layout");
	// Accumulate eight independent words. Different odd weights distinguish
	// the same state bit in different lanes. Fold high bits before masking.
	const __m256i weights = _mm256_setr_epi32(0x165667b1, 0x27d4eb2f, 0x1b873593, 0x5bd1e995,
	                                          0x7feb352d, 0x6c8e9cf5, 0x45d9f3b, 0x3449f5d9);
	__m256i lanes = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(p));
	for (unsigned offset = 32; offset <= 64; offset += 32)
	{
		const __m256i block = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(p + offset));
		const __m256i mixed = _mm256_mullo_epi32(lanes, weights);
		const __m256i rotated = _mm256_or_si256(_mm256_slli_epi32(mixed, 13), _mm256_srli_epi32(mixed, 19));
		lanes = _mm256_add_epi32(rotated, block);
	}
	if constexpr (sizeof(Desc) == 112)
	{
		const __m128i tail = _mm_loadu_si128(reinterpret_cast<const __m128i *>(p + 96));
		lanes = _mm256_add_epi32(_mm256_mullo_epi32(_mm256_xor_si256(lanes, _mm256_srli_epi32(lanes, 16)), weights),
		                         _mm256_zextsi128_si256(tail));
	}
	lanes = _mm256_mullo_epi32(_mm256_xor_si256(lanes, _mm256_srli_epi32(lanes, 16)), weights);
	__m128i sum = _mm_add_epi32(_mm256_castsi256_si128(lanes), _mm256_extracti128_si256(lanes, 1));
	sum = _mm_add_epi32(sum, _mm_srli_si128(sum, 8));
	sum = _mm_add_epi32(sum, _mm_srli_si128(sum, 4));
	uint32_t key = static_cast<uint32_t>(_mm_cvtsi128_si32(sum));
	key = (key ^ (key >> 16)) * 0x85ebca6bu;
	return key ^ (key >> 13);
#else
	uint64_t hash = 0xCBF29CE484222325ull;
	for (unsigned i = 0; i < sizeof(Desc); ++i)
		hash = (hash ^ p[i]) * 0x100000001B3ull;
	return hash;
#endif
}

// Vulkan's immutable sampler-set cache also verifies all 16 bytes on a hit.
inline uint32_t SamplerBucketKey(const uint8_t (&key)[16])
{
#ifdef __AVX2__
	const __m128i bytes = _mm_loadu_si128(reinterpret_cast<const __m128i *>(key));
	const __m256i words = _mm256_cvtepu8_epi16(bytes);
	const __m256i weights = _mm256_setr_epi16(5171, 23549, 10973, 29243, 17317, 8461, 32159, 13241,
	                                           3061, 26417, 15121, 19913, 6151, 24379, 11657, 31643);
	const __m256i pairs = _mm256_madd_epi16(words, weights);
	__m128i sum = _mm_add_epi32(_mm256_castsi256_si128(pairs), _mm256_extracti128_si256(pairs, 1));
	sum = _mm_add_epi32(sum, _mm_srli_si128(sum, 8));
	sum = _mm_add_epi32(sum, _mm_srli_si128(sum, 4));
	return (static_cast<uint32_t>(_mm_cvtsi128_si32(sum)) * 0x9e3779b1u) >> 16;
#else
	uint32_t hash = 2166136261u;
	for (uint8_t index : key)
		hash = (hash ^ index) * 16777619u;
	return hash;
#endif
}

inline unsigned ChangedSamplers(const uint8_t (&a)[16], const uint8_t (&b)[16])
{
	const __m128i x = _mm_loadu_si128(reinterpret_cast<const __m128i *>(a));
	const __m128i y = _mm_loadu_si128(reinterpret_cast<const __m128i *>(b));
	return static_cast<unsigned>(_mm_movemask_epi8(_mm_cmpeq_epi8(x, y))) ^ 0xffffu;
}

} // namespace
} // namespace gfx
