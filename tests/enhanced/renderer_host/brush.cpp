// Compare packaged plane groups against the scalar side loop.
#include <cassert>
#include <cstring>
#include <random>
#include "enhanced/qcommon/cm_trace_simd.cpp"

extern "C" void BaselineTrace(const SweepWork *, const SweepBrush *, SweepResult *);

int main()
{
	std::mt19937 rng(0x386ba0);
	auto point = [&] { return (static_cast<int>(rng() % 385) - 192) * 0.125f; };
	SweepPlane planes[24];
	SweepSide sides[24];
	SweepBrush brush{};
	brush.sides = sides;
	brush.contents = 0x7fc01234;
	for (unsigned i = 0; i < 6; ++i)
	{
		brush.axialSflags[i] = 301 + i;
		brush.axialCflags[i] = 101 + i;
	}
	for (unsigned i = 0; i < 250000; ++i)
	{
		SweepWork w{};
		brush.numsides = i % 3 == 0 ? 0 : rng() % 25;
		w.radius = rng() % 4;
		w.offset = rng() % 5;
		for (unsigned j = 0; j < 3; ++j)
		{
			brush.mins[j] = -8;
			brush.maxs[j] = 8;
			w.size[j] = w.radius + (j == 2 ? w.offset : 0);
			w.start[j] = i % 7 ? point() : (i & (1u << j) ? 12 : -12);
			w.end[j] = i % 7 == 0 ? 0 : i % 11 ? point() : w.start[j];
			const float delta = w.start[j] - w.end[j];
			w.invDelta[j] = delta == 0 ? 0 : 1 / delta;
		}
		w.start[3] = w.end[3] = w.size[3] = w.invDelta[3] = __builtin_nanf("");
		for (unsigned j = 0; j < brush.numsides; ++j)
		{
			planes[j] = {{point(), point(), point()}, point()};
			if (i % 3 == 1)
			{
				// Let the first groups through and tie a tail face with the last one.
				w.start[0] = w.start[1] = w.start[2] = 6;
				w.end[0] = w.end[1] = w.end[2] = 0;
				w.invDelta[0] = w.invDelta[1] = w.invDelta[2] = 1.0f / 6;
				const unsigned active = (brush.numsides & ~7u) + (i & 3);
				planes[j] = {{0.6f, 0.8f, 0}, j == active || j + 1 == brush.numsides ? 1.0f : 100.0f};
			}
			sides[j] = {planes + j, j, 500 + j};
		}
		SweepResult a, b;
		memset(&a, 0xad, sizeof(a));
		a.fraction = i % 5 ? 1.0f : 0.25f;
		a.allsolid = a.startsolid = 0;
		memcpy(&b, &a, sizeof(a));
		BaselineTrace(&w, &brush, &a);
		Store_TraceThroughBrush(&w, &brush, &b);
		assert(!memcmp(&a, &b, sizeof(a)));
	}
}
