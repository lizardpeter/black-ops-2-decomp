// ui/ui_playlists.cpp (Store builds): the lists of matches the online playlists choose from
#define T6_SOURCE "ui/ui_playlists.cpp"
#ifdef T6_STORE

#include <stdlib.h>
#include <string.h>

#include "client_mp/party.h"
#include "live/live_stats_store.h"
#include "qcommon/com_gamemodes_store.h"
#include "universal/q_parse_store.h"
#include "universal/q_shared.h"

struct playlistGametype
{
	const char *scriptName;
	const char *internalName;
	const char *localizedName;
	const char *rules;
};
static_assert(sizeof(playlistGametype) == 0x20, "playlistGametype");

struct playlistEntry
{
	const char *mapname;
	const char *gametype;
	const char *startloc;
	int fullWeight;
	int remainingWeight;
	int ignore;
};
static_assert(sizeof(playlistEntry) == 0x28, "playlistEntry");

struct playlistInfo  // only what is used here is named
{
	const char *name;
	const char *description;
	const char *lockdescription;
	const char *iconName;
	const char *rules;
	int category;
	int baseEntry;  // its first in playlistEntries
	int numEntries;
	unsigned char unknown34[0x78 - 0x34];
};
static_assert(sizeof(playlistInfo) == 0x78, "playlistInfo");

struct liveMapInfo_t  // name made up
{
	const char *name;
	int unknown8;
	unsigned int mapSource;  // a bit of the content pack it is in
	unsigned char unknown10[8];
};
static_assert(sizeof(liveMapInfo_t) == 0x18, "liveMapInfo_t");

enum { MAX_PLAYLISTS = 200, MAX_PLAYLIST_GAMETYPES = 64, PLAYLIST_RULE_BUFFER_SIZE = 0x4000, LIVE_MAP_COUNT = 40 };
enum { MAX_PLAYLIST_HISTORY = 8 };
extern playlistInfo playlists[MAX_PLAYLISTS];
extern playlistEntry playlistEntries[];
extern playlistEntry s_defaultPlaylistEntry;  // name made up: what an entry that isn't there reads as
extern playlistGametype gametypes[MAX_PLAYLIST_GAMETYPES];
extern char s_playlistRuleBuffer[PLAYLIST_RULE_BUFFER_SIZE];
extern int s_playlistRuleBufferUsed;
extern int s_playlistRuleBufferBase;
extern const liveMapInfo_t s_liveMaps[LIVE_MAP_COUNT];  // name made up
extern PartyData_s g_lobbyData;

extern const dvar_t *playlist_allowdevmaps;
extern const dvar_t *party_linearMapCycle;
extern const dvar_t *party_linearMapCycleRandom;

extern "C" int rand(void);
int Live_GetMapIndex(const char *mapname);
int Playlist_GetPlaylistId();  // name made up: s_playlistId, or the first with entries when that one has none
void Playlist_UpdateIgnoredEntries(int playlistId, PartyData_s *party);  // name made up: by the players' number

// 00719D20  ui/ui_playlists.cpp:209 (14040AD50)
const char *Playlist_GetPlaylistFilename()
{
	return Com_SessionMode_IsMode(SESSIONMODE_ZOMBIES) ? "playlists_zm.info" : "playlists_mp.info";
}

// 00719EC0  ui/ui_playlists.cpp:295 (14040AED0): adds one rule and a ; to the rules that start at base
bool Playlist_AppendRules(const char *base, const char *rule)
{
	const int length = (int)strlen(rule);
	if (&s_playlistRuleBuffer[s_playlistRuleBufferBase] != base)
	{
		Com_Error(ERR_FATAL, "ERROR: rule buffer de-sync for new rule '%s', line %d\n", rule, Com_GetCurrentParseLine());
		return false;
	}
	if (s_playlistRuleBufferUsed + length + 2 > PLAYLIST_RULE_BUFFER_SIZE)
	{
		Com_Error(ERR_FATAL, "ERROR: Playlist rule string '%s' overflows playlist rule string buffer, line %d\n", rule,
		          Com_GetCurrentParseLine());
		return false;
	}
	strcpy(&s_playlistRuleBuffer[s_playlistRuleBufferUsed], rule);
	s_playlistRuleBufferUsed += length;
	s_playlistRuleBuffer[s_playlistRuleBufferUsed] = ';';
	s_playlistRuleBuffer[s_playlistRuleBufferUsed + 1] = '\0';
	++s_playlistRuleBufferUsed;
	return true;
}

// ui/ui_playlists.cpp (140410A00)
int Playlist_GetNumEntries(int playlistId)
{
	return (unsigned int)playlistId < MAX_PLAYLISTS ? playlists[playlistId].numEntries : 0;
}

