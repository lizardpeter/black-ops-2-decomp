// Compare the token cursor, allocation counts and every folder and pooled record after a Store COD TV read.
#include "ui/ui_codtv_store.h"
#include "json/json.h"
#include "universal/dvar.h"

#include <cstring>

const char *s_json;
jsmntok_t *s_tokens;
int s_currToken, s_numTokens;
jsmn_parser s_parser;
jsmnVal_u s_val;

int s_folderCount, s_videoContentCount, s_dwContentCount;
codtvFolder_t s_folders[70];
codtvVideoContent_t s_videoContentPool[64];
codtvDWContent_t s_dwContentPool[64];
const dvar_t *loc_language;
languageInfo_t g_languages[16];

// As in json_probe.cpp, share the original string helpers between the two reads.
static unsigned char *image;
#ifdef T6_STORE_ZM
constexpr int compare = 0x472970, copyString = 0x4727F0, getInt = 0x46C640;
#else
constexpr int compare = 0x471C80, copyString = 0x471B00, getInt = 0x46B950;
#endif
#define MS __attribute__((ms_abi))
int I_stricmp(const char *a, const char *b)
{
	return reinterpret_cast<int(MS *)(const char *, const char *)>(image + compare)(a, b);
}
void I_strncpyz(char *dest, const char *src, int size)
{
	reinterpret_cast<void(MS *)(char *, const char *, int)>(image + copyString)(dest, src, size);
}
int Dvar_GetInt(const dvar_t *dvar)
{
	return reinterpret_cast<int(MS *)(const dvar_t *)>(image + getInt)(dvar);
}

struct Result
{
	bool success;
	int cursor, dwCount, folderCount, videoCount;
	codtvVideoContent_t videos[64];
	codtvDWContent_t dw[64];
	codtvFolder_t folders[70];
};

extern "C" unsigned CodtvSize() { return sizeof(Result); }

extern "C" void CodtvRead(unsigned char *base, bool original, const char *text, int language,
                          int foldersUsed, int dwUsed, Result *out)
{
#ifdef T6_STORE_ZM
	constexpr int session = 0x3ECE020, pools = 0x4091EC0, read = 0x3EC630, lang = 0x211F1F8, table = 0xA68A50;
#else
	constexpr int session = 0x3ECFFA0, pools = 0x4093E40, read = 0x3EC480, lang = 0x2121178, table = 0xA6AA20;
#endif
	image = base;
	jsmntok_t tokens[1024] = {};
	std::memset(out, 0, sizeof(*out));
	if (!JSMN_BeginParseSession(text, tokens, 1024))
	{
		out->cursor = -1;
		return;
	}
	s_currToken = 1;
	dvar_t dvar = {};
	dvar.type = DVAR_TYPE_INT;
	dvar.current.integer = language;
	loc_language = language == -1 ? nullptr : &dvar;
	std::memcpy(g_languages, base + table, sizeof(g_languages));

	auto *counts = reinterpret_cast<int *>(base + pools);
	auto *videos = original ? reinterpret_cast<codtvVideoContent_t *>(base + pools + 16) : s_videoContentPool;
	auto *dw = original ? reinterpret_cast<codtvDWContent_t *>(videos + 64) : s_dwContentPool;
	auto *folders = original ? reinterpret_cast<codtvFolder_t *>(dw + 64) : s_folders;
	std::memset(videos, 0xCD, sizeof(out->videos));
	std::memset(dw, 0xCD, sizeof(out->dw));
	std::memset(folders, 0xCD, sizeof(out->folders));
	for (int i = 0; i < 70; ++i)
		folders[i].contentCount = 0;
	if (original)
	{
		std::memcpy(base + lang, &loc_language, sizeof(loc_language));
		std::memcpy(base + session, &s_currToken, sizeof(s_currToken));
		std::memcpy(base + session + 4, &s_numTokens, sizeof(s_numTokens));
		std::memcpy(base + session + 8, &s_tokens, sizeof(s_tokens));
		std::memcpy(base + session + 16, &s_json, sizeof(s_json));
		counts[0] = dwUsed;
		counts[1] = foldersUsed;
		counts[2] = 0;
		using Read = bool (__attribute__((ms_abi)) *)(codtvFolder_t *);
		out->success = reinterpret_cast<Read>(base + read)(nullptr);
		out->cursor = *reinterpret_cast<int *>(base + session);
		out->dwCount = counts[0];
		out->folderCount = counts[1];
		out->videoCount = counts[2];
	}
	else
	{
		s_dwContentCount = dwUsed;
		s_folderCount = foldersUsed;
		s_videoContentCount = 0;
		out->success = UI_Codtv_ReadFolder(nullptr);
		out->cursor = s_currToken;
		out->dwCount = s_dwContentCount;
		out->folderCount = s_folderCount;
		out->videoCount = s_videoContentCount;
	}
	std::memcpy(out->videos, videos, sizeof(out->videos));
	std::memcpy(out->dw, dw, sizeof(out->dw));
	std::memcpy(out->folders, folders, sizeof(out->folders));
	// Pool addresses differ between the two images. Compare indices for the entries that were stored.
	for (int i = foldersUsed; i < out->folderCount; ++i)
	{
		auto &folder = out->folders[i];
		for (int j = 0; j < folder.contentCount; ++j)
		{
			auto &item = folder.content[j];
			long long index = folder.type == CODTV_TYPE_DWFOLDER ? item.dwContent - dw : item.videoContent - videos;
			std::memcpy(&item, &index, sizeof(index));
		}
	}
}
