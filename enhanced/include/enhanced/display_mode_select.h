// enhanced/include/enhanced/display_mode_select.h: which of a monitor's display modes fit a fixed-size list, for both
// renderers (B0129). Header-only and free of Windows, so the host tests run it.
#pragma once
#include <stdint.h>

// At most `capacity` of `count` modes, sorted by size and, within a size, by rising refresh rate (so a size's modes are
// adjacent and its highest rate last), into `out`, for a list that can't hold them all: every size's highest rate,
// then every size's next highest, and so on, so no size is lost to the rates of others while there is room. The
// modes come out in the order they were taken (sort them again if order matters). `sameSize(a, b)` says whether two
// modes have the same width and height. Returns the count.
template <class Mode, class SameSize>
uint32_t DisplayModes_TakeBySize(const Mode *all, uint32_t count, Mode *out, uint32_t capacity, SameSize sameSize)
{
	uint32_t kept = 0;
	for (uint32_t rank = 0; kept < capacity; ++rank)
	{
		bool any = false;
		for (uint32_t i = 0; i < count && kept < capacity; ++i)
		{
			// a mode's rank in its size: how many modes of the same size follow it (the rates rise within a size)
			uint32_t after = 0;
			while (i + after + 1 < count && sameSize(all[i + after + 1], all[i]))
				++after;
			if (after == rank)
				out[kept++] = all[i];
			any = any || after >= rank;
		}
		if (!any)
			break;
	}
	return kept;
}