// ui/ui_playlists.cpp (inlined)
static inline playlistEntry *Playlist_GetEntry(int playlistId, int entry)
{
	if ((unsigned int)playlistId >= MAX_PLAYLISTS || playlists[playlistId].numEntries <= 0 || entry < 0 ||
	    entry >= playlists[playlistId].numEntries)
		return &s_defaultPlaylistEntry;
	return &playlistEntries[playlists[playlistId].baseEntry + entry];
}

// 00523470  client_mp/partyhost.cpp:1553 (inlined): everybody in the lobby has the map
static inline bool PartyHost_MapIsAcceptable(const PartyData_s *party, const char *mapname)
{
	const int mapIndex = Live_GetMapIndex(mapname);
	return (unsigned int)mapIndex < LIVE_MAP_COUNT && !(s_liveMaps[mapIndex].mapSource & ~party->mapPackFlags);
}

static inline bool Playlist_EntryCounts(const playlistEntry *entry)
{
	return !entry->ignore &&
	       (PartyHost_MapIsAcceptable(&g_lobbyData, entry->mapname) || Store_DvarGetBool(playlist_allowdevmaps));
}

// 0071A890  ui/ui_playlists.cpp:2296 (1404114D0)
void Playlist_ResetWeights(int playlistId)
{
	for (int entry = 0; entry < Playlist_GetNumEntries(playlistId); ++entry)
	{
		playlistEntry *playlistEntryPtr = Playlist_GetEntry(playlistId, entry);
		if (!playlistEntryPtr->ignore)
			playlistEntryPtr->remainingWeight = playlistEntryPtr->fullWeight;
	}
}

// 0071A900  ui/ui_playlists.cpp:2312 (1404115C0)
int Playlist_CalcTotalWeights(int playlistId, int lastSelection, int lastToLastSelection)
{
	int weight = 0;
	for (int entry = 0; entry < Playlist_GetNumEntries(playlistId); ++entry)
	{
		if (entry == lastSelection || entry == lastToLastSelection)
			continue;
		const playlistEntry *playlistEntryPtr = Playlist_GetEntry(playlistId, entry);
		if (Playlist_EntryCounts(playlistEntryPtr))
			weight += playlistEntryPtr->remainingWeight;
	}
	return weight;
}

// 0071A9C0  ui/ui_playlists.cpp:2341 (1404116E0)
int Playlist_FindEntryByWeight(int playlistId, int selectedWeight, int lastSelection, int lastToLastSelection)
{
	int weight = 0;
	for (int entry = 0; entry < Playlist_GetNumEntries(playlistId); ++entry)
	{
		if (entry == lastSelection || entry == lastToLastSelection)
			continue;
		const playlistEntry *playlistEntryPtr = Playlist_GetEntry(playlistId, entry);
		if (!Playlist_EntryCounts(playlistEntryPtr))
			continue;
		weight += playlistEntryPtr->remainingWeight;
		if (selectedWeight < weight)
			return entry;
	}
	if (!Playlist_CalcTotalWeights(playlistId, lastSelection, lastToLastSelection))
		return 0;
	Com_Error(ERR_DROP, "Invalid selectedWeight of %i for playlist %i, total weight for this playlist is %i",
	          selectedWeight, playlistId, Playlist_CalcTotalWeights(playlistId, lastSelection, lastToLastSelection));
	return weight;
}

// 0071AAC0  ui/ui_playlists.cpp:2374 (140411850)
playlistGametype *Playlist_FindGametype(const char *gametypeInternalName)
{
	for (int i = 0; i < MAX_PLAYLIST_GAMETYPES; ++i)
	{
		if (gametypes[i].internalName && !I_stricmp(gametypes[i].internalName, gametypeInternalName))
			return &gametypes[i];
	}
	Com_Error(ERR_DROP, "Unknown gametype name '%s' in playlist.\n", gametypeInternalName);
	return nullptr;
}

// a weight below the total: rand() gives 15 bits
static inline int RandomWeight(int totalWeight)
{
	return (int)((unsigned long long)((long long)rand() * totalWeight) >> 15);
}

// ui/ui_playlists.cpp (inlined): the entry is less likely the next time
static inline void Playlist_MarkEntryPlayed(int playlistId, int entry)
{
	playlistEntry *playlistEntryPtr = Playlist_GetEntry(playlistId, entry);
	if (playlistEntryPtr->remainingWeight)
		--playlistEntryPtr->remainingWeight;
}

