#include <cstdio>
#include <cassert>
#include <cstring>
#include <cmath>
#include <random>
#define Snd_DistanceCurveEval ReferenceCurve
#include "src/sound/snd_mix_store.cpp"
#undef Snd_DistanceCurveEval
#include "enhanced/sound/snd_curve_simd.cpp"

int main()
{
	std::mt19937 rng(0x571cb0);
	auto sample = [&] { return (static_cast<int>(rng() % 1025) - 512) / 256.0f; };
	auto check = [](const SndCurve &curve, float d, float low, float high) {
		const float before = ReferenceCurve(&curve, d, low, high);
		const float after = Enhanced_TestDistanceCurve(&curve, d, low, high);
		assert(memcmp(&before, &after, sizeof(float)) == 0);
	};
	for (unsigned trial = 0; trial < 100000; ++trial)
	{
		SndCurve curve{};
		for (unsigned i = 0; i < 8; ++i)
		{
			curve.points[i].x = trial % 2 ? i / 7.0f : sample();
			curve.points[i].y = sample();
		}
		if (trial % 5 == 0)
			curve.points[trial % 8].x = NAN;
		if (trial % 7 == 0)
			curve.points[4].x = curve.points[3].x;
		const float low = sample();
		check(curve, sample(), low, sample());
		check(curve, sample(), 0, 1);
		check(curve, curve.points[trial % 8].x, 0, 1);
		check(curve, low, low, low);
		check(curve, low + 1, low, low);
		check(curve, -INFINITY, 0, 1);
		check(curve, NAN, 0, 1);
	}
}
