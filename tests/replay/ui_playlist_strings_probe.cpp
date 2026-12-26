#include "universal/q_shared.h"
#include "universal/dvar.h"
#include "universal/q_parse_store.h"
#include "ui/ui_codtv_store.h"
#include "qcommon/qcommon.h"
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#define MS __attribute__((ms_abi))

const char *Playlist_Strdup(const char *);
const char *Playlist_Strdup_Newline(const char *);
const char *Playlist_GetLanguage();
bool Playlist_ParseStringOnLine(const char **, const char *, const char **);
char s_playlistStringBuffer[0xC000];
int s_playlistStringBufferUsed;
languageInfo_t g_languages[16];
const dvar_t *loc_language;

namespace
{
ParseThreadInfo parser;
const char *after;
unsigned trace;
bool fail;
}

extern "C" int MS ToInt(const char *s) { return std::atoi(s); }
extern "C" ParseThreadInfo *MS Thread() { return &parser; }
ParseThreadInfo *Com_GetParseThreadInfo() { return &parser; }
extern "C" char *MS Parse(const char **p, int breaks)
{
	trace = trace * 7 + (breaks ? 2 : 1);
	*p = after;
	return fail ? nullptr : parser.parseInfo[parser.parseInfoNum].token;
}
char *Com_ParseExt(const char **p, int breaks) { return Parse(p, breaks); }
extern "C" void MS Error(errorParm_t code, const char *format, const char *str, int line)
{
	auto &pi = parser.parseInfo[parser.parseInfoNum];
	trace = trace * 7 + (code == ERR_FATAL && str == pi.token && line == pi.lines &&
	                     !std::strcmp(format, "ERROR: Playlist string '%s' overflows playlist string buffer, line %d\n") ? 3 : 4);
}
void Com_Error(errorParm_t code, const char *format, ...)
{
	va_list ap;
	va_start(ap, format);
	const char *str = va_arg(ap, const char *);
	int line = va_arg(ap, int);
	va_end(ap);
	Error(code, format, str, line);
}

extern "C" int CheckPlaylist(void *fn, char *buffer, int *used, const dvar_t **language,
                             const languageInfo_t *languages, unsigned op, unsigned seed)
{
	unsigned rng = seed;
	auto next = [&](unsigned n) { rng = rng * 1664525u + 1013904223u; return (rng >> 8) % n; };
	if (op == 2)
	{
		dvar_t d{};
		std::memcpy(g_languages, languages, sizeof(g_languages));
		const int index = (int)next(24) - 4;
		const char *strings[] = {"", "-1", "13", "14", "5", "16", "abc"};
		switch (seed % 5)
		{
		case 0: d.type = DVAR_TYPE_INT; d.current.integer = index; break;
		case 1: d.type = DVAR_TYPE_ENUM; d.current.integer = index; break;
		case 2: d.type = DVAR_TYPE_BOOL; d.current.enabled = next(2); break;
		case 3: d.type = DVAR_TYPE_FLOAT; d.current.value = index + 0.5f; break;
		case 4: d.type = DVAR_TYPE_STRING; d.current.string = strings[next(7)]; break;
		}
		*language = loc_language = seed % 19 ? &d : nullptr;
		return ((const char *(MS *)())fn)() != Playlist_GetLanguage();
	}
	parser.parseInfoNum = next(16);
	auto &pi = parser.parseInfo[parser.parseInfoNum];
	const unsigned len = next(130);
	const char alphabet[] = "aAX nnn\\\\\\\\\n";
	for (unsigned i = 0; i < len; ++i)
		pi.token[i] = alphabet[next(sizeof(alphabet) - 1)];
	pi.token[len] = 0;
	pi.lines = next(1000);
	pi.backup_lines = next(500);
	pi.ungetToken = next(2);
	pi.spaceDelimited = next(2);
	pi.backup_text = "backup";
	const auto initial = pi;
	const char *tails[] = {"", " more", "\nnext", "rest\nnext", " \r\n", " "};
	after = tails[next(6)];
	fail = next(4) == 0;
	if (fail && next(2))
		after = nullptr;
	const char *input = tails[next(6)];
	const int space = sizeof(s_playlistStringBuffer);
	const int start = seed % 3 == 0 ? space - len - 1 : seed % 3 == 1 ? space - next(len + 1) : next(space - len);
	std::memset(buffer, '#', space);
	std::memset(s_playlistStringBuffer, '#', space);
	*used = s_playlistStringBufferUsed = start;
	const char *a = nullptr, *b = nullptr, *p = input, *q = input;
	bool ok = true, result = true;
	trace = 0;
	if (op == 3)
		ok = ((bool (MS *)(const char **, const char *, const char **))fn)(&p, nullptr, &a);
	else
		a = ((const char *(MS *)(const char *))fn)(pi.token);
	const auto expected = pi;
	const auto events = trace;
	pi = initial;
	trace = 0;
	if (op == 3)
		result = Playlist_ParseStringOnLine(&q, nullptr, &b);
	else
		b = (op ? Playlist_Strdup_Newline : Playlist_Strdup)(pi.token);
	if (a == buffer + start)
	{
		if (b != s_playlistStringBuffer + start)
			return 1;
	}
	else if ((!a != !b) || (a && (*a || *b)))
		return 2;
	return trace != events || ok != result || p != q || pi.lines != expected.lines ||
	       pi.ungetToken != expected.ungetToken || *used != s_playlistStringBufferUsed ||
	       std::memcmp(buffer, s_playlistStringBuffer, space);
}
