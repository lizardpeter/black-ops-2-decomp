// bgame/bg_faction.cpp (Store builds): which faction plays a team on a map, and its color, from two string tables.
// MP only so far: Zombies reads zm/ tables.
#if defined(T6_STORE) && !defined(T6_STORE_ZM)

#include <stdlib.h>

#include "client/cl_parse.h"
#include "universal/com_stringtable_store.h"

enum GameTypeSettingsType
{
	GAMETYPE_SETTINGS_TEAM_COUNT = 4,
};
unsigned int Com_GametypeSettings_GetUInt(GameTypeSettingsType setting);

extern const char *s_teamNames[TEAM_NUM_TEAMS];

// 0040FEC0  bgame/bg_faction.cpp:155 (1400B3BD0)
// With two teams the map says who they are (the "default" row for a map the table lacks). A map row that isn't there
// reads as "". The other teams go by the faction table's team name; team isn't checked against s_teamNames.
const char *BG_GetFactionForTeam(team_t team, const char *mapName)
{
	const StringTable *factionTable;
	if (Com_GametypeSettings_GetUInt(GAMETYPE_SETTINGS_TEAM_COUNT) <= 2 && (team == TEAM_ALLIES || team == TEAM_AXIS))
	{
		StringTable_GetAsset("mp/mapsTable.csv", &factionTable);
		int row = StringTable_LookupRowNumForValue(factionTable, 0, mapName);
		if (row == -1)
			row = StringTable_LookupRowNumForValue(factionTable, 0, "default");
		return StringTable_GetColumnValueForRow(factionTable, row, team == TEAM_ALLIES ? 1 : 2);
	}
	const char *teamName = s_teamNames[team];
	StringTable_GetAsset("mp/factiontable.csv", &factionTable);
	return StringTable_Lookup(factionTable, 1, teamName, 0);
}

// 0040FFF0  bgame/bg_faction.cpp:206 (1400B3D20)
bool BG_GetFactionColor(const char *factionName, vec4_t &out)
{
	const StringTable *factionTable;
	StringTable_GetAsset("mp/factiontable.csv", &factionTable);
	const int row = StringTable_LookupRowNumForValue(factionTable, 0, factionName);
	if (row < 0)
		return false;
	out.v[0] = (float)atoi(StringTable_GetColumnValueForRow(factionTable, row, 2)) * (1.0f / 255.0f);
	out.v[1] = (float)atoi(StringTable_GetColumnValueForRow(factionTable, row, 3)) * (1.0f / 255.0f);
	out.v[2] = (float)atoi(StringTable_GetColumnValueForRow(factionTable, row, 4)) * (1.0f / 255.0f);
	out.v[3] = 1.0f;
	return true;
}
#endif
