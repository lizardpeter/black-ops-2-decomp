// enhanced/include/enhanced/gfx_vk/vk_sampler.h: the Vulkan renderer's samplers (docs/vulkan-renderer.md, "Textures and
// samplers").
//
// The engine names a sampler by an 8-bit state (a material's sampler bits): the filter in bits 0-2, the mip filter in
// bit 4, wrap or clamp for U, V and W in bits 5-7. R_HW_ForceSamplerState (Store 14072AF10) turns a state into a
// D3D11 sampler the first time it is used, through a filter table indexed by r_texFilterQuality (0-2), with
// 1 << quality as the anisotropy. Here every state at every quality is made once, at start-up, from the same table, so
// drawing threads only read; identical descriptions share one VkSampler. Unlike the Direct3D build, a change of
// r_texFilterQuality takes effect (that build keeps the samplers made at the quality of their first use).
//
// Freestanding: no C++ library, no allocation.
#pragma once
#ifdef T6_D3D12
#include "enhanced/gfx_dx12/dx_pipeline.h"  // the Direct3D 12 renderer's
#endif
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_device.h"

namespace gfx {

enum : uint32_t { SAMPLER_QUALITIES = 3, SAMPLER_STATES = 256, SAMPLER_MAX_UNIQUE = 64 };

struct SamplerTable
{
	Device *device;
	uint8_t byState[SAMPLER_QUALITIES][SAMPLER_STATES];
	VkSampler unique[SAMPLER_MAX_UNIQUE];
	VkSamplerCreateInfo uniqueInfo[SAMPLER_MAX_UNIQUE];
	uint32_t uniqueCount;
};

// The D3D11_FILTER value the engine's table gives a state at a quality (clamped to 0-2).
uint32_t SamplerFilter(uint32_t quality, uint32_t samplerState);
// The Vulkan sampler that does what the engine's D3D11 sampler for the state does at the quality. Anisotropy is
// limited to the device's maximum, and off where the device has no anisotropic filtering.
void DescribeSampler(const Device *device, uint32_t quality, uint32_t samplerState, VkSamplerCreateInfo *info);

bool CreateSamplers(SamplerTable *table, Device *device);
void DestroySamplers(SamplerTable *table);

inline uint8_t GetSamplerIndex(const SamplerTable *table, uint32_t quality, uint32_t samplerState)
{
	return table->byState[quality < SAMPLER_QUALITIES ? quality : SAMPLER_QUALITIES - 1][samplerState & 0xFF];
}

inline VkSampler GetSampler(const SamplerTable *table, uint32_t quality, uint32_t samplerState)
{
	return table->unique[GetSamplerIndex(table, quality, samplerState)];
}

}  // namespace gfx
#endif  // T6_VULKAN
