// Compare the enhanced functions directly with the reconstructed Store loops.
#include <cassert>
#include <cmath>
#include <cstring>
#include <random>
#define SphereInPlanes OriginalSphere
#define BoxInPlanes OriginalBox
#define DirToByte OriginalDirection
#include "src/universal/com_geometry_store.cpp"
#include "src/universal/com_direction_store.cpp"
#undef SphereInPlanes
#undef BoxInPlanes
#undef DirToByte
#include "enhanced/universal/com_geometry_simd.cpp"
#include "enhanced/universal/com_direction_simd.cpp"

vec3_t bytedirs[162]{};

int main()
{
	std::mt19937 rng(4614);
	auto sample = [&] { return (static_cast<int>(rng() % 513) - 256) / 32.0f; };
	auto arbitrary = [&] {
		unsigned bits = rng();
		float value;
		memcpy(&value, &bits, sizeof(value));
		return value;
	};
	assert(DirToByte(nullptr) == 0);
	const vec3_t unit{{1, 0, 0}};
	for (unsigned i = 0; i < 162; ++i)
	{
		memset(bytedirs, 0, sizeof(bytedirs));
		bytedirs[i].x = 1;
		assert(DirToByte(&unit) == i);
		for (unsigned j = i + 1; j < 162; ++j)
		{
			bytedirs[j].x = 1;
			assert(DirToByte(&unit) == i);
			bytedirs[j].x = 0;
		}
	}
	vec4_t planes[6]{};
	const vec3_t lo{{-1, -1, -1}}, hi{{1, 1, 1}};
	for (auto &p : planes)
		p.w = -1;
	for (unsigned i = 0; i < 6; ++i)
	{
		for (unsigned j = 0; j < 8; ++j)
		{
			auto &p = planes[i];
			p = {{j & 4 ? -1.f : 1.f, j & 2 ? -1.f : 1.f, j & 1 ? -1.f : 1.f, 3}};
			assert(!BoxInPlanes(planes, 6, lo, hi));
			p.w = std::nextafter(3.f, 0.f);
			assert(BoxInPlanes(planes, 6, lo, hi));
		}
		planes[i] = {{0, 0, 0, -1}};
	}
	for (unsigned n = 0; n < 100000; ++n)
	{
		if (!(n % 16))
			for (auto &d : bytedirs)
				for (auto &x : d.v)
					x = n % 64 ? sample() : arbitrary();
		vec3_t dir{{sample(), sample(), sample()}};
		if (!(n % 5))
			dir[n % 3] = arbitrary();
		assert(OriginalDirection(&dir) == DirToByte(&dir));
		vec3_t a{{sample(), sample(), sample()}}, b{{sample(), sample(), sample()}};
		if (!(n % 7))
			a = b;
		if (!(n % 11))
			a[n % 3] = NAN;
		for (auto &p : planes)
			for (auto &x : p.v)
				x = n % 3 ? sample() : arbitrary();
		assert(OriginalBox(planes, n % 9, a, b) == BoxInPlanes(planes, n % 9, a, b));
		const float radius = n % 7 ? sample() : arbitrary();
		assert(OriginalSphere(planes, n % 9, a, radius) == SphereInPlanes(planes, n % 9, a, radius));
	}
}
