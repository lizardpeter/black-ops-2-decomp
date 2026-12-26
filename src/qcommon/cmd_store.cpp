// qcommon/cmd.cpp (CoDMPServer_PC: cmd.obj), the Store build's functions: the command buffer.
#ifdef T6_STORE
#define T6_SOURCE "qcommon/cmd.cpp"

#include <string.h>

#include "qcommon/qcommon.h"
#include "t6_static.h"
#include "universal/win_common.h"

struct CmdText
{
	unsigned char *data;
	int maxsize;
	int cmdsize;
};
extern CmdText cmd_textArray[1];
extern CmdText cmd_text_sv;  // name made up: the server thread's
extern bool cmd_insideCBufExecute[1];

void Cmd_ExecuteSingleCommand(LocalClientNum_t localClientNum, ControllerIndex_t controllerIndex, itemDef_s *item,
	const char *text, bool fromRemote);
void Cbuf_ExecuteInternal(LocalClientNum_t localClientNum, ControllerIndex_t controllerIndex);
void Cmd_ExecuteServerString(const char *text);
void SV_WaitServer();
int Cmd_TokenizeStringInternal(const char *text_in, int max_tokens, bool evalExpressions, const char **argv,
	CmdArgs *args);

// 006B1A90  qcommon/cmd.cpp:268 (140391460): text to the end of a client's buffer. A "P0" before it, once a player's
// number, is left out.
void Cbuf_AddText(LocalClientNum_t localClientNum, const char *text)
{
	Sys_EnterCriticalSection(CRITSECT_CBUF);
	if (text && (text[0] == 'P' || text[0] == 'p') && text[1] == '0')
		text += 2;
	int length = 0;
	while (text[length])
		++length;
	CmdText &cmd = cmd_textArray[localClientNum];
	if (cmd.cmdsize + length < cmd.maxsize)
	{
		memcpy(&cmd.data[cmd.cmdsize], text, length + 1);
		cmd.cmdsize += length;
	}
	Sys_LeaveCriticalSection(CRITSECT_CBUF);
}

// 006B1B70  qcommon/cmd.cpp:310 (140391530): text before what waits already, with a line's end after it
void Cbuf_InsertText(LocalClientNum_t localClientNum, const char *text)
{
	Sys_EnterCriticalSection(CRITSECT_CBUF);
	CmdText &cmd = cmd_textArray[localClientNum];
	const int count = strlen(text);
	const int length = count + 1;
	if (cmd.cmdsize + length <= cmd.maxsize)
	{
		for (int i = cmd.cmdsize - 1; i >= 0; --i)
			cmd.data[length + i] = cmd.data[i];
		memcpy(cmd.data, text, count);
		cmd.data[count] = '\n';
		cmd.cmdsize += length;
	}
	Sys_LeaveCriticalSection(CRITSECT_CBUF);
}

enum { MAX_CMD_LINE = 4096 };

// The first command of a text into line, without its end (a ';' outside quotes or a line's end): its length.
static inline int Cbuf_FirstLine(const char *text, int size, char *line)  // name made up: written out at each use
{
	int length = 0;
	bool quoted = false;
	for (; length < size; ++length)
	{
		const char c = text[length];
		if (c == '"')
			quoted = !quoted;
		if ((!quoted && c == ';') || c == '\n' || c == '\r')
			break;
	}
	if (length > MAX_CMD_LINE - 1)
		length = MAX_CMD_LINE - 1;
	memcpy(line, text, length);
	line[length] = '\0';
	return length;
}

// qcommon/cmd.cpp (140391850): a text's commands now, one by one
void Cbuf_ExecuteBuffer(LocalClientNum_t localClientNum, ControllerIndex_t controllerIndex, itemDef_s *item,
	const char *buffer)
{
	int size = strlen(buffer);
	while (size)
	{
		char line[MAX_CMD_LINE];
		int length = Cbuf_FirstLine(buffer, size, line);
		if (length != size)
			++length;
		size -= length;
		buffer += length;
		Cmd_ExecuteSingleCommand(localClientNum, controllerIndex, item, line, false);
	}
}

// 006B3F60  qcommon/cmd.cpp:656 (140391B10), with Cbuf_SV_Execute: the client's commands, then the server's
void Cbuf_Execute(LocalClientNum_t localClientNum, ControllerIndex_t controllerIndex)
{
	cmd_insideCBufExecute[localClientNum] = true;
	Cbuf_ExecuteInternal(localClientNum, controllerIndex);
	cmd_insideCBufExecute[localClientNum] = false;
	while (cmd_text_sv.cmdsize)
	{
		char line[MAX_CMD_LINE];
		int length = Cbuf_FirstLine((const char *)cmd_text_sv.data, cmd_text_sv.cmdsize, line);
		if (length == cmd_text_sv.cmdsize)
		{
			cmd_text_sv.cmdsize = 0;
		}
		else
		{
			++length;
			cmd_text_sv.cmdsize -= length;
			memmove(cmd_text_sv.data, &cmd_text_sv.data[length], cmd_text_sv.cmdsize);
		}
		SV_WaitServer();
		Cmd_ExecuteServerString(line);
	}
}

// 006B2600  qcommon/cmd.cpp:1220 (1403923A0): one level deeper into the arguments, with this text's
void Cmd_TokenizeStringKernel(LocalClientNum_t localClientNum, ControllerIndex_t localControllerIndex, itemDef_s *item,
	const char *text_in, int max_tokens, bool evalExpressions, CmdArgs *args)
{
	++args->nesting;
	args->usedTextPool[args->nesting] = -args->totalUsedTextPool;
	args->itemDef[args->nesting] = item;
	args->localClientNum[args->nesting] = localClientNum;
	args->controllerIndex[args->nesting] = localControllerIndex;
	args->argv[args->nesting] = &args->argvPool[args->totalUsedArgvPool];
	args->argshift[args->nesting] = 0;
	args->argc[args->nesting] = Cmd_TokenizeStringInternal(text_in, max_tokens, evalExpressions,
		args->argv[args->nesting], args);
	args->totalUsedArgvPool += args->argc[args->nesting];
	args->usedTextPool[args->nesting] += args->totalUsedTextPool;
}
#endif
