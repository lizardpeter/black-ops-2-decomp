// enhanced/include/enhanced/gfx_vk/sweep_table.h: removing entries from an open-addressed table with linear probing, in
// place (the pipeline tables of the Vulkan and Direct3D 12 renderers).
#pragma once
#include <stdint.h>
#include <string.h>

namespace gfx {

// An entry has `desc`, and is in use when `pipeline` or `failed` is set. Each one `alive` says no to is given to `destroy`
// and its place closed: the entries after it, up to the next free place, that a lookup would no longer reach past the gap
// move back into it. `size` a power of two. How many went.
template <class Entry, class Alive, class Hash, class Destroy>
uint32_t SweepTable(Entry *entries, uint32_t size, uint32_t *count, Alive alive, Hash hash, Destroy destroy)
{
	const auto used = [](const Entry &entry) { return entry.pipeline != nullptr || entry.failed; };
	const uint32_t mask = size - 1;
	uint32_t removed = 0;
	for (uint32_t i = 0; i < size; ++i)
	{
		// (what moves into place i has not been looked at)
		while (used(entries[i]) && !alive(entries[i].desc))
		{
			destroy(entries[i]);
			uint32_t gap = i;
			for (uint32_t next = (gap + 1) & mask; next != i && used(entries[next]); next = (next + 1) & mask)
			{
				const uint32_t home = static_cast<uint32_t>(hash(entries[next].desc)) & mask;
				// it may move if its home isn't after the gap: its distance from home reaches at least as far
				if (((next - home) & mask) >= ((next - gap) & mask))
				{
					entries[gap] = entries[next];
					gap = next;
				}
			}
			memset(&entries[gap], 0, sizeof(entries[gap]));
			++removed;
		}
	}
	*count -= removed;
	return removed;
}

}  // namespace gfx
