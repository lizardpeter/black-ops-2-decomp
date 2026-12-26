// P0205. Verify the complete key order and the exact pairing of distance bits and model IDs.
#include <algorithm>
#include <cassert>
#include <cstring>
#include <random>
#include <vector>

using Key = unsigned long long;
void R_SortDrawSurfs(Key *, int);
void R_StaticModelCameraDistSort(unsigned short *, float *, unsigned);

static void CheckDistances(std::vector<float> values)
{
	const unsigned n = values.size();
	std::vector<unsigned short> ids(n);
	for (unsigned i = 0; i < n; ++i)
		ids[i] = static_cast<unsigned short>(i * 337);
	auto expected = values;
	auto order = ids;
	// Original comparison order in src/gfx_d3d/r_add_staticmodel_store.cpp.
	for (unsigned i = 0; i < n; ++i)
		for (unsigned j = i + 1; j < n; ++j)
			if (expected[j] > expected[i])
			{
				std::swap(expected[i], expected[j]);
				std::swap(order[i], order[j]);
			}
	R_StaticModelCameraDistSort(ids.data(), values.data(), n);
	assert(ids == order);
	assert(!n || !memcmp(values.data(), expected.data(), n * sizeof(float)));
}

int main()
{
	std::mt19937_64 rng(0x73dfe0);
	R_SortDrawSurfs(nullptr, -1);
	Key permutation[8] = {0, 1, 2, 3, 4, 5, 1ull << 63, ~0ull};
	do
	{
		Key keys[8];
		memcpy(keys, permutation, sizeof(keys));
		R_SortDrawSurfs(keys, 8);
		assert(std::is_sorted(keys, keys + 8));
		assert(keys[0] == 0 && keys[6] == 1ull << 63 && keys[7] == ~0ull);
	} while (std::next_permutation(permutation, permutation + 8));

	for (unsigned trial = 0; trial < 6000; ++trial)
	{
		const unsigned n = trial < 257 ? trial : rng() % 257;
		std::vector<float> d(n);
		for (auto &v : d)
		{
			const unsigned bits = rng();
			if (trial % 4 == 0)
				memcpy(&v, &bits, sizeof(v));
			else if (trial % 4 == 1)
				v = bits % 5 ? float(bits % 5) : (bits & 1 ? -0.0f : 0.0f);
			else
				v = float(bits);
		}
		if (trial % 4 == 2)
			std::sort(d.begin(), d.end());
		CheckDistances(d);
		const unsigned count = trial < 257 ? trial : rng() % 2049;
		std::vector<Key> keys(count + 2, ~0ull);
		for (unsigned i = 1; i <= count; ++i)
			keys[i] = trial % 3 == 0 ? rng() % 9 : rng();
		if (trial % 7 == 1)
			std::sort(keys.begin() + 1, keys.end() - 1);
		auto expected = keys;
		std::sort(expected.begin() + 1, expected.end() - 1);
		R_SortDrawSurfs(keys.data() + 1, count);
		assert(keys == expected);
	}
}
