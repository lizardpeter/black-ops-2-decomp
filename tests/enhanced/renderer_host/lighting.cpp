// Exercise both implementations on the host. The Windows DLL's dispatch is tested separately against the exe.
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include "enhanced/gfx_d3d/r_model_lighting_simd.cpp"

GfxModelLightGlob modelLightGlob;

static void CheckDecode(bool avx)
{
	modelLightGlob.invImageHeight = 1.0f / 512;
	for (unsigned i = 0; i < 65536; ++i)
	{
		GfxLightingSHQuantized sh;
		float expected[4][6] = {}, actual[4][6] = {};
		const unsigned index = i - 1;
		expected[0][1] = ((index & 127) * 4 + 2) / 512.0f;
		expected[0][2] = ((index >> 7) * 4 + 2) * modelLightGlob.invImageHeight;
		expected[0][3] = 0.5f;
		expected[0][4] = (i & 255) * (1.0f / 255);
		unsigned r = 1;
		for (auto *row : {sh.V0, sh.V1, sh.V2})
		{
			for (unsigned c = 0; c < 4; ++c)
			{
				row[c] = static_cast<unsigned short>(i + 5003 * (4 * r + c));
				expected[r][1 + c] = (row[c] * (1.0f / 65535)) * 32 - 16;
			}
			++r;
		}
		float *x = actual[1] + 1, *y = actual[2] + 1, *z = actual[3] + 1;
		R_SetStaticModelLightingConsts(i, i & 255, &sh, actual[0] + 1, x, y, z);
		assert(!memcmp(expected, actual, sizeof(actual)));
		for (auto fn : {DecodeSH4, DecodeSH8})
		{
			if (fn == DecodeSH8 && !avx)
				continue;
			memset(actual + 1, 0, sizeof(actual) - sizeof(actual[0]));
			fn(sh, x, y, z);
			assert(!memcmp(expected, actual, sizeof(actual)));
		}
	}
}

unsigned int s_modelLightingRowPitch, s_modelLightingDepthDelta;

static unsigned char Byte(float v)
{
	if (v < 0)
		return 0;
	if (!(v < 32))
		return 255;
	return static_cast<unsigned char>(std::sqrt(v * 0.03125f) * 255.0f);
}

static void Reference(const GfxDecodedLightGridColors *src, unsigned char *out, unsigned row, unsigned delta)
{
	unsigned n = 0;
	for (unsigned z = 0; z < 4; ++z)
		for (unsigned y = 0; y < 4; ++y)
			for (unsigned x = 0; x < 4; ++x)
			{
				auto *pixel = out + z * (delta + 3 * row) + y * row + 4 * x;
				if (x && x != 3 && y && y != 3 && z && z != 3)
				{
					memset(pixel, 0, 4);
					continue;
				}
				for (unsigned i = 0; i < 3; ++i)
					pixel[i] = Byte(src->rgb[n][i]);
				pixel[3] = 255;
				++n;
			}
	assert(n == 56);
}

int main()
{
	std::mt19937 rng(89);
	auto sample = [&] { return std::uniform_real_distribution<float>(-20, 50)(rng); };
	unsigned char out[4096], ref[4096];
	GfxDecodedLightGridColors colors{};
	const bool avx = HasAVX2();
	CheckDecode(avx);
	for (unsigned k = 0; k < 20000; ++k)
	{
		const unsigned row = 16 + 4 * (rng() % 32), delta = row + 4 * (rng() % 32);
		s_modelLightingRowPitch = row;
		s_modelLightingDepthDelta = delta;
		for (auto &rgb : colors.rgb)
			for (auto &v : rgb)
				v = sample();
		if (!k)
		{
			colors.rgb[0][0] = NAN;
			colors.rgb[1][1] = INFINITY;
			colors.rgb[2][2] = -INFINITY;
		}
		memset(ref, 0xa5, sizeof(ref));
		const unsigned start = k % 32;
		Reference(&colors, ref + start, row, delta);
		for (auto fn : {ConvertSSE2, ConvertAVX2})
		{
			if (fn == ConvertAVX2 && !avx)
				continue;
			memset(out, 0xa5, sizeof(out));
			fn(&colors, out + start, row, delta);
			assert(!memcmp(out, ref, sizeof(out)));
		}
		memset(out, 0xa5, sizeof(out));
		R_ConvertModelLightingSample(&colors, out + start);
		assert(!memcmp(out, ref, sizeof(out)));

		GfxLightingSH sh;
		GfxLightingSHQuantized encoded;
		for (auto *v : {sh.V0, sh.V1, sh.V2})
			for (int i = 0; i < 4; ++i)
				v[i] = sample();
		R_EncodeLightingSH(sh, &encoded);
		auto encode = [](float v) { return int((std::clamp(v, -16.f, 16.f) + 16) * 2047.96875f + .5f); };
		for (int i = 0; i < 4; ++i)
			assert(encoded.V0[i] == encode(sh.V0[i]) && encoded.V1[i] == encode(sh.V1[i]) && encoded.V2[i] == encode(sh.V2[i]));
	}
	// Informational only. Keep timings out of the correctness criteria.
	for (auto &rgb : colors.rgb)
		for (auto &v : rgb)
			v = std::abs(sample());
	for (auto fn : {Reference, ConvertSSE2, ConvertAVX2})
	{
		if (fn == ConvertAVX2 && !avx)
			continue;
		auto start = std::chrono::steady_clock::now();
		for (unsigned i = 0; i < 200000; ++i)
		{
			fn(&colors, out, 64, 120);
			__asm__ volatile("" ::: "memory");
		}
		const auto elapsed = std::chrono::steady_clock::now() - start;
		printf("%s %.2f ns/patch\n", fn == Reference ? "reference" : fn == ConvertSSE2 ? "SSE2" : "AVX2",
		       std::chrono::duration<double, std::nano>(elapsed).count() / 200000);
	}
}
