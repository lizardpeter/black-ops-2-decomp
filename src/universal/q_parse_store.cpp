// universal/q_parse.cpp (CoDMPServer_PC: q_parse.obj), the Store build's functions: the text parser's sessions, one stack
// of them a thread.
#ifdef T6_STORE
#define T6_SOURCE "universal/q_parse.cpp"

#include <stdarg.h>
#include <stdio.h>
#include <windows.h>

#include "qcommon/qcommon.h"
#include "t6_static.h"
#include "universal/q_parse_store.h"

T6_GLOBAL T6_THREAD unsigned long g_currentThreadId;
T6_STATIC unsigned long threadId[] __asm__("t6s@qcommon/threads.cpp@@threadId");
extern ParseThreadInfo g_parse[4];

// qcommon/threads.cpp's (inlined): asked of Windows once in each thread
static unsigned long Sys_GetCurrentThreadId()
{
	if (!g_currentThreadId)
		g_currentThreadId = GetCurrentThreadId();
	return g_currentThreadId;
}

// universal/q_parse.cpp (140470E90)
ParseThreadInfo *Com_GetParseThreadInfo()
{
	if (Sys_GetCurrentThreadId() == threadId[0])
		return &g_parse[0];
	if (Sys_GetCurrentThreadId() == threadId[1])
		return &g_parse[1];
	if (Sys_GetCurrentThreadId() == threadId[10])
		return &g_parse[2];
	if (Sys_GetCurrentThreadId() == threadId[11])
		return &g_parse[3];
	return nullptr;
}

// universal/q_parse.cpp (140470F80): a new session in this thread, up to fifteen deep
void Com_BeginParseSession(const char *filename)
{
	ParseThreadInfo *parse = Com_GetParseThreadInfo();
	if (parse->parseInfoNum == 15)
		Com_Error(ERR_FATAL, "\x15" "Com_BeginParseSession: session overflow trying to parse %s\n", filename);
	parseInfo_t *pi = &parse->parseInfo[++parse->parseInfoNum];
	pi->lines = 1;
	pi->ungetToken = false;
	pi->spaceDelimited = true;
	pi->keepStringQuotes = false;
	pi->csv = false;
	pi->negativeNumbers = false;
	pi->numbers = true;
	pi->extraWordCharacters = "";
	pi->errorPrefix = "";
	pi->warningPrefix = "";
	pi->backup_lines = 0;
	pi->backup_text = nullptr;
	pi->parseFile = filename;
}

// universal/q_parse.cpp (1404718C0): the next token, on this line or a later one. One that was put back is read again.
const char *Com_Parse(const char **data_p)
{
	ParseThreadInfo *parse = Com_GetParseThreadInfo();
	parseInfo_t *pi = &parse->parseInfo[parse->parseInfoNum];
	if (pi->ungetToken)
	{
		pi->ungetToken = false;
		*data_p = pi->backup_text;
		pi->lines = pi->backup_lines;
	}
	return Com_ParseExt(data_p, true);
}

// universal/q_parse.cpp (140471110): the text is made, but nothing prints it in the Store
void Com_ScriptError(const char *msg, ...)
{
	char string[4096];
	Com_GetParseThreadInfo();
	va_list argptr;
	va_start(argptr, msg);
	_vsnprintf(string, sizeof(string), msg, argptr);
	va_end(argptr);
}

// universal/q_parse.cpp (140471030)
void Com_ScriptErrorDrop(const char *msg, ...)
{
	char string[4096];
	const ParseThreadInfo *parse = Com_GetParseThreadInfo();
	const parseInfo_t *pi = &parse->parseInfo[parse->parseInfoNum];
	va_list argptr;
	va_start(argptr, msg);
	_vsnprintf(string, sizeof(string), msg, argptr);
	va_end(argptr);
	if (parse->parseInfoNum)
		Com_Error(ERR_DROP, "\x15" "%sFile %s, line %i: %s", pi->errorPrefix, pi->parseFile, pi->lines, string);
	else
		Com_Error(ERR_DROP, "\x15" "%s", string);
}
#endif