// 0071D570  ui/ui_playlists.cpp (1404118E0): not one of the last two, unless the maps go round in order
int Playlist_ChooseEntry(ControllerIndex_t, int lastSelection, int lastToLastSelection)
{
	const int playlistId = Playlist_GetPlaylistId();
	if ((unsigned int)playlistId >= MAX_PLAYLISTS || !playlists[playlistId].numEntries)
	{
		Com_Error(ERR_DROP, "Playlist %s has no entries\n", playlists[playlistId].name);
		return -1;
	}
	int totalWeight = Playlist_CalcTotalWeights(playlistId, lastSelection, lastToLastSelection);
	if (!totalWeight)
	{
		Playlist_ResetWeights(playlistId);
		totalWeight = Playlist_CalcTotalWeights(playlistId, lastSelection, lastToLastSelection);
	}
	int entry;
	if ((Store_DvarGetBool(party_linearMapCycle) || Store_DvarGetBool(party_linearMapCycleRandom)) &&
	    lastSelection >= 0 && lastSelection < playlists[playlistId].numEntries)
		entry = lastSelection == playlists[playlistId].numEntries - 1 ? 0 : lastSelection + 1;
	else if (Store_DvarGetBool(party_linearMapCycle) && !Store_DvarGetBool(party_linearMapCycleRandom))
		entry = 0;
	else
		entry = Playlist_FindEntryByWeight(playlistId, RandomWeight(totalWeight), lastSelection, lastToLastSelection);
	Playlist_MarkEntryPlayed(playlistId, entry);
	return entry;
}

// 0071D730  ui/ui_playlists.cpp:2494 (1401D6B80): the Store's takes the lobby for the party. A league match asks
// nobody's history.
int Playlist_ChooseEntry()
{
	if (!Com_GameMode_IsMode(GAMEMODE_LEAGUE_MATCH))
	{
		const int position = g_lobbyData.playlistHistoryPos;
		const int previous = position ? (position - 1) % MAX_PLAYLIST_HISTORY : MAX_PLAYLIST_HISTORY - 1;
		return Playlist_ChooseEntry((ControllerIndex_t)position, g_lobbyData.playlistHistory[position],
		                            g_lobbyData.playlistHistory[previous]);
	}
	const int playlistId = Playlist_GetPlaylistId();
	if ((unsigned int)playlistId >= MAX_PLAYLISTS || !playlists[playlistId].numEntries)
	{
		Com_Error(ERR_DROP, "Playlist %s has no entries\n", playlists[playlistId].name);
		return -1;
	}
	Playlist_UpdateIgnoredEntries(playlistId, &g_lobbyData);
	const int totalWeight = Playlist_CalcTotalWeights(playlistId, -1, -1);
	const int entry = Playlist_FindEntryByWeight(playlistId, RandomWeight(totalWeight), -1, -1);
	Playlist_MarkEntryPlayed(playlistId, entry);
	return entry;
}

extern const dvar_t *playlist_entry;
extern const dvar_t *tu2_partyCheckRulesAlways;
extern const dvar_t *tu2_partyCheckRulesOnSetup;
const dvar_t *_Dvar_RegisterBool(const char *dvarName, bool value, unsigned int flags, const char *description);
const dvar_t *_Dvar_RegisterInt(const char *dvarName, int value, int min, int max, unsigned int flags,
                                const char *description);
const dvar_t *_Dvar_RegisterString(const char *dvarName, const char *value, unsigned int flags);

// 0071AF10  ui/ui_playlists.cpp:3217 (1404132B0): the Store keeps no texts for them
void Playlist_RegisterDvars()
{
	party_linearMapCycle = _Dvar_RegisterBool("party_linearMapCycle", false, 0, "");
	party_linearMapCycleRandom = _Dvar_RegisterBool("party_linearMapCycleRandom", false, 0, "");
	_Dvar_RegisterBool("playlist_enabled", false, 0x14, "");
	_Dvar_RegisterInt("playlist_next", 1, 1, MAX_PLAYLISTS, 0, "");
	playlist_entry = _Dvar_RegisterInt("playlist_entry", 0, 0, 0x2000, 4, "");
	_Dvar_RegisterString("playlist_excludeMap", "", 0);
	_Dvar_RegisterString("playlist_excludeGametype", "", 0);
	_Dvar_RegisterString("playlist_excludeGametypeMap", "", 0);
	playlist_allowdevmaps = _Dvar_RegisterBool("playlist_allowdevmaps", false, 0x20000, "");
	tu2_partyCheckRulesAlways = _Dvar_RegisterBool("tu2_partyCheckRulesAlways", true, 0x20000, "");
	tu2_partyCheckRulesOnSetup = _Dvar_RegisterBool("tu2_partyCheckRulesOnSetup", true, 0x20000, "");
}
#endif
