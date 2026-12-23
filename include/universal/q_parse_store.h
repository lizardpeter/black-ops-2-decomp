// universal/q_parse.cpp (Store builds): the text parser's state, one per thread. Layout: the server PDB's at x64 offsets.
#pragma once
#include "universal/com_stringtable_store.h"

#ifdef T6_STORE

struct parseInfo_t
{
	char token[1024];
	int tokenType;  // ParseTokenType
	int lines;
	bool ungetToken;
	bool spaceDelimited;
	bool keepStringQuotes;
	bool csv;
	bool negativeNumbers;
	bool numbers;
	const char *extraWordCharacters;
	const char *errorPrefix;
	const char *warningPrefix;
	int backup_lines;
	const char *backup_text;
	const char *parseFile;
};
static_assert(sizeof(parseInfo_t) == 0x440, "parseInfo_t");
static_assert(__builtin_offsetof(parseInfo_t, lines) == 0x404, "parseInfo_t.lines");
static_assert(__builtin_offsetof(parseInfo_t, ungetToken) == 0x408, "parseInfo_t.ungetToken");
static_assert(__builtin_offsetof(parseInfo_t, backup_lines) == 0x428, "parseInfo_t.backup_lines");
static_assert(__builtin_offsetof(parseInfo_t, backup_text) == 0x430, "parseInfo_t.backup_text");

struct ParseThreadInfo
{
	parseInfo_t parseInfo[16];
	int parseInfoNum;
	const char *tokenPos;
	const char *prevTokenPos;
	char line[1024];
};
static_assert(sizeof(ParseThreadInfo) == 0x4818, "ParseThreadInfo");

ParseThreadInfo *Com_GetParseThreadInfo();
void Com_BeginParseSession(const char *filename);
char *Com_ParseExt(const char **data_p, int allowLineBreaks);
const char *Com_Parse(const char **data_p);

// The Xbox 360 client's Com_GetCurrentParseLine (inlined)
static inline int Com_GetCurrentParseLine()
{
	const ParseThreadInfo *parse = Com_GetParseThreadInfo();
	return parse->parseInfo[parse->parseInfoNum].lines + 1;
}

// 0078D2E0  universal/q_parse.cpp:1077 (inlined)
static inline const char *Com_ParseOnLine(const char **data_p)
{
	ParseThreadInfo *parse = Com_GetParseThreadInfo();
	parseInfo_t *pi = &parse->parseInfo[parse->parseInfoNum];
	if (pi->ungetToken)
	{
		pi->ungetToken = false;
		if (!pi->spaceDelimited)
			return pi->token;
		*data_p = pi->backup_text;
		pi->lines = pi->backup_lines;
	}
	return Com_ParseExt(data_p, 0);
}
#endif
