// ui/ui_codtv.cpp: UI_Codtv_ReadFolder applies the filters in order to the same dwfolder.
#define T6_SOURCE "ui/ui_codtv.cpp"
#if defined(T6_STORE) && !defined(T6_STORE_SP)

#include "ui/ui_codtv_store.h"

#ifdef T6_STORE_ZM
static const fileshareCategory_e film = FILESHARE_CATEGORY_FILM_ZM;
static const fileshareCategory_e clip = FILESHARE_CATEGORY_CLIP_ZM;
static const fileshareCategory_e screenshot = FILESHARE_CATEGORY_SCREENSHOT_ZM;
static const fileshareCategory_e customGame = FILESHARE_CATEGORY_CUSTOM_GAME_ZM;
#else
static const fileshareCategory_e film = FILESHARE_CATEGORY_FILM_MP;
static const fileshareCategory_e clip = FILESHARE_CATEGORY_CLIP_MP;
static const fileshareCategory_e screenshot = FILESHARE_CATEGORY_SCREENSHOT_MP;
static const fileshareCategory_e customGame = FILESHARE_CATEGORY_CUSTOM_GAME_MP;
#endif

void UI_Codtv_FilterAll(codtvDWContent_t *content) { content->playerFilter = FSH_PLAYERFILTER_ALL; }
void UI_Codtv_FilterSelf(codtvDWContent_t *content) { content->playerFilter = FSH_PLAYERFILTER_SELF; }
void UI_Codtv_FilterOtherPlayer(codtvDWContent_t *content) { content->playerFilter = FSH_PLAYERFILTER_OTHER; }
void UI_Codtv_FilterFriends(codtvDWContent_t *content) { content->playerFilter = FSH_PLAYERFILTER_FRIENDS; }

void UI_Codtv_FilterPooled(codtvDWContent_t *content)
{
	content->source = FILESHARE_LOCATION_POOLEDSTORAGE;
	content->category = film;
}

void UI_Codtv_FilterUser(codtvDWContent_t *content) { content->source = FILESHARE_LOCATION_USERSTORAGE; }
void UI_Codtv_FilterFilms(codtvDWContent_t *content) { content->category = film; }
void UI_Codtv_FilterClips(codtvDWContent_t *content) { content->category = clip; }
void UI_Codtv_FilterScreenshots(codtvDWContent_t *content) { content->category = screenshot; }
void UI_Codtv_FilterCustomGames(codtvDWContent_t *content) { content->category = customGame; }
void UI_Codtv_FilterEmblems(codtvDWContent_t *content) { content->category = FILESHARE_CATEGORY_EMBLEM; }
void UI_Codtv_FilterBookmarked(codtvDWContent_t *content) { content->dataFilter = CODTV_DATAFILTER_BOOKMARKS; }
void UI_Codtv_FilterVictories(codtvDWContent_t *content) { content->dataFilter = CODTV_DATAFILTER_VICTORIES; }

void UI_Codtv_FilterHighestRated(codtvDWContent_t *content)
{
	content->dataFilter = CODTV_DATAFILTER_HIGHEST_RATED;
	content->playerFilter = FSH_PLAYERFILTER_ALL;
	content->source = FILESHARE_LOCATION_USERSTORAGE;
}

void UI_Codtv_FilterTrending(codtvDWContent_t *content)
{
	content->dataFilter = CODTV_DATAFILTER_TRENDING;
	content->playerFilter = FSH_PLAYERFILTER_ALL;
	content->source = FILESHARE_LOCATION_USERSTORAGE;
}

void UI_Codtv_FilterStaffPick(codtvDWContent_t *content) { content->playerFilter = FSH_PLAYERFILTER_STAFF; }
void UI_Codtv_FilterClan(codtvDWContent_t *content) { content->playerFilter = FSH_PLAYERFILTER_CLAN; }
void UI_Codtv_FilterLeagueTeam(codtvDWContent_t *content) { content->playerFilter = FSH_PLAYERFILTER_LEAGUE; }

void UI_Codtv_FilterIngameStore(codtvDWContent_t *content)
{
	content->category = FILESHARE_CATEGORY_INGAMESTORE;
	content->dataFilter = CODTV_DATAFILTER_INGAMESTORE;
	content->source = FILESHARE_LOCATION_PUBLISHERSTORAGE;
}

#endif
