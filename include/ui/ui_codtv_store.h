#pragma once

// CoDMPServer_PC's codtvDWContent_t, also the four words changed by the Store dwfolder filters.
enum fileShareLocation : int
{
	FILESHARE_LOCATION_INVALID,
	FILESHARE_LOCATION_PUBLISHERSTORAGE,
	FILESHARE_LOCATION_USERSTORAGE,
	FILESHARE_LOCATION_POOLEDSTORAGE
};

enum fileshareCategory_e : int
{
	FILESHARE_CATEGORY_INVALID = -1,
	FILESHARE_CATEGORY_FILM_MP = 1,
	FILESHARE_CATEGORY_CLIP_MP = 2,
	FILESHARE_CATEGORY_SCREENSHOT_MP = 3,
	FILESHARE_CATEGORY_CUSTOM_GAME_MP = 5,
	FILESHARE_CATEGORY_EMBLEM = 6,
	FILESHARE_CATEGORY_FILM_ZM = 51,
	FILESHARE_CATEGORY_CLIP_ZM = 52,
	FILESHARE_CATEGORY_SCREENSHOT_ZM = 53,
	FILESHARE_CATEGORY_CUSTOM_GAME_ZM = 54,
	FILESHARE_CATEGORY_INGAMESTORE = 100
};

enum filesharePlayerFilter_e : int
{
	FSH_PLAYERFILTER_INVALID = -1,
	FSH_PLAYERFILTER_ALL,
	FSH_PLAYERFILTER_SELF,
	FSH_PLAYERFILTER_OTHER,
	FSH_PLAYERFILTER_FRIENDS,
	FSH_PLAYERFILTER_STAFF,
	FSH_PLAYERFILTER_CLAN,
	FSH_PLAYERFILTER_LEAGUE
};

enum fileshareDataFilter_e : int
{
	CODTV_DATAFILTER_INVALID,
	CODTV_DATAFILTER_BOOKMARKS,
	CODTV_DATAFILTER_VICTORIES,
	CODTV_DATAFILTER_HIGHEST_RATED,
	CODTV_DATAFILTER_TRENDING,
	CODTV_DATAFILTER_INGAMESTORE
};

struct codtvDWContent_t
{
	fileShareLocation source;
	fileshareCategory_e category;
	filesharePlayerFilter_e playerFilter;
	fileshareDataFilter_e dataFilter;
};
static_assert(sizeof(codtvDWContent_t) == 16 && __builtin_offsetof(codtvDWContent_t, category) == 4 &&
                  __builtin_offsetof(codtvDWContent_t, playerFilter) == 8 &&
                  __builtin_offsetof(codtvDWContent_t, dataFilter) == 12, "codtvDWContent_t");

void UI_Codtv_FilterAll(codtvDWContent_t *content);
void UI_Codtv_FilterSelf(codtvDWContent_t *content);
void UI_Codtv_FilterOtherPlayer(codtvDWContent_t *content);
void UI_Codtv_FilterFriends(codtvDWContent_t *content);
void UI_Codtv_FilterPooled(codtvDWContent_t *content);
void UI_Codtv_FilterUser(codtvDWContent_t *content);
void UI_Codtv_FilterFilms(codtvDWContent_t *content);
void UI_Codtv_FilterClips(codtvDWContent_t *content);
void UI_Codtv_FilterScreenshots(codtvDWContent_t *content);
void UI_Codtv_FilterCustomGames(codtvDWContent_t *content);
void UI_Codtv_FilterEmblems(codtvDWContent_t *content);
void UI_Codtv_FilterBookmarked(codtvDWContent_t *content);
void UI_Codtv_FilterVictories(codtvDWContent_t *content);
void UI_Codtv_FilterHighestRated(codtvDWContent_t *content);
void UI_Codtv_FilterTrending(codtvDWContent_t *content);
void UI_Codtv_FilterStaffPick(codtvDWContent_t *content);
void UI_Codtv_FilterClan(codtvDWContent_t *content);
void UI_Codtv_FilterLeagueTeam(codtvDWContent_t *content);
void UI_Codtv_FilterIngameStore(codtvDWContent_t *content);

enum codtvType_e : int
{
	CODTV_TYPE_INVALID = 1,
	CODTV_TYPE_FOLDER,
	CODTV_TYPE_DWFOLDER,
	CODTV_TYPE_VIDEOFOLDER,
	CODTV_TYPE_CUSTOMBUTTON,
	CODTV_TYPE_COUNT
};

enum codtvImageCategory_e : int
{
	CODTV_IMAGE_TYPE_INVALID = -1,
	CODTV_IMAGE_TYPE_MATERIAL
};

struct codtvVideoContent_t
{
	char url[128];
	char name[64];
};
static_assert(sizeof(codtvVideoContent_t) == 0xC0 && __builtin_offsetof(codtvVideoContent_t, name) == 0x80,
              "Store video entry");

union codtvContent_u
{
	codtvDWContent_t *dwContent;
	codtvVideoContent_t *videoContent;
};

struct codtvFolder_t
{
	int index;
	int parentIndex;
	char ref[16];
	char name[64];
	char customAction[32];
	codtvType_e type;
	char imageName[32];
	codtvImageCategory_e imageCategory;
	codtvContent_u content[32];
	int contentCount;
	unsigned long long userData;
};
static_assert(__builtin_offsetof(codtvFolder_t, type) == 0x78 && __builtin_offsetof(codtvFolder_t, imageName) == 0x7C &&
                  __builtin_offsetof(codtvFolder_t, imageCategory) == 0x9C &&
                  __builtin_offsetof(codtvFolder_t, content) == 0xA0 &&
                  __builtin_offsetof(codtvFolder_t, contentCount) == 0x1A0 && sizeof(codtvFolder_t) == 0x1B0,
              "Store codtvFolder_t");

struct languageInfo_t
{
	const char *pszName;
	const char *pszNameAbbr;
	int bPresent;
};
static_assert(sizeof(languageInfo_t) == 24, "Store languageInfo_t");

bool UI_Codtv_ReadFolderImage(codtvFolder_t *folder);
bool UI_Codtv_ReadFolderContentVideo(codtvFolder_t *folder);
bool UI_Codtv_ReadFolder(codtvFolder_t *parent);
