#include "universal/q_shared.h"
#include "universal/dvar.h"
#include "qcommon/qcommon.h"
#include "ui/ui.h"
#include "ui/ui_conversions_store.h"
#include <cctype>
#include <cstdarg>
#include <cstring>
#include <cstdlib>
#define MS __attribute__((ms_abi))

void UI_ReplaceConversions(const char *, ConversionArguments *, char *, int);
char errorString[1024];
const dvar_t *loc_warnings, *loc_warningsAsErrors;

extern "C" void *MS Clear(void *s, int c, size_t n) { return std::memset(s, c, n); }
extern "C" const char *MS Find(const char *s, const char *t) { return std::strstr(s, t); }
extern "C" int MS Compare(const char *s, const char *t, size_t n) { return std::strncmp(s, t, n); }
extern "C" int MS Digit(int c) { return std::isdigit(c); }
extern "C" int MS ToInt(const char *s) { return std::atoi(s); }

bool Dvar_GetBool(const dvar_t *d)
{
	return d && (d->type == DVAR_TYPE_BOOL ? d->current.enabled : ToInt(d->current.string) != 0);
}

static unsigned trace;
static const char *key;
static char *out;
static bool found;
static char translation[] = "Translation";
extern "C" const char *MS Lookup(const char *s)
{
	trace = trace * 7 + (s == key ? 1 : 2);
	return found ? translation : nullptr;
}
const char *SE_GetString_FastFile(const char *s) { return Lookup(s); }
extern "C" void MS Error(errorParm_t code, const char *format, const char *s)
{
	trace = trace * 7 + (code == ERR_LOCALIZATION && s == key + (*key == '\x15') &&
	                     !std::strcmp(format, "Could not translate string \"%s\"") ? 3 : 4);
}
void Com_Error(errorParm_t code, const char *format, ...)
{
	va_list ap;
	va_start(ap, format);
	Error(code, format, va_arg(ap, const char *));
	va_end(ap);
}
extern "C" void MS Filter(char *s, unsigned n)
{
	trace = (s == out ? 1 : 2) + n * 3;
}
void UI_FilterStringForButtonAnimation(char *s, unsigned n) { Filter(s, n); }

extern "C" int CheckTranslate(void *original, char *buffer, const dvar_t **warnings, const dvar_t **errors, unsigned seed)
{
	unsigned rng = seed;
	auto next = [&]() { rng = rng * 1664525u + 1013904223u; return rng >> 8; };
	dvar_t flags[2]{};
	for (auto &flag : flags)
	{
		if (next() & 1)
		{
			flag.type = DVAR_TYPE_BOOL;
			flag.current.enabled = next() & 1;
		}
		else
		{
			flag.type = DVAR_TYPE_STRING;
			flag.current.string = next() & 1 ? "-1" : "0";
		}
	}
	*warnings = loc_warnings = seed % 17 ? flags : nullptr;
	*errors = loc_warningsAsErrors = seed % 11 ? flags + 1 : nullptr;
	char longText[1024];
	std::memset(longText, 'x', sizeof(longText));
	longText[980 + next() % 44] = 0;
	const char *strings[] = {"", "x", "^", "^2MENU_KEY", "\x15", "\x15" "hidden", "MENU_LABEL", longText};
	key = strings[seed % 8];
	found = next() & 1;
	std::memset(buffer, 'z', sizeof(errorString));
	std::memset(errorString, 'z', sizeof(errorString));
	trace = 0;
	const char *a = ((const char *(MS *)(const char *))original)(key);
	const unsigned events = trace;
	trace = 0;
	const char *b = UI_SafeTranslateString(key);
	return trace != events || (a == buffer ? b != errorString : a != b) ||
	       std::memcmp(buffer, errorString, sizeof(errorString));
}

extern "C" int CheckConversions(void *original, unsigned seed)
{
	unsigned rng = seed;
	auto next = [&]() { rng = rng * 1664525u + 1013904223u; return rng >> 8; };
	const char *strings[] = {"", "menu", "&&", "&&1 &&2", "A &&0", "&&a &&? &&&9", "&&2&&2&&1", "&&9&&10",
	                         "^7&&1", "   &&4 &&5", "text &&", nullptr};
	const char *source = strings[seed % 12];
	ConversionArguments args{(int)(next() % 12) - 1, {}};
	const char *values[] = {nullptr, "", "A", "test", "&&1", "^4Button^7", "Longer text for truncation."};
	for (auto &arg : args.args)
		arg = values[next() % 7];
	auto *input = seed % 19 ? &args : nullptr;
	char a[64], b[64];
	std::memset(a, 'x', sizeof(a));
	std::memset(b, 'x', sizeof(b));
	const int size = next() % 60;
	trace = 0;
	out = seed % 23 ? a + 1 : nullptr;
	((void (MS *)(const char *, ConversionArguments *, char *, int))original)(source, input, out, size);
	const unsigned events = trace;
	trace = 0;
	out = seed % 23 ? b + 1 : nullptr;
	UI_ReplaceConversions(source, input, out, size);
	return events != trace || std::memcmp(a, b, sizeof(a));
}
