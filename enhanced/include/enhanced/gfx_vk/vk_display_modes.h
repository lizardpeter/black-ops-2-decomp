// enhanced/include/enhanced/gfx_vk/vk_display_modes.h: the Vulkan renderer's display mode lists, without Windows: what
// vk_win32.cpp does with the modes EnumDisplaySettingsExA lists (sorting them, each once, choosing which fit
// dx.displayModes, the refresh rates at one size). Header-only so tests/vulkan/test_display_modes.py runs it on the host.
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

namespace gfxvk {

// A display mode Windows lists for a monitor, at 32 bits per pixel.
struct Win32DisplayMode
{
	uint32_t width;
	uint32_t height;
	uint32_t refreshHz;  // dmDisplayFrequency: 0 or 1 is the display's default
	bool interlaced;
};

// By width, height, refresh rate, progressive before interlaced
inline int DisplayModes_Compare(const void *a, const void *b)
{
	const Win32DisplayMode *x = static_cast<const Win32DisplayMode *>(a);
	const Win32DisplayMode *y = static_cast<const Win32DisplayMode *>(b);
	if (x->width != y->width)
		return x->width < y->width ? -1 : 1;
	if (x->height != y->height)
		return x->height < y->height ? -1 : 1;
	if (x->refreshHz != y->refreshHz)
		return x->refreshHz < y->refreshHz ? -1 : 1;
	return static_cast<int>(x->interlaced) - static_cast<int>(y->interlaced);
}

// Sorts the list (DisplayModes_Compare) and keeps each size, rate and scan once (Windows lists a mode again for each
// orientation and fixed output). Returns the new count.
inline uint32_t DisplayModes_SortUnique(Win32DisplayMode *modes, uint32_t count)
{
	if (count == 0)
		return 0;
	qsort(modes, count, sizeof(*modes), DisplayModes_Compare);
	uint32_t unique = 1;
	for (uint32_t i = 1; i < count; ++i)
		if (DisplayModes_Compare(&modes[i], &modes[unique - 1]) != 0)
			modes[unique++] = modes[i];
	return unique;
}

// At most `capacity` of a sorted, unique list (DisplayModes_SortUnique) into `out`, sorted. All of them when they fit;
// otherwise every size's highest rate, then every size's next highest, and so on, so no size is lost to its own
// rates while there is room (B0129: the original keeps the first 512 in DXGI's order, smallest sizes first, and loses
// the largest). Returns the count.
inline uint32_t DisplayModes_Select(const Win32DisplayMode *all, uint32_t count, Win32DisplayMode *out, uint32_t capacity)
{
	if (count <= capacity)
	{
		if (count != 0)
			memcpy(out, all, count * sizeof(*out));
		return count;
	}
	uint32_t kept = 0;
	for (uint32_t rank = 0; kept < capacity; ++rank)
	{
		bool any = false;
		for (uint32_t i = 0; i < count && kept < capacity; ++i)
		{
			// a mode's rank in its size: how many modes of the same size follow it (the rates rise within a size)
			uint32_t after = 0;
			while (i + after + 1 < count && all[i + after + 1].width == all[i].width && all[i + after + 1].height == all[i].height)
				++after;
			if (after == rank)
				out[kept++] = all[i];
			any = any || after >= rank;
		}
		if (!any)
			break;
	}
	qsort(out, kept, sizeof(*out), DisplayModes_Compare);
	return kept;
}

// The refresh rates a sorted list has at `width` x `height`, progressive only and not the default rate (0 or 1),
// highest first, each once, at most `capacity`. Returns the count.
inline uint32_t DisplayModes_Rates(const Win32DisplayMode *all, uint32_t count, uint32_t width, uint32_t height,
                                   uint32_t *rates, uint32_t capacity)
{
	uint32_t found = 0;
	for (uint32_t i = count; i-- > 0 && found < capacity;)
	{
		const Win32DisplayMode &mode = all[i];
		if (mode.width != width || mode.height != height || mode.interlaced || mode.refreshHz <= 1)
			continue;
		if (found == 0 || rates[found - 1] != mode.refreshHz)
			rates[found++] = mode.refreshHz;
	}
	return found;
}

}  // namespace gfxvk
