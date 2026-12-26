// qcommon/content.cpp, enhanced (P0150; Store ZM): the unreleased Zombies map pack ("DLC 5") is registered when the
// player has its files.
//
// Content_Init (Store ZM 1406F2EC2) makes a row for every map pack: its flag, its name, and whether the player owns it
// and has it installed. Everything else asks the rows: which <pack>_load_zm zones to load at start-up (1402157D7), which
// maps the menus and lobbies offer. The Zombies exe still has all it needs for DLC 5 (flag 0x100, MENU_DLC5_MAPS,
// "dlc5"), but Content_Init goes from DLC 4 to the next pack and never registers it.
//
// Here DLC 5 is registered right after DLC 4 when zone\all\dlc5_load_zm.ff is in the game's folder. It was never sold,
// so the files are what decides, not the Season Pass. The rest is the game's own code: it loads dlc5_load_zm, whose map
// and start location tables, names and pictures take the place of patch_zm's (P0152). docs/enhanced-build.md, "The
// unreleased Zombies maps", has the files.
#if defined(T6_STORE) && defined(T6_STORE_ZM)
#include "client/client.h"

#include <string.h>

bool Com_IsDedicatedServer();
bool Content_GameHasFile(const wchar_t *path);  // enhanced/win32/win_gdk_content.cpp
bool DB_IsZoneFinished(const char *name);       // enhanced/database/db_zone_priority.cpp
void Cbuf_InsertText(LocalClientNum_t localClientNum, const char *text);
extern struct lua_State *LUI_luaVM;

// What the exe knows of each pack (Store ZM 140A51DB0)
struct ContentPackInfo
{
	char name[0x80];
	const char *zone;  // "dlc5": its zone is dlc5_load_zm
	unsigned int flag;
	int kind;  // 8: always owned and installed
	bool loaded;
};
static_assert(sizeof(ContentPackInfo) == 0x98, "ContentPackInfo");

// A registered pack (Store ZM 143F7FED0)
struct ContentPack
{
	unsigned int flag;
	char name[0x114];  // empty: a free row
	bool installed;
	bool owned;
};
static_assert(sizeof(ContentPack) == 0x11C, "ContentPack");
static_assert(__builtin_offsetof(ContentPack, installed) == 0x118, "ContentPack::installed");

constexpr int contentPackInfoCount = 11, contentPackCount = 48;
extern "C" ContentPackInfo s_contentPackInfo[contentPackInfoCount];
extern "C" ContentPack s_contentPacks[contentPackCount];
// by product: the game, the Season Pass, the Personalization Pack
extern "C" bool s_contentOwned[3];
extern "C" bool s_contentInstalled[3];

namespace
{
constexpr unsigned int packDlc4 = 0x80, packDlc5 = 0x100;
// the packs the Season Pass covers: DLC 0 to 5 and the two bonus packs
constexpr unsigned int packsInSeasonPass = 0x91FC;
constexpr int productSeasonPass = 1;

enum class PackState
{
	None,         // the player doesn't have it
	Registered,
	Loading,
	Listed
} packState;

void Register(unsigned int flag, bool present)
{
	const ContentPackInfo *info = nullptr;
	for (const ContentPackInfo &i : s_contentPackInfo)
		if (i.flag == flag)
			info = &i;
	if (!info || !(flag == 2 || (flag & packsInSeasonPass)))
		return;
	for (ContentPack &pack : s_contentPacks)
	{
		if (pack.name[0])
			continue;
		const bool always = present || flag == 2 || Com_IsDedicatedServer();
		pack.flag = flag;
		pack.installed = always || info->kind == 8 ||
			(s_contentOwned[productSeasonPass] && s_contentInstalled[productSeasonPass]);
		pack.owned = always || s_contentOwned[productSeasonPass];
		strcpy(pack.name, info->name);
		pack.name[0xFF] = 0;
		return;
	}
}
}  // namespace

// Store ZM 1406F2B90 (the name is ours). Content_Init calls it for DLC 4 and has it inlined for the others.
void Content_RegisterMapPack(unsigned int flag)
{
	Register(flag, false);
	if (flag == packDlc4 && Content_GameHasFile(L"zone\\all\\dlc5_load_zm.ff"))
	{
		Register(packDlc5, true);
		packState = PackState::Registered;
	}
}

bool Content_IsUnreleasedMap(const char *name)
{
	// This runs during zone priority checks as assets are linked. Official maps
	// share the prefix, so select the candidate by the first letter after it.
	if (name[0] != 'z' || name[1] != 'm' || name[2] != '_')
		return false;
	switch (name[3])
	{
	case 'a': return !strcmp(name, "zm_asylum");
	case 'c': return !strcmp(name, "zm_cosmodrome");
	case 'f': return !strcmp(name, "zm_factory");
	case 'm': return !strcmp(name, "zm_moon");
	case 'p': return !strcmp(name, name[4] == 'r' ? "zm_prototype" : "zm_pentagon");
	case 's': return !strcmp(name, "zm_sumpf");
	case 't': return !strcmp(name, name[4] == 'h' ? "zm_theater" : "zm_temple");
	default: return false;
	}
}

// Every frame (enhanced/qcommon/common.cpp). The game loads the packs' zones once common_zm is loaded, and the map menu
// has that loaded after it has made its list of maps. For the released packs this is no matter, since patch_zm lists
// their maps; this one's would only be there from the menu's second time on (B0213). So common_zm is asked for as
// soon as the menus are there, with the map menu's own command, and the maps are listed again when the pack is in.
void Content_UpdateUnreleasedPack()
{
	if (packState == PackState::Registered && LUI_luaVM)
	{
		Cbuf_InsertText(LOCAL_CLIENT_0, "loadcommonff");
		packState = PackState::Loading;
	}
	else if (packState == PackState::Loading && DB_IsZoneFinished("dlc5_load_zm"))
	{
		Cbuf_InsertText(LOCAL_CLIENT_0, "loadMaps");
		packState = PackState::Listed;
	}
}
#endif
