// Compare both the write and the no-change path, including signed team encodings.
#include "game_mp_script_probe.h"
#include "server/server.h"
#include "qcommon/com_gamemodes_store.h"
#include <cstdlib>

void GScr_GetNorthYaw();
void GScr_SetWinningPlayer();
void GScr_SetWinningTeam();
void Scr_IsSplitscreen();
void Scr_IsLocalGame();

static void (*const methods[])() = {
	GScr_GetNorthYaw,
	GScr_SetWinningPlayer,
	GScr_SetWinningTeam,
	Scr_IsSplitscreen,
	Scr_IsLocalGame,
};
server_t sv;
unsigned store_143ED8224;
static char strings[1400];
struct Trace
{
	int writes;
	int index;
	char read[1024];
	char text[1024];
	ScriptResult vm;
};
static Trace trace;

void I_strncpyz(char *dest, const char *src, int size)
{
	snprintf(dest, size, "%s", src);
}
const char *Info_ValueForKey(const char *info, const char *key)
{
	snprintf(trace.read, sizeof(trace.read), "%s", info);
	return strcmp(key, "winner") ? "wrong key" : info;
}
void Info_SetValueForKey(char *info, const char *key, const char *value)
{
	snprintf(info, 1024, "%s=%s", key, value);
}
int I_stricmp(const char *left, const char *right) { return strcmp(left, right); }
void SV_SetConfigstring(int index, const char *value)
{
	++trace.writes;
	trace.index = index;
	snprintf(trace.text, sizeof(trace.text), "%s", value);
}

extern "C" MS char *Format(const char *fmt, int n) { return va(fmt, n); }
extern "C" MS const char *GetKey(const char *info, const char *key) { return Info_ValueForKey(info, key); }
extern "C" MS void SetKey(char *info, const char *key, const char *value) { Info_SetValueForKey(info, key, value); }
extern "C" MS int Compare(const char *a, const char *b) { return I_stricmp(a, b); }
extern "C" MS void Config(int index, const char *value) { SV_SetConfigstring(index, value); }
extern "C" MS double Convert(const char *value) { return atof(value); }

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	auto &server = *reinterpret_cast<server_t *>(image + offsets[6]);
	scrMemTreePub.mt_buffer = strings;
	*reinterpret_cast<scrMemTreePub_t *>(image + offsets[7]) = scrMemTreePub;
	*reinterpret_cast<decltype(&Convert) *>(image + offsets[8]) = Convert;
	const char *angles[] = {"-40.5", "  90.2", "123.44444444444444444444444444444444444444444", "invalid", "0"};
	for (int seed = 0; seed < 168; ++seed)
	{
		*reinterpret_cast<unsigned *>(image + offsets[4]) = store_143ED8224 = seed % 128;
		image[offsets[5]] = (seed / 3) % 32;
		args.entity.entnum = 9;
		args.entity.classnum = seed % 13 == 0;
		args.teams[0] = seed % 10;
		int number = seed % 19;
		source.entities[9].s.number = binary.entities[9].s.number = number;
		sv.configstrings[0x15] = server.configstrings[0x15] = seed % 7 ? 1 : 0;
		sv.configstrings[0x422] = server.configstrings[0x422] = seed % 9 ? 48 : 0;
		snprintf(strings + 28, 48, "%d", seed % 3 == 0 ? number + 1 : seed % 3 == 1 ? -args.teams[0] : 99);
		strcpy(strings + 4 + 48 * 24, angles[seed % 5]);
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			trace = {};
			RunScript(binary, methods[i], image + rvas[i]);
			trace.vm = result;
			Trace expected = trace;
			trace = {};
			RunScript(source, methods[i], nullptr);
			trace.vm = result;
			if (memcmp(&trace, &expected, sizeof(trace)))
				return (i + 1) * 1000 + seed;
		}
	}
	return 0;
}
