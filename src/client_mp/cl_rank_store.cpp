// client_mp/cl_rank.cpp (CoDMPServer_PC: cl_rank.obj), the Store build's functions.
#ifdef T6_STORE
#define T6_SOURCE "client_mp/cl_rank.cpp"

#include <stdlib.h>

#include "live/live_stats_store.h"
#include "t6_static.h"
#include "universal/com_stringtable_store.h"

enum { MAX_RANKS = 96, CORE_TABLE_RANKICON = 9 };

struct rankData_t
{
	int minxp[MAX_RANKS];
	int maxxp[MAX_RANKS];
	int rankId[MAX_RANKS];
	unsigned char unlocks[MAX_RANKS][20];
	int topRow;
	bool isValid;
};
static_assert(sizeof(rankData_t) == 0xC08, "rankData_t");

T6_STATIC rankData_t s_rankData T6_AT("", "s_rankData");
T6_STATIC int s_maxprestige T6_AT("", "s_maxprestige");
extern const char *s_coreAssetNames[];
extern const StringTable *s_coreAssets[];

// 0050F520  client_mp/cl_rank.cpp:200 (1401BBFE0): the highest prestige, from mp/rankicontable.csv
extern "C" int CL_GetMaxPrestige()
{
	if (!s_maxprestige)
	{
		if (!s_coreAssets[CORE_TABLE_RANKICON])  // StringTable_GetCoreAsset, inlined
			StringTable_GetAsset(s_coreAssetNames[CORE_TABLE_RANKICON], &s_coreAssets[CORE_TABLE_RANKICON]);
		s_maxprestige = atoi(StringTable_Lookup(s_coreAssets[CORE_TABLE_RANKICON], 0, "maxprestige", 1));
	}
	return s_maxprestige;
}

// 0050F630  client_mp/cl_rank.cpp:257 (1401BC080): the rank this much XP gives
int CL_GetRankForXp(int xp)
{
	if (!s_rankData.isValid)
		return 0;
	int bottomrow = 0;
	int toprow = s_rankData.topRow;
	int middle = s_rankData.topRow / 2;
	while (bottomrow < toprow)
	{
		if (xp < s_rankData.minxp[middle])
			toprow = middle - 1;
		else if (xp >= s_rankData.maxxp[middle])
			bottomrow = middle + 1;
		else
			break;
		middle = (toprow - bottomrow) / 2 + bottomrow;
	}
	return s_rankData.rankId[middle];
}
#endif
