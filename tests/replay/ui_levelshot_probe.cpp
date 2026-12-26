#include "universal/q_shared.h"
#include "ui/ui_shared.h"
#include "gfx_d3d/r_draw_commands_store.h"
#include <cstdio>
#include <cstring>

#define MS __attribute__((ms_abi))

sharedUiInfo_t sharedUiInfo;
Material *store_defaultMaterial;
Material *UI_GetMapLevelshot(int);

static int handles[130];
static bool fail;
static int calls, registered;
extern "C" Material *MS Register(const char *name, int track, bool error, int wait)
{
	++calls;
	registered = -1;
	if (track != 3 || !error || wait != -1 || std::sscanf(name, "preview_%d", &registered) != 1)
		return nullptr;
	return fail ? nullptr : reinterpret_cast<Material *>(&handles[registered]);
}
Material *Material_RegisterHandle(const char *name, int track, bool error, int wait)
{
	return Register(name, track, error, wait);
}

extern "C" int CheckLevelshot(void *original, sharedUiInfo_t *info, Material **fallback, unsigned seed)
{
	*fallback = store_defaultMaterial = reinterpret_cast<Material *>(&handles[128]);
	sharedUiInfo.mapCount = seed % 129;
	const int index = int((seed * 71) % 133) - 2;
	fail = seed % 11 == 0;
	for (int i = 0; i < 128; ++i)
	{
		mapInfo &map = sharedUiInfo.mapList[i];
		map.levelshot = (i + seed) % 5 ? nullptr : reinterpret_cast<Material *>(&handles[129]);
		if ((i + seed) % 3)
			std::snprintf(map.levelshotName, sizeof(map.levelshotName), "preview_%d", i);
		else
			map.levelshotName[0] = 0;
	}
	info->mapCount = sharedUiInfo.mapCount;
	std::memcpy(info->mapList, sharedUiInfo.mapList, sizeof(info->mapList));
	auto get = (Material *(MS *)(int))original;
	calls = registered = 0;
	auto *first = get(index);
	auto *second = get(index);
	const int count = calls, name = registered;
	calls = registered = 0;
	return first != UI_GetMapLevelshot(index) || second != UI_GetMapLevelshot(index) || count != calls ||
	       registered != name || std::memcmp(info->mapList, sharedUiInfo.mapList, sizeof(info->mapList));
}
