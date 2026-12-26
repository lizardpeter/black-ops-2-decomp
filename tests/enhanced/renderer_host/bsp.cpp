#include <cassert>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>
#include <d3d11.h>
#include "gfx_d3d/r_pipeline_state_store.h"

static GfxWorldDraw world{};
static GfxWorldDraw *g_worldDraw = &world;
static GfxTexture probes[256]{}, maps[32]{};
static GfxReflectionProbe lighting[256]{};
struct Triangle
{
	int index, vb0, vb1, probe, lightmap;
	unsigned char sh[48];
};
static std::vector<Triangle> rendered;
static int probe, lightmap, vb0, vb1, calls;
static void Vk_PSSetShaderResources(ID3D11DeviceContext *, unsigned slot, unsigned n, const GfxTexture *tex)
{
	assert(n == 1 && (slot == 15 || slot == 13));
	if (slot == 15)
		probe = tex - probes;
	else
		lightmap = tex - maps;
}
void R_UpdateVertexDecl(GfxCmdBufState *) {}
void R_SetStreamsForBspSurface(GfxCmdBufPrimState *, const srfTriangles_t *tris)
{
	vb0 = tris->vertexDataOffset0;
	vb1 = tris->vertexDataOffset1;
}
void R_DrawIndexedPrimitive(const GfxCmdBufState *, GfxCmdBufPrimState *prim, const GfxDrawPrimArgs *args)
{
	++calls;
	for (int i = 0; i < args->triCount; ++i)
	{
		Triangle t{args->baseIndex + i * 3, vb0, vb1, probe, lightmap, {}};
		memcpy(t.sh, prim->constants[3] + 128, sizeof(t.sh));
		rendered.push_back(t);
	}
}
#define T6_COM_CALL(device, slot, type, ...) Vk_PSSetShaderResources(device, __VA_ARGS__)
#include "loops.inc"

int main()
{
	world.reflectionProbeTextures = probes;
	world.reflectionProbes = lighting;
	world.lightmapSecondaryTextures = maps;
	for (unsigned i = 0; i < 256; ++i)
		memset(&lighting[i].lightingSH, i, sizeof(GfxLightingSH));
	std::mt19937 rng(7769);
	MaterialTechnique tech{};
	unsigned oldCalls = 0, newCalls = 0;
	for (unsigned trial = 0; trial < 10000; ++trial)
	{
		StoreBspSurfNode surfaces[64]{};
		unsigned words[80]{};
		unsigned cursor = 0, n = 0, index = 0, stream = 0;
		const unsigned flags = trial & 3;
		for (unsigned chunk = 0; chunk < 4; ++chunk)
		{
			const unsigned count = trial < 4 ? 16 : 1 + rng() % 16;
			words[cursor] = count;
			cursor += 2;
			for (unsigned j = 0; j < count; ++j)
			{
				const unsigned short id = (n++ * 13) % 64;
				memcpy(reinterpret_cast<unsigned char *>(words + cursor) + j * 2, &id, 2);
				auto &s = surfaces[id];
				if (trial >= 4 && rng() % 7 == 0)
					index += 6;
				if (trial >= 4 && rng() % 11 == 0)
					stream += 32;
				s.tris.vertexDataOffset0 = stream;
				s.tris.vertexDataOffset1 = stream * 2;
				s.tris.baseIndex = index;
				s.tris.triCount = 1 + rng() % 3;
				index += 3 * s.tris.triCount;
				s.reflectionProbeIndex = trial < 4 && (flags & 1) ? 2 : trial >= 4 && n <= 3 && trial % 13 == 0 ? 255 : rng() % 5;
				s.lightmapIndex = trial < 4 && (flags & 2) ? 3 : rng() % 4 ? rng() % 5 : 31;
			}
			cursor += ((count + 1) >> 1) * 2;
		}
		auto run = [&](auto draw) {
			GfxCmdBufState state{};
			state.technique = &tech;
			state.prim.constants[3] = state.prim.constantsBuffer;
			GfxTrianglesDrawStream ds{};
			ds.primDrawSurfPos = words;
			ds.surfaces = surfaces;
			ds.customSamplerFlags = flags;
			probe = lightmap = vb0 = vb1 = -1;
			calls = 0;
			rendered.clear();
			draw(&ds, &state);
			assert(ds.primDrawSurfPos == words + cursor + 2 && !ds.surfCount);
			return ds;
		};
		const auto before = run(OriginalBsp);
		const auto expected = rendered;
		const int previous = calls;
		const auto after = run(R_DrawBspDrawSurfsLit);
		assert(after.surfList == before.surfList && after.reflectionProbeTexture == before.reflectionProbeTexture);
		assert(after.lightmapSecondaryTexture == before.lightmapSecondaryTexture);
		assert(rendered.size() == expected.size());
		assert(!memcmp(rendered.data(), expected.data(), expected.size() * sizeof(Triangle)));
		assert(calls <= previous);
		if (trial < 4)
			assert(calls == 1);
		oldCalls += previous;
		newCalls += calls;
	}
	assert(newCalls < oldCalls);
	printf("BSP calls %u -> %u\n", oldCalls, newCalls);
}
