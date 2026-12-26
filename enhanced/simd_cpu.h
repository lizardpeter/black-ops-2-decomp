#pragma once
#include <immintrin.h>

namespace {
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

} // namespace
