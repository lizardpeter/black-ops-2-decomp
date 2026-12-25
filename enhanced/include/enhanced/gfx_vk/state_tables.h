// enhanced/include/enhanced/gfx_vk/state_tables.h: the engine's tables from its state bits to Direct3D's values, for both
// renderers that decode the bits themselves (vk_pipeline.cpp, vk_sampler.cpp, dx_pipeline.cpp).
#pragma once
#include <stdint.h>

namespace gfx {

// The engine's state tables (include/gfx_d3d/r_store_local.h, read from the Store exe's state decoders): D3D11 enum
// values, 0 where the engine's table has no valid entry.
constexpr uint8_t CULL_TABLE[4] = {1, 1, 3, 2};
constexpr uint8_t BLEND_TABLE[16] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 0, 1, 1, 3, 2};
constexpr uint8_t BLEND_OP_TABLE[8] = {1, 1, 2, 3, 4, 5, 0, 0};
constexpr uint8_t DEPTH_TEST_TABLE[4] = {8, 5, 3, 7};
constexpr uint8_t STENCIL_OP_TABLE[8] = {1, 2, 3, 4, 5, 6, 7, 8};
constexpr uint8_t STENCIL_FUNC_TABLE[8] = {1, 2, 3, 4, 5, 6, 7, 8};

// R_HW_ForceSamplerState's D3D11_FILTER table: a row of 12 per r_texFilterQuality, (filter * 2 + mip filter) within it
// (include/gfx_d3d/r_store_local.h, s_samplerFilterTable, read from the Store exe's code).
constexpr uint8_t FILTERS[3][12] = {
	{0x00, 0x01, 0x00, 0x01, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x95, 0x95},
	{0x00, 0x01, 0x00, 0x01, 0x14, 0x15, 0x55, 0x55, 0x55, 0x55, 0x95, 0x95},
	{0x00, 0x01, 0x00, 0x01, 0x15, 0x15, 0x55, 0x55, 0x55, 0x55, 0x95, 0x95},
};

// D3D11_FILTER's bits
enum : uint32_t
{
	FILTER_MIP_LINEAR = 0x01,
	FILTER_MAG_LINEAR = 0x04,
	FILTER_MIN_LINEAR = 0x10,
	FILTER_ANISOTROPIC = 0x40,
	FILTER_COMPARISON = 0x80,
};

// The D3D11_FILTER value the engine's table gives a state at a quality (clamped to 0-2).
inline uint32_t SamplerFilter(uint32_t quality, uint32_t samplerState)
{
	if (quality >= 3u)
		quality = 3u - 1;
	// the filter field has 8 values and a row 6 pairs: filters 6 and 7 read into the next row, as the engine's unchecked
	// index does. Past the last row the engine reads the uninitialised stack after its local copy of the table
	// (bugs.tsv B0117); here that gives the last entry, whether any material asks for it or not.
	const uint32_t index = quality * 12 + (samplerState & 7) * 2 + ((samplerState >> 4) & 1);
	return index < 3u * 12 ? FILTERS[index / 12][index % 12] : FILTERS[3u - 1][11];
}

}  // namespace gfx
