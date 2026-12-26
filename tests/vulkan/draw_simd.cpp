#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
#include <algorithm>
#include "enhanced/simd_draw.h"

template<unsigned N>
struct Key { unsigned char data[N]; };

template<unsigned N>
static void CheckTable()
{
	constexpr unsigned slots = 32768, count = 11000;
	std::vector<Key<N>> keys(count);
	std::vector<int> table(slots, -1);
	unsigned probes = 0, longest = 0;
	for (unsigned i = 0; i < count; ++i)
	{
		auto &key = keys[i];
		// Repeated shader pairs, layouts, blend bits and sample counts.
		const uint64_t ids[] = {i / 256 + 1, i / 16 + 1, (i / 32) % 7};
		memcpy(key.data, ids, sizeof(ids));
		key.data[N == 112 ? 52 : 28] = i & 15;
		key.data[N == 112 ? 104 : 88] = 1;
		unsigned slot = gfx::PipelineBucketKey(key) & (slots - 1);
		unsigned occupied = 0;
		while (table[slot] >= 0)
		{
			assert(memcmp(&keys[table[slot]], &key, sizeof(key)) != 0);
			slot = (slot + 1) & (slots - 1);
			++occupied;
		}
		probes += occupied;
		longest = std::max(longest, occupied);
		table[slot] = i;
	}
	assert(probes < count && longest < 64);
	printf("%u bytes, %u extra probes, longest run %u\n", N, probes, longest);
	for (unsigned i = 0; i < count; ++i)
	{
		const auto copy = keys[i];
		unsigned slot = gfx::PipelineBucketKey(copy) & (slots - 1);
		while (table[slot] >= 0 && memcmp(&keys[table[slot]], &copy, sizeof(copy)) != 0)
			slot = (slot + 1) & (slots - 1);
		assert(table[slot] == static_cast<int>(i));
	}
	Key<N> first{}, next{};
	for (auto &byte : next.data)
	{
		for (unsigned bit = 0; bit < 8; ++bit)
		{
			byte = 1u << bit;
			assert(gfx::PipelineBucketKey(first) != gfx::PipelineBucketKey(next));
		}
		byte = 0;
	}
}

int main()
{
	CheckTable<96>();
	CheckTable<112>();
	uint8_t a[16]{}, b[16]{};
	unsigned occupied[4096]{};
	unsigned probes = 0;
	for (unsigned i = 0; i < 2048; ++i)
	{
		b[0] = i % 56;
		b[1] = i / 56;
		unsigned slot = gfx::SamplerBucketKey(b) & 4095;
		while (occupied[slot])
		{
			++probes;
			slot = (slot + 1) & 4095;
		}
		occupied[slot] = i + 1;
	}
	printf("sampler extra probes %u\n", probes);
	assert(probes < 4096);
	for (unsigned mask = 0; mask <= 65535; ++mask)
	{
		for (unsigned i = 0; i < 16; ++i)
			b[i] = a[i] ^ ((mask & (1u << i)) ? 0xff : 0);
		unsigned changes = gfx::ChangedSamplers(a, b);
		assert(changes == mask);
		for (; changes; changes &= changes - 1)
		{
			const unsigned i = __builtin_ctz(changes);
			a[i] = b[i];
		}
		assert(!memcmp(a, b, 16));
	}
}
