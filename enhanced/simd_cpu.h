#pragma once

// Only the loader and native tests probe the host. Game code selects the
// implementation at compile time, including in the baseline emulator build.
static inline int HasAVX2(void)
{
	unsigned a, b, c, d;
	__asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(0u), "c"(0u));
	if (a < 7)
		return 0;
	__asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(1u), "c"(0u));
	if ((c & 0x18000000u) != 0x18000000u)
		return 0;
	__asm__ volatile("xgetbv" : "=a"(a), "=d"(d) : "c"(0u));
	if ((a & 6u) != 6u)
		return 0;
	__asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(7u), "c"(0u));
	return (b & 32u) != 0;
}

#ifdef __cplusplus
#include <immintrin.h>

namespace {
constexpr bool UseAVX2()
{
#ifdef __AVX2__
	return true;
#else
	return false;
#endif
}
} // namespace
#endif
