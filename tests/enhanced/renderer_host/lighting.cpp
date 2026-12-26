// Exercise native paths and the compile-time selection used by the game.
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include "enhanced/gfx_d3d/r_model_lighting_simd.cpp"

#define T6_EXPLICIT
#include "enhanced/gfx_vk/lit_batch_simd.h"

GfxModelLightGlob modelLightGlob;

template<bool lit>
static void CheckBatches()
{
	std::mt19937 rng(0x775820);
	std::uniform_real_distribution<float> sample(-512, 512);
	GfxStaticModelDrawInst models[64]{};
	unsigned short indices[64];
	float ref[3] = {1.5f, -2.5f, 0.125f};
	for (unsigned i = 0; i < 64; ++i)
	{
		indices[i] = (i * 13) % 64;
		auto &m = models[i];
		for (float &value : m.origin)
			value = sample(rng);
		for (auto &row : m.axis)
			for (float &value : row)
				value = sample(rng);
		m.scale = i ? sample(rng) : -0.0f;
		m.lightingHandle = 1031 * i;
		m.visibility = i * 3;
		m.lightingSH.V0[2] = i * 367;
		m.lightingSH.V1[0] = i * 937;
		m.lightingSH.V2[3] = i * 433;
	}
	for (unsigned n = 2; n <= 64; ++n)
	{
		unsigned char dst[64 * gfx::MODEL_RECORD + 7], expected[sizeof(dst)];
		unsigned char state[192], original[192];
		memset(dst, 0xad, sizeof(dst));
		for (auto &byte : state)
			byte = static_cast<unsigned char>(rng());
		memcpy(expected, dst, sizeof(dst));
		memcpy(original, state, sizeof(state));
		for (unsigned i = 0; i < n; ++i)
		{
			const auto &m = models[indices[i]];
			gfx::ModelPlacement(original, m, ref);
			if constexpr (lit)
			{
				float sh[4][4];
				R_SetStaticModelLightingConsts(m.lightingHandle, m.visibility, &m.lightingSH, sh[0], sh[1], sh[2], sh[3]);
				memcpy(original + 64, sh, 64);
			}
			memcpy(expected + 3 + i * gfx::MODEL_RECORD, original, 192);
		}
		WriteModelBatch<lit>(dst + 3, state, models, indices, n, ref, modelLightGlob.invImageHeight);
		assert(!memcmp(dst, expected, sizeof(dst)) && !memcmp(state, original, 192));
	}
}

static void CheckRuns()
{
	GfxStaticModelDrawInst models[80]{};
	unsigned short indices[80];
	unsigned char lod[80];
	for (unsigned i = 0; i < 80; ++i)
	{
		indices[i] = (i * 13) % 80;
		lod[i] = i % 4;
	}
	for (unsigned n = 0; n <= 80; ++n)
	{
		const unsigned cap = std::min(n, static_cast<unsigned>(gfx::MODEL_BATCH));
		assert(gfx::ModelRun(models, indices, n, false, nullptr) == cap);
		assert(gfx::ModelRun(models, indices, n, true, lod) == cap);
		for (unsigned split = 1; split < n; ++split)
		{
			auto &inst = models[indices[split]];
			inst.reflectionProbeIndex = 1;
			assert(gfx::ModelRun(models, indices, n, true, nullptr) == std::min(split, cap));
			assert(gfx::ModelRun(models, indices, n, true, lod) == std::min(split, cap));
			assert(gfx::ModelRun(models, indices, n, false, lod) == cap);
			assert(gfx::ModelRun(models, indices, n, false, nullptr) == cap);
			inst.reflectionProbeIndex = 0;
			auto &colors = inst.lmapVertexInfo[lod[indices[split]]].lmapVertexColorsVB;
			colors = reinterpret_cast<ID3D11Buffer *>(models);
			assert(gfx::ModelRun(models, indices, n, false, lod) == std::min(split, cap));
			assert(gfx::ModelRun(models, indices, n, true, lod) == std::min(split, cap));
			colors = nullptr;
		}
	}
}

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
	CheckRuns();
	CheckDecode(avx);
	if (avx)
	{
		CheckBatches<true>();
		CheckBatches<false>();
	}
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
		if (!k)
		{
			sh.V0[0] = -INFINITY;
			sh.V0[3] = 16.0f;
			sh.V1[0] = -16.0f;
			sh.V1[3] = INFINITY;
			sh.V2[3] = -0.0f;
		}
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
