// P0211. Compare complete input and output storage, including in-place blends.
#include <cassert>
#include <cmath>
#include <cstring>
#include <random>
#define QuatLerp StockLerp
#define QuatSlerp StockSlerp
#include "src/universal/com_quat_lerp_store.cpp"
#include "src/universal/com_spotlight_store.cpp"
#undef QuatLerp
#undef QuatSlerp
#include "enhanced/universal/com_quat_simd.cpp"

static void Check(const vec4_t &a, const vec4_t &b, float frac)
{
	for (unsigned rhs : {0u, 1u})
		for (unsigned dst : {0u, 1u, 2u})
			for (unsigned spherical : {0u, 1u})
			{
				vec4_t reference[3] = {a, b, {{1, 2, 3, 4}}};
				vec4_t actual[3];
				memcpy(actual, reference, sizeof(actual));
				const auto stock = spherical ? StockSlerp : StockLerp;
				const auto enhanced = spherical ? QuatSlerp : QuatLerp;
				stock(reference[0], reference[rhs], frac, reference[dst]);
				enhanced(actual[0], actual[rhs], frac, actual[dst]);
				assert(!memcmp(actual, reference, sizeof(actual)));
			}
}

int main()
{
	const vec4_t unit{{1, 0, 0, 0}};
	for (float f : {-0.25f, -0.0f, 0.0f, 0.125f, 0.5f, 1.0f, 1.25f})
		for (float sign : {-1.f, 1.f})
			for (float x : {0.f, 0.95f, std::nextafter(0.95f, 0.f), std::nextafter(0.95f, 1.f), 1.f})
				Check(unit, {{x * sign, -0.f, 0.5f, -0.25f}}, f);
	std::mt19937 rng(4633);
	auto sample = [&] { return (int(rng() % 4097) - 2048) / 2048.0f; };
	for (unsigned i = 0; i < 50000; ++i)
	{
		vec4_t a{{sample(), sample(), sample(), sample()}};
		vec4_t b{{sample(), sample(), sample(), sample()}};
		if (i % 29 == 0)
			b.v[i % 4] = NAN;
		Check(a, b, sample() + 0.5f);
	}
}
