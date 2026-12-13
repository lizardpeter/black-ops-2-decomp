// tests/vulkan/display_modes_runner.cpp: the Vulkan renderer's display mode lists (enhanced/include/enhanced/gfx_vk/
// vk_display_modes.h) on the host, for tests/vulkan/test_display_modes.py. Reads lists of modes on stdin, one list per
// line ("<capacity> <width>x<height>@<hz>[i] ..."), and writes for each: the modes kept (Select after SortUnique),
// then, for every size, its rates (Rates), as "kept: ..." and "rates WxH: ..." lines, then "end".
#include "enhanced/gfx_vk/vk_display_modes.h"

#include <stdio.h>
#include <string>
#include <sstream>
#include <vector>
#include <iostream>

using gfxvk::Win32DisplayMode;

int main()
{
	std::string line;
	while (std::getline(std::cin, line))
	{
		std::istringstream in(line);
		uint32_t capacity = 0;
		in >> capacity;
		std::vector<Win32DisplayMode> modes;
		std::string word;
		while (in >> word)
		{
			Win32DisplayMode mode = {};
			char scan = 0;
			const int got = sscanf(word.c_str(), "%ux%u@%u%c", &mode.width, &mode.height, &mode.refreshHz, &scan);
			if (got < 3)
				return 2;
			mode.interlaced = got == 4 && scan == 'i';
			modes.push_back(mode);
		}
		const uint32_t unique = gfxvk::DisplayModes_SortUnique(modes.data(), static_cast<uint32_t>(modes.size()));
		std::vector<Win32DisplayMode> kept(capacity + 1);
		const uint32_t count = gfxvk::DisplayModes_Select(modes.data(), unique, kept.data(), capacity);
		printf("kept:");
		for (uint32_t i = 0; i < count; ++i)
			printf(" %ux%u@%u%s", kept[i].width, kept[i].height, kept[i].refreshHz, kept[i].interlaced ? "i" : "");
		printf("\n");
		for (uint32_t i = 0; i < unique; ++i)
		{
			if (i > 0 && modes[i].width == modes[i - 1].width && modes[i].height == modes[i - 1].height)
				continue;
			uint32_t rates[64];
			const uint32_t n = gfxvk::DisplayModes_Rates(modes.data(), unique, modes[i].width, modes[i].height, rates, 64);
			printf("rates %ux%u:", modes[i].width, modes[i].height);
			for (uint32_t r = 0; r < n; ++r)
				printf(" %u", rates[r]);
			printf("\n");
		}
		printf("end\n");
		fflush(stdout);
	}
	return 0;
}
