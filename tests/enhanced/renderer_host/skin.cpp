// P0072 and P0073. Compile the real enhanced unit separately with its runtime
// flags. Compare against the stock C++ without enabling AVX2 in the test driver.
#include <cassert>
#include <cstring>
#include <random>
#include "gfx_d3d/r_model_skin_store.h"
#include "enhanced/simd_cpu.h"

#define Store_ComposeSkinMatrix ReferenceCompose
#define Store_QuatToSkinMatrix ReferenceForward
#define Store_QuatToInverseSkinMatrix ReferenceInverse
#include "src/gfx_d3d/r_model_skin_store.cpp"
#undef Store_ComposeSkinMatrix
#undef Store_QuatToSkinMatrix
#undef Store_QuatToInverseSkinMatrix

struct Palette
{
	unsigned head;
	StoreSkinMatrix matrix;
	unsigned tail;
};

int main()
{
	if (!HasAVX2())
		return 77;
	std::mt19937 random(0x778D90);
	auto number = [&]() {
		const unsigned bits = random();
		if ((bits & 7) == 0)
			return (bits & 8) ? -0.0f : 0.0f;
		return static_cast<float>(static_cast<int>(bits)) / 262144.0f;
	};
	auto fill = [&](StoreSkinRow &r) {
		for (float &v : r.xyz)
			v = number();
		r.padding = 0x7f800001u; // signaling NaN must never participate in the math
	};
	auto compare = [](const Palette &a, const Palette &b) {
		assert(!std::memcmp(&a, &b, sizeof(a)));
	};
	for (unsigned i = 0; i < 50000; ++i)
	{
		StoreSkinMatrix a, b;
		for (auto *m : {&a, &b})
		{
			for (auto &axis : m->axes)
				fill(axis);
			fill(m->origin);
		}
		if (!i)
		{
			a.origin = {{16777216, 0, 1}, 0};
			b.axes[0].xyz[0] = b.axes[2].xyz[0] = 1;
			b.origin.xyz[0] = -16777216;
			a.axes[2] = {{-0.0f, -0.0f, -0.0f}, 0};
			for (auto &axis : b.axes)
				axis.xyz[1] = 1;
		}
		Palette expected, got;
		std::memset(&expected, 0xa5, sizeof(expected));
		got = expected;
		_mm_setcsr(_mm_getcsr() & ~_MM_EXCEPT_INVALID);
		Store_ComposeSkinMatrix(&a, &b, &got.matrix);
		assert(!(_mm_getcsr() & _MM_EXCEPT_INVALID));
		ReferenceCompose(&a, &b, &expected.matrix);
		compare(expected, got);
		const StoreAnimTransform t = {{number(), number(), number(), number()},
		                              {number(), number(), number()}, number()};
		ReferenceForward(&t, &expected.matrix);
		Store_QuatToSkinMatrix(&t, &got.matrix);
		compare(expected, got);
		ReferenceInverse(&t, &expected.matrix);
		Store_QuatToInverseSkinMatrix(&t, &got.matrix);
		compare(expected, got);
	}
}
