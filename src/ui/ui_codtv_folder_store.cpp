// ui/ui_codtv.cpp: the ordered JSON fields read by the Store's COD TV menu.
#define T6_SOURCE "ui/ui_codtv.cpp"
#if defined(T6_STORE) && !defined(T6_STORE_SP)

#include "ui/ui_codtv_store.h"
#include "json/json.h"
#include "t6_static.h"
#include "universal/dvar.h"
#include "universal/q_shared.h"
#include <string.h>

T6_STATIC int s_videoContentCount T6_AT("", "s_videoContentCount");
T6_STATIC codtvVideoContent_t s_videoContentPool[64] T6_AT("", "s_videoContentPool");
T6_STATIC int s_folderCount T6_AT("", "s_folderCount");
T6_STATIC codtvFolder_t s_folders[70] T6_AT("", "s_folders");
T6_STATIC int s_dwContentCount T6_AT("", "s_dwContentCount");
T6_STATIC codtvDWContent_t s_dwContentPool[64] T6_AT("", "s_dwContentPool");
extern const dvar_t *loc_language;
#undef T6_SOURCE
#define T6_SOURCE "stringed/stringed_hooks.cpp"
T6_STATIC languageInfo_t g_languages[16] T6_AT("", "g_languages");
#undef T6_SOURCE
#define T6_SOURCE "ui/ui_codtv.cpp"

static const char *LanguageAbbreviation()
{
	unsigned int language = Dvar_GetInt(loc_language);
	return g_languages[language < 16 ? language : 0].pszNameAbbr;
}

static const char *ReadString()
{
	jsmntok_t *token = JSMN_GetToken();
	return token && token->type == JSMN_STRING && token->val ? token->val->stringVal : nullptr;
}

// 007077D0 (1403EBF10). B0458: the postfix and the video's slot are appended without checking room.
bool UI_Codtv_ReadFolderContentVideo(codtvFolder_t *folder)
{
	codtvVideoContent_t *video = s_videoContentCount == 64 ? nullptr : &s_videoContentPool[s_videoContentCount++];
	if (!JSMN_GetKey("name"))
		return false;
	const char *name = JSMN_GetLocalizedString(LanguageAbbreviation());
	if (!name || !*name)
		return false;
	I_strncpyz(video->name, name, sizeof(video->name));
	if (!JSMN_GetKey("url"))
		return false;
	const char *url = ReadString();
	if (!url)
		return false;
	I_strncpyz(video->url, url, sizeof(video->url));
	if (JSMN_GetKey("postfix"))
	{
		strcat(video->url, "_");
		const char *postfix = JSMN_GetToken()->val->stringVal;
		char language[3];
		if (!I_stricmp(postfix, "$lang"))
		{
			I_strncpyz(language, LanguageAbbreviation(), sizeof(language));
			postfix = language;
		}
		strcat(video->url, postfix);
	}
	else
		JSMN_UnGetToken();

	folder->content[folder->contentCount++].videoContent = video;
	return true;
}

// 00707B80 (1403EC300). The optional image always clears the name. An absent key leaves the category alone.
bool UI_Codtv_ReadFolderImage(codtvFolder_t *folder)
{
	if (!folder)
		return false;
	memset(folder->imageName, 0, sizeof(folder->imageName));
	if (!JSMN_GetKey("imgCategory"))
	{
		JSMN_UnGetToken();
		return true;
	}
	const char *category = ReadString();
	if (!category)
		return false;
	folder->imageCategory = I_stricmp("material", category) ? CODTV_IMAGE_TYPE_INVALID : CODTV_IMAGE_TYPE_MATERIAL;
	if (folder->imageCategory != CODTV_IMAGE_TYPE_MATERIAL || !JSMN_GetKey("imgName"))
		return false;
	const char *name = ReadString();
	if (!name)
		return false;
	I_strncpyz(folder->imageName, name, sizeof(folder->imageName));
	return true;
}

struct codtvFilterMapping_t
{
	const char *filterName;
	void (*filterCallback)(codtvDWContent_t *);
};

// The last seven keys share one empty callback in the Store executables.
static void IgnoreStoreFilter(codtvDWContent_t *) {}

static const codtvFilterMapping_t s_codtvFilterMapping[] = {
	{"all", UI_Codtv_FilterAll}, {"self", UI_Codtv_FilterSelf}, {"otherplayer", UI_Codtv_FilterOtherPlayer},
	{"friends", UI_Codtv_FilterFriends}, {"pooled", UI_Codtv_FilterPooled}, {"user", UI_Codtv_FilterUser},
	{"films", UI_Codtv_FilterFilms}, {"clips", UI_Codtv_FilterClips}, {"screenshots", UI_Codtv_FilterScreenshots},
	{"customgames", UI_Codtv_FilterCustomGames}, {"emblems", UI_Codtv_FilterEmblems},
	{"bookmarked", UI_Codtv_FilterBookmarked}, {"victories", UI_Codtv_FilterVictories},
	{"highestrated", UI_Codtv_FilterHighestRated}, {"trending", UI_Codtv_FilterTrending},
	{"staffpick", UI_Codtv_FilterStaffPick}, {"clan", UI_Codtv_FilterClan}, {"leagueteam", UI_Codtv_FilterLeagueTeam},
	{"ingamestore", UI_Codtv_FilterIngameStore}, {"mappacks", IgnoreStoreFilter}, {"avatars", IgnoreStoreFilter},
	{"themes", IgnoreStoreFilter}, {"storagepacks", IgnoreStoreFilter}, {"weaponpacks", IgnoreStoreFilter},
	{"callingcardpacks", IgnoreStoreFilter}, {"ghosts", IgnoreStoreFilter}
};

