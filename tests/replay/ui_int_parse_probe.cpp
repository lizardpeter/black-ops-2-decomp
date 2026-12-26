#include "universal/q_shared.h"
#include "universal/q_parse_store.h"
#include <cstdlib>
#include <cstring>
#define MS __attribute__((ms_abi))

int Int_Parse(const char **, int *);
static ParseThreadInfo parser;
static unsigned calls;
static bool failed;
extern "C" int MS ToInt(const char *token) { return std::atoi(token); }
extern "C" ParseThreadInfo *MS Thread() { return &parser; }
ParseThreadInfo *Com_GetParseThreadInfo() { return &parser; }
extern "C" char *MS Parse(const char **p, int breaks)
{
	calls += breaks ? 2 : 1;
	++*p;
	return failed ? nullptr : parser.parseInfo[parser.parseInfoNum].token;
}
char *Com_ParseExt(const char **p, int breaks) { return Parse(p, breaks); }

extern "C" int CheckInteger(void *original, unsigned seed)
{
	const char *tokens[] = {"", "-11", " +17", "plain", "45xyz", "0", "2147483647", "-2147483648"};
	parser.parseInfoNum = seed % 16;
	auto &pi = parser.parseInfo[parser.parseInfoNum];
	std::strcpy(pi.token, tokens[(seed >> 4) % 8]);
	pi.ungetToken = (seed & 128) != 0;
	pi.spaceDelimited = (seed & 256) != 0;
	pi.lines = seed;
	pi.backup_lines = 23;
	pi.backup_text = "backup";
	failed = (seed & 512) != 0;
	const auto initial = pi;
	const char *p = "original", *q = p;
	int a = 42, b = a;
	calls = 0;
	int result = ((int (MS *)(const char **, int *))original)(&p, &a);
	const auto expected = pi;
	const auto count = calls;
	pi = initial;
	calls = 0;
	return result != Int_Parse(&q, &b) || calls != count || a != b || p != q ||
	       std::memcmp(&expected, &pi, sizeof(pi));
}
