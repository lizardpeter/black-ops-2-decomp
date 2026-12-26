// Feed both poll readers the same JSON and compare partial polls, item and token counts, and the LargeLocal stack.
#include "json/json.h"
#include "ui/ui_codtv_store.h"
#include "ui/ui_voting_store.h"
#include "universal/dvar.h"
#include <asm/prctl.h>
#include <cstdlib>
#include <cstring>
#include <sys/syscall.h>
#include <unistd.h>
#define MS __attribute__((ms_abi))

const char *s_json;
jsmntok_t *s_tokens;
int s_currToken;
int s_numTokens;
jsmn_parser s_parser;
jsmnVal_u s_val;
alignas(16) unsigned char g_largeLocalBuf[0x80000];
int g_largeLocalPos;
int g_largeLocalRightPos;
voting_t s_voting;
int s_voteItemsCount;
const dvar_t *loc_language;
languageInfo_t g_languages[16];

namespace
{
unsigned char *image;
unsigned *rvas;
bool mainThread;
dvar_t language;
alignas(16) unsigned char teb[256], tls[256];
void *slots[] = {tls};
unsigned long previousGS;
int MS Atoi(const char *s) { return std::atoi(s); }
void *MS Clear(void *dest, int c, size_t n) { return std::memset(dest, c, n); }
const char *MS Translate(const char *ref) { return std::strcmp(ref, "MISSING") ? "translated" : nullptr; }

template <typename T> T &At(int i) { return *reinterpret_cast<T *>(image + rvas[i]); }
}

bool Sys_IsMainThread() { return mainThread; }
bool Sys_IsServerThread() { return !mainThread; }
int Dvar_GetInt(const dvar_t *dvar) { return dvar ? dvar->current.integer : 0; }
const char *UI_SafeTranslateString(const char *ref) { return Translate(ref); }
int I_stricmp(const char *a, const char *b)
{
	return ((int (MS *)(const char *, const char *))(image + rvas[0]))(a, b);
}
void I_strncpyz(char *dest, const char *src, int size)
{
	((void (MS *)(char *, const char *, int))(image + rvas[1]))(dest, src, size);
}

extern "C" void *PollHook(unsigned i)
{
	void *hooks[] = {(void *)Atoi, (void *)Clear, (void *)Translate};
	return hooks[i];
}
extern "C" int PollStart(unsigned char *base, unsigned *layout)
{
	image = base;
	rvas = layout;
	std::memcpy(g_languages, image + rvas[2], sizeof(g_languages));
	*reinterpret_cast<void ***>(teb + 0x58) = slots;
	*reinterpret_cast<unsigned *>(tls + 0x3C) = 17;
	if (syscall(SYS_arch_prctl, ARCH_GET_GS, &previousGS))
		return -1;
	return (int)syscall(SYS_arch_prctl, ARCH_SET_GS, teb);
}
extern "C" int PollEnd() { return (int)syscall(SYS_arch_prctl, ARCH_SET_GS, previousGS); }

extern "C" int PollTest(const char *json, unsigned seed)
{
	language.type = DVAR_TYPE_INT;
	language.current.integer = (int)(seed % 20) - 2;
	At<const dvar_t *>(3) = loc_language = seed % 13 ? &language : nullptr;
	mainThread = (seed & 1) == 0;
	At<unsigned>(4) = mainThread ? 17 : 18;
	At<int>(5) = g_largeLocalPos = 0x40;
	At<int>(6) = g_largeLocalRightPos = 0x7F000;
	At<int>(7) = s_voteItemsCount = seed % 5 ? 0 : (seed / 5) % 5;
	std::memset(&s_voting, 0xAC, sizeof(s_voting));
	At<voting_t>(8) = s_voting;
	std::memset(g_largeLocalBuf + (mainThread ? 0x40 : 0x7E400), 0, 0xC00);
	std::memset(image + rvas[9] + (mainThread ? 0x40 : 0x7E400), 0, 0xC00);
	std::memset(&s_val, 0, sizeof(s_val));
	At<jsmnVal_u>(10) = s_val;
	const bool expected = ((bool (MS *)(const char *))(image + rvas[12]))(json);
	const bool actual = Voting_Parse(json);
	if (expected != actual) return -1;
	if (At<int>(7) != s_voteItemsCount) return -2;
	if (At<int>(5) != g_largeLocalPos || At<int>(6) != g_largeLocalRightPos) return -3;
	if (At<int>(11) != s_currToken || *(&At<int>(11) + 1) != s_numTokens) return -4;
	const auto *out = reinterpret_cast<const unsigned char *>(&s_voting);
	for (unsigned i = 0; i < sizeof(s_voting); ++i)
		if (out[i] != image[rvas[8] + i]) return i + 1;
	return expected ? 0 : -5;
}
