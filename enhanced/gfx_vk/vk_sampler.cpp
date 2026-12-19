// enhanced/gfx_vk/vk_sampler.cpp: the engine's sampler states as Vulkan samplers (vk_sampler.h).
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_sampler.h"

#include <string.h>

namespace gfxvk {
namespace {

// R_HW_ForceSamplerState's D3D11_FILTER table: a row of 12 per r_texFilterQuality, (filter * 2 + mip filter) within it
// (include/gfx_d3d/r_store_local.h, s_samplerFilterTable, read from the Store exe's code).
const uint8_t FILTERS[SAMPLER_QUALITIES][12] = {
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

bool SameSampler(const VkSamplerCreateInfo &a, const VkSamplerCreateInfo &b)
{
	return a.magFilter == b.magFilter && a.minFilter == b.minFilter && a.mipmapMode == b.mipmapMode
		&& a.addressModeU == b.addressModeU && a.addressModeV == b.addressModeV && a.addressModeW == b.addressModeW
		&& a.anisotropyEnable == b.anisotropyEnable && a.maxAnisotropy == b.maxAnisotropy
		&& a.compareEnable == b.compareEnable && a.compareOp == b.compareOp;
}

}  // namespace

uint32_t SamplerFilter(uint32_t quality, uint32_t samplerState)
{
	if (quality >= SAMPLER_QUALITIES)
		quality = SAMPLER_QUALITIES - 1;
	// the filter field has 8 values and a row 6 pairs: filters 6 and 7 read into the next row, as the engine's unchecked
	// index does. Past the last row the engine reads the uninitialised stack after its local copy of the table
	// (bugs.tsv B0117); here that gives the last entry, whether any material asks for it or not.
	const uint32_t index = quality * 12 + (samplerState & 7) * 2 + ((samplerState >> 4) & 1);
	return index < SAMPLER_QUALITIES * 12 ? FILTERS[index / 12][index % 12] : FILTERS[SAMPLER_QUALITIES - 1][11];
}

void DescribeSampler(const Device *device, uint32_t quality, uint32_t samplerState, VkSamplerCreateInfo *info)
{
	if (quality >= SAMPLER_QUALITIES)
		quality = SAMPLER_QUALITIES - 1;
	const uint32_t filter = SamplerFilter(quality, samplerState);
	memset(info, 0, sizeof(*info));
	info->sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
	const bool anisotropic = (filter & FILTER_ANISOTROPIC) != 0;
	// an anisotropic filter is linear in all three
	info->magFilter = anisotropic || (filter & FILTER_MAG_LINEAR) ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
	info->minFilter = anisotropic || (filter & FILTER_MIN_LINEAR) ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
	info->mipmapMode = anisotropic || (filter & FILTER_MIP_LINEAR) ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
	const VkSamplerAddressMode address[2] = {VK_SAMPLER_ADDRESS_MODE_REPEAT, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE};
	info->addressModeU = address[(samplerState >> 5) & 1];
	info->addressModeV = address[(samplerState >> 6) & 1];
	info->addressModeW = address[(samplerState >> 7) & 1];
	// D3D11 takes MaxAnisotropy only with an anisotropic filter
	float maxAnisotropy = static_cast<float>(1u << quality);
	if (maxAnisotropy > device->properties.limits.maxSamplerAnisotropy)
		maxAnisotropy = device->properties.limits.maxSamplerAnisotropy;
	info->anisotropyEnable = anisotropic && device->samplerAnisotropy && maxAnisotropy > 1.0f ? VK_TRUE : VK_FALSE;
	info->maxAnisotropy = info->anisotropyEnable ? maxAnisotropy : 1.0f;
	// the shadow maps' comparison: D3D11_COMPARISON_GREATER, the engine's depth being reversed
	info->compareEnable = (filter & FILTER_COMPARISON) ? VK_TRUE : VK_FALSE;
	info->compareOp = info->compareEnable ? VK_COMPARE_OP_GREATER : VK_COMPARE_OP_NEVER;
	// D3D11's MinLOD of -FLT_MAX: a negative level of detail magnifies in both APIs, so 0 clamps nothing that matters
	info->minLod = 0.0f;
	info->maxLod = VK_LOD_CLAMP_NONE;
	info->borderColor = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK;
}

bool CreateSamplers(SamplerTable *table, Device *device)
{
	memset(table, 0, sizeof(*table));
	table->device = device;
	for (uint32_t quality = 0; quality < SAMPLER_QUALITIES; ++quality)
	{
		for (uint32_t state = 0; state < SAMPLER_STATES; ++state)
		{
			VkSamplerCreateInfo info;
			DescribeSampler(device, quality, state, &info);
			uint32_t found = table->uniqueCount;
			for (uint32_t i = 0; i < table->uniqueCount; ++i)
			{
				if (SameSampler(table->uniqueInfo[i], info))
				{
					found = i;
					break;
				}
			}
			if (found == table->uniqueCount)
			{
				if (table->uniqueCount == SAMPLER_MAX_UNIQUE
					|| device->vk.CreateSampler(device->handle, &info, nullptr, &table->unique[found]) != VK_SUCCESS)
				{
					DestroySamplers(table);
					return false;
				}
				table->uniqueInfo[found] = info;
				++table->uniqueCount;
			}
			table->byState[quality][state] = static_cast<uint8_t>(found);
		}
	}
	return true;
}

void DestroySamplers(SamplerTable *table)
{
	if (table->device == nullptr)
		return;
	for (uint32_t i = 0; i < table->uniqueCount; ++i)
		table->device->vk.DestroySampler(table->device->handle, table->unique[i], nullptr);
	memset(table, 0, sizeof(*table));
}

}  // namespace gfxvk
#endif  // T6_VULKAN
