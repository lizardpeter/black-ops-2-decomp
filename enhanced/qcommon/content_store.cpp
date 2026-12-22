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
// and start location tables, names and pictures take the place of patch_zm's (a pack's zone ranks above it, 140212970
// in Store MP). docs/enhanced-build.md, "The unreleased Zombies maps", has the files.
#if defined(T6_STORE) && defined(T6_STORE_ZM)
#include <string.h>

bool Com_IsDedicatedServer();
bool Content_GameHasFile(const wchar_t *path);  // enhanced/win32/win_gdk_content.cpp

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
		Register(packDlc5, true);
}
#endif
