// database/db_registry.cpp, enhanced (P0152; Store ZM): the unreleased Zombies maps' files count for more than patch_zm.
//
// When two zones have an asset of the same name, the one of the zone with the higher priority is used, and the
// priority comes from the flag the zone was loaded with. patch_zm (flag 2, 0x41) is above a map pack's load zone
// (0x80, 0x36) and a map (0x8000, 0x39), since the game's own patch is newer than those. For the unreleased pack it is
// the other way round: patch_zm knows nothing of its maps, and what the pack and the maps have in common with it (the
// tables of maps and start locations, a few scripts) is theirs because they need their own (B0208).
#if defined(T6_STORE) && defined(T6_STORE_ZM)
#include <string.h>

// Store ZM 143D4D2A0; the first is not used
struct XZoneName
{
	char name[0x40];
	unsigned int flags;
	int size;
	int state;  // 3: loaded, and its assets have taken their places
};
static_assert(sizeof(XZoneName) == 0x4C, "XZoneName");
constexpr int zoneNameCount = 66;
extern "C" XZoneName g_zoneNames[zoneNameCount];

// The loaded zones, in the order they were loaded (Store ZM 143C69060, their number 143C6903C)
struct XZone
{
	unsigned short nameIndex;
	unsigned int flags;
	void *blocks[16];
};
static_assert(sizeof(XZone) == 0x88, "XZone");
extern "C" XZone g_zones[zoneNameCount];
extern "C" int g_zoneCount;

namespace
{
constexpr int patchPriority = 0x41, abovePatch = 0x42;  // 0x42 is for flag 0x20000000, which Zombies doesn't use
constexpr unsigned int zoneFlagsMask = 0x3FFFFFFF;

bool IsPackMap(const char *name)
{
	static const char *const maps[] = {"zm_prototype", "zm_asylum", "zm_sumpf", "zm_factory", "zm_theater",
	                                   "zm_pentagon", "zm_cosmodrome", "zm_temple", "zm_moon"};
	for (const char *map : maps)
		if (!strcmp(name, map))
			return true;
	return false;
}

bool IsPackMapLoaded()
{
	for (const XZoneName &zone : g_zoneNames)
		if ((zone.flags & zoneFlagsMask) == 0x8000 && IsPackMap(zone.name))
			return true;
	return false;
}

// common_zm has the load zones' flag too, so for that one the zone whose turn it is counts, the last loaded.
// Priorities are compared as an asset is linked, and again as its zone is finished (DB_PostLoadXZone, Store ZM
// 140214FB0), which DB_LoadXAssets does for what was loaded before ahead of the next zones (140215B62).
bool IsPackLoading()
{
	return g_zoneCount > 0 && !strcmp(g_zoneNames[g_zones[g_zoneCount - 1].nameIndex].name, "dlc5_load_zm");
}
}  // namespace

bool DB_IsZoneFinished(const char *name)
{
	for (const XZoneName &zone : g_zoneNames)
		if (zone.state == 3 && !strcmp(zone.name, name))
			return true;
	return false;
}

// Store ZM 140214510, MP 140212970
int DB_GetZonePriority(int flag)
{
	switch (flag)
	{
	case 0x1: return 0x33;
	case 0x2: return patchPriority;
	case 0x4: return 7;
	case 0x8: return 0x34;
	case 0x10: return 1;
	case 0x20: return 0x35;
	case 0x40: return 0x43;
	case 0x80: return IsPackLoading() ? abovePatch : 0x36;
	case 0x100: return 0x37;
	case 0x200: return 2;
	case 0x400: return 0x32;
	case 0x1000: return 0x38;
	case 0x2000: return 3;
	case 0x4000: return 0x3A;
	case 0x8000: return IsPackMapLoaded() ? abovePatch : 0x39;
	case 0x10000: return 4;
	case 0x20000: return 0x3C;
	case 0x40000: return 0x3B;
	case 0x80000: return 5;
	case 0x100000: return 0x3F;
	case 0x200000: return 0x40;
	case 0x1000000: return 0x44;
	case 0x2000000: return 0x3D;
	case 0x4000000: return 6;
	case 0x8000000: return 0x3E;
	case 0x20000000: return 0x42;
	}
	return 0;
}
#endif