// 00707600, inlined. Failed reads still consume a pool entry (B0457).
static bool UI_Codtv_ReadFolderContentDW(codtvFolder_t *folder)
{
	if (s_dwContentCount == 64)
		return false;
	codtvDWContent_t *content = &s_dwContentPool[s_dwContentCount++];
	if (folder->contentCount > 0 || !JSMN_GetKey("filters"))
		return false;
	jsmntok_t *token = JSMN_GetToken();
	if (!token || token->type != JSMN_ARRAY)
		return false;
	*content = {FILESHARE_LOCATION_INVALID, FILESHARE_CATEGORY_INVALID, FSH_PLAYERFILTER_INVALID, CODTV_DATAFILTER_INVALID};
	for (int i = 0; i < token->size; ++i)
	{
		const char *filter = ReadString();
		if (!filter)
			return false;
		const codtvFilterMapping_t *match = nullptr;
		for (const auto &mapping : s_codtvFilterMapping)
			if (!I_stricmp(mapping.filterName, filter))
			{
				match = &mapping;
				break;
			}
		if (!match)
			return false;
		match->filterCallback(content);
	}
	if (content->category == FILESHARE_CATEGORY_INVALID || content->source == FILESHARE_LOCATION_INVALID)
		return false;
	folder->content[folder->contentCount++].dwContent = content;
	return true;
}

static codtvType_e UI_Codtv_GetType(const char *type)
{
	if (!I_stricmp("folder", type))
		return CODTV_TYPE_FOLDER;
	if (!I_stricmp("dwfolder", type))
		return CODTV_TYPE_DWFOLDER;
	if (!I_stricmp("videofolder", type))
		return CODTV_TYPE_VIDEOFOLDER;
	if (!I_stricmp("custombutton", type))
		return CODTV_TYPE_CUSTOMBUTTON;
	return CODTV_TYPE_INVALID;
}

// 00707E20 (1403EC480). The caller already consumed the opening object.
bool UI_Codtv_ReadFolder(codtvFolder_t *parent)
{
	if (s_folderCount == 70)
		return false;
	codtvFolder_t *folder = &s_folders[s_folderCount];
	folder->index = s_folderCount++;  // B0457
	folder->parentIndex = parent ? parent->index : -1;
	if (JSMN_GetKey("ref"))
	{
		const char *ref = ReadString();
		if (!ref)
			return false;
		I_strncpyz(folder->ref, ref, sizeof(folder->ref));
	}
	else
		JSMN_UnGetToken();

	if (!JSMN_GetKey("name"))
		return false;
	const char *name = JSMN_GetLocalizedString(LanguageAbbreviation());
	if (!name)
		return false;
	I_strncpyz(folder->name, name, sizeof(folder->name));
	if (!JSMN_GetKey("type"))
		return false;
	const char *type = ReadString();
	if (!type)
		return false;
	const codtvType_e folderType = UI_Codtv_GetType(type);
	if (folderType == CODTV_TYPE_INVALID)
		return false;
	folder->type = folderType;
	if (!UI_Codtv_ReadFolderImage(folder))
		return false;

	if (folder->type == CODTV_TYPE_DWFOLDER)
		return UI_Codtv_ReadFolderContentDW(folder);
	if (folder->type == CODTV_TYPE_CUSTOMBUTTON)
	{
		if (!JSMN_GetKey("action"))
			return false;
		const char *action = ReadString();
		if (!action)
			return false;
		I_strncpyz(folder->customAction, action, sizeof(folder->customAction));
		return true;
	}

	if (!JSMN_GetKey("content"))
		return false;
	jsmntok_t *token = JSMN_GetToken();
	if (!token)
		return false;
	int count;
	if (token->type == JSMN_ARRAY)
		count = token->size;
	else if (token->type == JSMN_OBJECT)
	{
		count = 1;
		JSMN_UnGetToken();
	}
	else
		return false;
	for (int i = 0; i < count; ++i)
	{
		token = JSMN_GetToken();
		if (!token || token->type != JSMN_OBJECT)
			return false;
		if (folder->type == CODTV_TYPE_FOLDER ? !UI_Codtv_ReadFolder(folder) : !UI_Codtv_ReadFolderContentVideo(folder))
			return false;
	}
	return true;
}
#endif
