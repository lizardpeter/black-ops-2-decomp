#include "universal/q_shared.h"
#include "qcommon/qcommon.h"
#include "ui/ui.h"
#include "ui/ui_playlists_store.h"
#include "ui/ui_conversions_store.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>

#define MS __attribute__((ms_abi))

extern "C" {
bool s_playlistsReady;
unsigned char s_liveStatsSessionFlags;
}
LocalClientNum_t primaryLocalClient;
playlistInfo playlists[MAX_PLAYLISTS];
#ifndef T6_STORE_SP
const char *Playlist_GetPlaylistName(ControllerIndex_t, int);
#endif
const char *Playlist_GetPlaylistDescription(ControllerIndex_t, int);
static unsigned calls, checks, seed, used;
static int indexWanted;
static char buffers[2][2048];

extern "C" void MS Open(LocalClientNum_t client, const char *name)
{
	calls = calls * 9 + (client == primaryLocalClient && !std::strcmp(name, "popup_gettingdata") ? 1 : 2);
}
void UI_OpenMenu(LocalClientNum_t c, const char *n) { Open(c, n); }

extern "C" PlaylistLockState MS Lock(ControllerIndex_t controller, int index)
{
	calls = calls * 9 + (controller == CONTROLLER_INDEX_0 && index == indexWanted ? 3 : 4);
	return (PlaylistLockState)((seed + checks++ * 7) % 14);
}
PlaylistLockState Playlist_IsLocked(ControllerIndex_t c, int i) { return Lock(c, i); }
extern "C" const char *MS Translate(const char *key)
{
	calls = calls * 9 + 5;
	return key;
}
const char *UI_SafeTranslateString(const char *key) { return Translate(key); }
extern "C" void MS Replace(const char *key, ConversionArguments *args, char *out, int size)
{
	calls = calls * 9 + (size == 1024 && args->argCount == 1 ? 6 : 7);
	std::snprintf(out, size, "[%s %s]", key, args->args[0]);
}
void UI_ReplaceConversions(const char *key, ConversionArguments *a, char *out, int size) { Replace(key, a, out, size); }

extern "C" int MS Format(char *out, const char *fmt, int number) { return std::sprintf(out, fmt, number); }
extern "C" char *MS Compose(const char *fmt, const char *a, const char *b, const char *c)
{
	char *out = buffers[used++];
	std::snprintf(out, sizeof(buffers[0]), fmt, a, b, c);
	return out;
}
char *va(const char *fmt, ...)
{
	va_list list;
	va_start(list, fmt);
	char *out = buffers[used++];
	std::vsnprintf(out, sizeof(buffers[0]), fmt, list);
	va_end(list);
	return out;
}

extern "C" int CheckLabel(void *original, bool *ready, unsigned char *flags, LocalClientNum_t *primary,
                          playlistInfo *table, unsigned op, unsigned input)
{
	seed = input;
	indexWanted = seed % MAX_PLAYLISTS;
	*ready = s_playlistsReady = seed % 5 != 0;
	*flags = s_liveStatsSessionFlags = seed & 255;
	*primary = primaryLocalClient = seed % 2 ? LOCAL_CLIENT_0 : INVALID_LOCAL_CLIENT;
	playlistInfo &info = playlists[indexWanted];
	info.name = "name";
	info.description = "description";
	info.wagerBet = seed % 3 ? int(seed * 1664525u) : 0;
	table[indexWanted] = info;
	calls = checks = used = 0;
	auto get = (const char *(MS *)(ControllerIndex_t, int))original;
	const char *a = get(CONTROLLER_INDEX_0, indexWanted);
	char expected[2048];
	std::strcpy(expected, a ? a : "<null>");
	const auto trace = calls, count = used;
	calls = checks = used = 0;
	const char *b;
#ifndef T6_STORE_SP
	if (!op)
		b = Playlist_GetPlaylistName(CONTROLLER_INDEX_0, indexWanted);
	else
#endif
		b = Playlist_GetPlaylistDescription(CONTROLLER_INDEX_0, indexWanted);
	return calls != trace || count != used || std::strcmp(expected, b ? b : "<null>");
}
