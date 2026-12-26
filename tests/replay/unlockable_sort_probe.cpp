#include "bgame/bg_unlockables_store.h"

bool BG_UnlockablesIsGrenadeOrEquipment(itemInfo_t *item);
bool BG_UnlockablesIsPrimaryOrSecondary(itemInfo_t *item);
int BG_UnlockablesCompareGunLevelRows(const void *a, const void *b);

using Compare = int (__attribute__((ms_abi)) *)(const void *, const void *);
using CheckSlot = bool (__attribute__((ms_abi)) *)(itemInfo_t *);

extern "C" int CheckSort(Compare sort, CheckSlot equipment, CheckSlot weapon, Compare gunLevel)
{
	itemInfo_t a = {}, b = {};
	itemInfo_t *left = &a, *right = &b;
	gunLevelRow_t first = {}, second = {};
	unsigned random = 0xA154;
	auto next = [&]() { return random = random * 1664525u + 1013904223u; };
	for (int seed = 0; seed < 1024; ++seed)
	{
		a.index = next();
		b.index = seed & 2 ? next() : a.index;
		a.sortKey = next();
		b.sortKey = seed & 1 ? next() : a.sortKey;
		a.loadoutSlot = static_cast<loadoutSlot_t>(seed % (LOADOUTSLOT_COUNT + 2) - 1);
		first.itemIndex = next();
		second.itemIndex = seed & 1 ? first.itemIndex : next();
		first.rankID = next();
		second.rankID = seed & 2 ? next() : first.rankID;
		if (sort(&left, &right) != BG_UnlockablesCompareItemsBySortKey(&left, &right))
			return 1;
		if (equipment(&a) != BG_UnlockablesIsGrenadeOrEquipment(&a))
			return 2;
		if (weapon(&a) != BG_UnlockablesIsPrimaryOrSecondary(&a))
			return 3;
		if (gunLevel(&first, &second) != BG_UnlockablesCompareGunLevelRows(&first, &second))
			return 4;
	}
	return 0;
}
