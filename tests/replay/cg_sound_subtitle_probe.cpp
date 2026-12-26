// Replay the subtitle notification through lookup, warnings, and console output. Use an initialized console.
#include "cgame_mp/cg_local_mp.h"
#include "universal/dvar.h"
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#define MS __attribute__((ms_abi))
int com_errorEntered;
cg_t *cgArray;
cgs_t *cgsArray;
LocalClientNum_t primaryLocalClient;
ClientGameState clientGameStates[MAX_LOCAL_CLIENTS];
const dvar_t *cg_subtitleWidthStandard, *cg_subtitleWidthWidescreen, *loc_warnings, *loc_warningsAsErrors;
void CG_SubtitleSndLengthNotify(int msec, const char *lengthNotifyData);

struct State
{
	int *error;
	cg_t **cg;
	LocalClientNum_t *primary;
	ClientGameState *clients;
	cgs_t **cgs;
	const dvar_t **standard, **wide, **warnings, **errors;
	int *initialized;
};
struct Result
{
	unsigned int calls;
	int code, client, channel, duration, width;
	char key[64], error[128], text[128];
};
static Result *out;
static bool translated;

const char *SE_GetString_FastFile(const char *key)
{
	out->calls = out->calls * 10 + 1;
	std::snprintf(out->key, sizeof(out->key), "%s", key);
	return translated ? "translated" : nullptr;
}
extern "C" MS const char *lookup_hook(const char *key) { return SE_GetString_FastFile(key); }
extern "C" MS void error_hook(errorParm_t code, const char *format, const char *key)
{
	out->calls = out->calls * 10 + 2;
	out->code = code;
	std::snprintf(out->error, sizeof(out->error), format, key);
}
void Com_Error(errorParm_t code, const char *format, ...)
{
	va_list args;
	va_start(args, format);
	error_hook(code, format, va_arg(args, const char *));
	va_end(args);
}
extern "C" MS char *format_hook(const char *format, const char *key)
{
	static char buffer[128];
	out->calls = out->calls * 10 + 3;
	std::snprintf(buffer, sizeof(buffer), format, key);
	return buffer;
}
char *va(const char *format, ...)
{
	va_list args;
	va_start(args, format);
	char *value = format_hook(format, va_arg(args, const char *));
	va_end(args);
	return value;
}
void CL_ConsolePrint(LocalClientNum_t local, int channel, const char *text, int duration, int width, int)
{
	out->calls = out->calls * 10 + 4;
	out->client = local;
	out->channel = channel;
	out->duration = duration;
	out->width = width;
	std::snprintf(out->text, sizeof(out->text), "%s", text);
}
extern "C" MS char line_hook(LocalClientNum_t local, int channel, const char *text, int duration, int width)
{
	CL_ConsolePrint(local, channel, text, duration, width, 0);
	return 0;
}
extern "C" MS void lock_hook(void *) {}
extern "C" MS int atoi_hook(const char *s) { return std::atoi(s); }

static const dvar_t *widthValue(dvar_t &dvar, int type, int value)
{
	dvar.type = static_cast<dvarType_t>(type);
	switch (type)
	{
	case DVAR_TYPE_INVALID: return nullptr;
	case DVAR_TYPE_BOOL: dvar.current.enabled = value != 0; break;
	case DVAR_TYPE_FLOAT: dvar.current.value = value + 0.875f; break;
	case DVAR_TYPE_STRING: dvar.current.string = "  912px"; break;
	default: dvar.current.integer = value; break;
	}
	return &dvar;
}
extern "C" int compare(State *s, void (MS *retail)(int, const char *), int msec, const char *key,
                       int flags, int widthType, float aspect)
{
	static cg_t globals;
	static cgs_t viewport;
	dvar_t standard{}, wide{}, warnings{}, errors{};
	*s->error = com_errorEntered = flags & 1;
	*s->cg = cgArray = flags & 2 ? nullptr : &globals;
	*s->primary = primaryLocalClient = flags & 4 ? INVALID_LOCAL_CLIENT : LOCAL_CLIENT_0;
	s->clients[0].flags = clientGameStates[0].flags = flags & 8 ? 0x10 : 0x11;
	*s->cgs = cgsArray = &viewport;
	viewport.viewAspect = aspect;
	*s->standard = cg_subtitleWidthStandard = widthValue(standard, widthType, 520);
	*s->wide = cg_subtitleWidthWidescreen = widthValue(wide, widthType, 810);
	translated = flags & 16;
	*s->warnings = loc_warnings = widthValue(warnings, flags & 128 ? DVAR_TYPE_STRING : DVAR_TYPE_BOOL, flags & 32);
	*s->errors = loc_warningsAsErrors = widthValue(errors, flags & 256 ? DVAR_TYPE_STRING : DVAR_TYPE_BOOL, flags & 64);
	*s->initialized = 1;
	Result a{}, b{};
	out = &a;
	retail(msec, key);
	out = &b;
	CG_SubtitleSndLengthNotify(msec, key);
	return std::memcmp(&a, &b, sizeof(a));
}
