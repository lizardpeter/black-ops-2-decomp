// universal/q_parse.h, com_stringtable.h: text parsing and the .csv tables, Store x64 layout.
#pragma once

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
static_assert(sizeof(parseInfo_t) == 0x440, "parseInfo_t (Store)");
static_assert(__builtin_offsetof(parseInfo_t, lines) == 0x404, "parseInfo_t.lines (Store)");
static_assert(__builtin_offsetof(parseInfo_t, ungetToken) == 0x408, "parseInfo_t.ungetToken (Store)");
static_assert(__builtin_offsetof(parseInfo_t, backup_lines) == 0x428, "parseInfo_t.backup_lines (Store)");
static_assert(__builtin_offsetof(parseInfo_t, backup_text) == 0x430, "parseInfo_t.backup_text (Store)");

// One per thread that parses.
struct ParseThreadInfo
{
	parseInfo_t parseInfo[16];
	int parseInfoNum;
	const char *tokenPos;
	const char *prevTokenPos;
	char line[1024];
};
static_assert(__builtin_offsetof(ParseThreadInfo, parseInfoNum) == 0x4400, "ParseThreadInfo.parseInfoNum (Store)");
static_assert(sizeof(ParseThreadInfo) == 0x4818, "ParseThreadInfo (Store)");

struct StringTableCell
{
	const char *string;
	int hash;
};

struct StringTable
{
	const char *name;
	int columnCount;
	int rowCount;
	StringTableCell *values;
	short *cellIndex;
};
static_assert(sizeof(StringTableCell) == 0x10, "StringTableCell (Store)");
static_assert(__builtin_offsetof(StringTable, values) == 0x10, "StringTable.values (Store)");

// universal/q_parse.cpp
ParseThreadInfo *Com_GetParseThreadInfo();
void Com_BeginParseSession(const char *filename);
char *Com_ParseExt(const char **data_p, int allowLineBreaks);

// universal/com_stringtable.cpp
void StringTable_GetAsset(const char *filename, const StringTable **tablePtr);

#endif
