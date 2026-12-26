// P0203. Capture exactly what the game's geometry cache receives.
#include <cassert>
#include <cstring>
#include <random>
#include "bgame/bg_collision_store.h"

struct Capture final : colgeom_visitor_inlined_t<300>
{
	vec3_t low, high, expand;
	int contents, calls = 0;
	void destroy(unsigned) override {}
	void prolog() override {}
	void epilog() override {}
	void visit_partition(const void *) override {}
	void visit_brush(const void *) override {}
	using colgeom_visitor_inlined_t<300>::update;
	void update(const vec3_t &mn, const vec3_t &mx, int mask, const vec3_t &extra) override
	{
		low = mn;
		high = mx;
		contents = mask;
		expand = extra;
		++calls;
	}
};

int main()
{
	Capture visitor{};
	std::mt19937 rng(0x541020);
	std::uniform_real_distribution<float> coordinate(-8192, 8192), width(0, 128);
	for (int i = 0; i < 100000; ++i)
	{
		vec3_t start, end, mins, maxs, low, high;
		for (int j = 0; j < 3; ++j)
		{
			start[j] = i % 7 ? coordinate(rng) : -0.0f;
			end[j] = i % 5 ? coordinate(rng) : start[j];
			mins[j] = i % 11 ? -width(rng) : -0.0f;
			maxs[j] = i % 13 ? width(rng) : 0.0f;
			const float center = (maxs[j] + mins[j]) * 0.5f;
			const float half = maxs[j] - center;
			const float a = center + start[j], b = center + end[j];
			low[j] = (b < a ? b : a) - half - 1.0f;
			high[j] = (b > a ? b : a) + half + 1.0f;
		}
		const int mask = static_cast<int>(rng());
		visitor.update(start, end, mins, maxs, mask);
		assert(visitor.calls == i + 1 && visitor.contents == mask);
		assert(visitor.expand.x == 70 && visitor.expand.y == 70 && visitor.expand.z == 20);
		assert(!std::memcmp(&low, &visitor.low, sizeof(low)));
		assert(!std::memcmp(&high, &visitor.high, sizeof(high)));
	}
}
