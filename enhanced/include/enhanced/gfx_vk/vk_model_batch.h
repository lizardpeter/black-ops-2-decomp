// Order-preserving static model runs. The caller fixes the mesh, material and pass for the whole list.
#pragma once
#ifdef T6_EXPLICIT
#include "enhanced/gfx_vk/dxbc_spirv.h"

namespace gfx {

template<class Instance>
inline uint32_t ModelRun(const Instance *models, const unsigned short *indices, uint32_t remaining,
                         bool probe, const unsigned char *lod)
{
	if (!remaining)
		return 0;
	// Without per-instance resources the entire capped run is compatible.
	// No index or model loads are needed until the constant write.
	const uint32_t limit = remaining < MODEL_BATCH ? remaining : static_cast<uint32_t>(MODEL_BATCH);
	if (!probe && !lod)
		return limit;
	const auto &first = models[indices[0]];
	uint32_t n = 1;
	if (!lod)
	{
		while (n < limit && models[indices[n]].reflectionProbeIndex == first.reflectionProbeIndex)
			++n;
		return n;
	}
	const auto *colors = first.lmapVertexInfo[lod[indices[0]]].lmapVertexColorsVB;
	for (; n < limit; ++n)
	{
		const auto &next = models[indices[n]];
		if (probe && next.reflectionProbeIndex != first.reflectionProbeIndex)
			break;
		if (next.lmapVertexInfo[lod[indices[n]]].lmapVertexColorsVB != colors)
			break;
	}
	return n;
}

// Four cb3 rows. Construct each column from the three valid elements of the axis, with no overread.
template<class Instance>
inline void ModelPlacement(unsigned char *dst, const Instance &model, const float *reference)
{
	using Row = float __attribute__((vector_size(16)));
	for (unsigned c = 0; c < 3; ++c)
	{
		Row row = {model.axis[0][c], model.axis[1][c], model.axis[2][c], 0.0f};
		row *= model.scale;
		row[3] = model.origin[c] - reference[c];
		__builtin_memcpy(dst + 16 * c, &row, sizeof(row));
	}
	const Row last = {0, 0, 0, 1};
	__builtin_memcpy(dst + 48, &last, sizeof(last));
}

} // namespace gfx
#endif
