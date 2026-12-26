// ui/ui_playlists.cpp: playlist string pool and localized text parsing.
#define T6_SOURCE "ui/ui_playlists.cpp"
#ifdef T6_STORE
#include "t6_static.h"
#include "universal/q_shared.h"
#include "universal/dvar.h"
#include "universal/q_parse_store.h"
#include "ui/ui_codtv_store.h"
#include "qcommon/qcommon.h"
#include <string.h>

T6_STATIC char s_playlistStringBuffer[0xC000] T6_AT("", "s_playlistStringBuffer");
T6_STATIC int s_playlistStringBufferUsed T6_AT("", "s_playlistStringBufferUsed");
extern const dvar_t *loc_language;
#undef T6_SOURCE
#define T6_SOURCE "stringed/stringed_hooks.cpp"
T6_STATIC languageInfo_t g_languages[16] T6_AT("", "g_languages");
#undef T6_SOURCE
#define T6_SOURCE "ui/ui_playlists.cpp"

static char *Playlist_ReserveString(const char *str, int &end)
{
	char *dest = s_playlistStringBuffer + s_playlistStringBufferUsed;
	end = (int)((unsigned)s_playlistStringBufferUsed + (unsigned)strlen(str) + 1);
	// B1341: the space check uses the low signed 32 bits of the end offset.
	if (end > (int)sizeof(s_playlistStringBuffer))
	{
		Com_Error(ERR_FATAL, "ERROR: Playlist string '%s' overflows playlist string buffer, line %d\n", str,
		          Com_GetCurrentParseLine());
		return nullptr;
	}
	return dest;
}

// 00719D40  ui/ui_playlists.cpp:223 (14040AD70)
const char *Playlist_Strdup(const char *str)
{
	int end;
	char *dest = Playlist_ReserveString(str, end);
	if (!dest)
		return "";
	strcpy(dest, str);
	s_playlistStringBufferUsed = end;
	return dest;
}

// 00719DE0  ui/ui_playlists.cpp:241 (14040AE10)
const char *Playlist_Strdup_Newline(const char *str)
{
	int end;
	char *dest = Playlist_ReserveString(str, end);
	if (!dest)
		return "";
	char *out = dest;
	while (*str)
	{
		if (str[0] == '\\' && str[1] == 'n')
		{
			*out++ = '\n';
			str += 2;
		}
		else
			*out++ = *str++;
	}
	*out = 0;
	// B1342: the original charges the unexpanded length, leaving a gap for each escape.
	s_playlistStringBufferUsed = end;
	return dest;
}

// 0071A000  ui/ui_playlists.cpp:325 (14040AFD0)
const char *Playlist_GetLanguage()
{
	unsigned language = Dvar_GetInt(loc_language);
	if (language == 13)
		language = 11;
	return g_languages[language < 16 ? language : 0].pszName;
}

// 14040B050, name made up: the two strings following directtostoreifmissingdlc.
bool Playlist_ParseStringOnLine(const char **text, const char *, const char **out)
{
	const char *token = Com_ParseOnLine(text);
	// B1343: even a valid final token is discarded when no input remains after it.
	if (token && **text)
	{
		*out = Playlist_Strdup_Newline(token);
		return true;
	}
	ParseThreadInfo *parse = Com_GetParseThreadInfo();
	parseInfo_t &pi = parse->parseInfo[parse->parseInfoNum];
	if (*text)
	{
		while (**text)
		{
			if (*(*text)++ == '\n')
			{
				++pi.lines;
				break;
			}
		}
	}
	return false;
}
#endif
