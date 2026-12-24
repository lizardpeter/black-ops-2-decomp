// qcommon/cmd.cpp (CoDMPServer_PC: cmd.obj)
//
// Console commands. So far registering one (the Store build inlines both functions into each caller, without the
// asserts and the "already defined" message).
#define T6_ASSERT_DIR "c:\\t6\\code\\src\\qcommon\\"
#define T6_ASSERT_FILE T6_ASSERT_DIR "cmd.cpp"
#define T6_SOURCE "qcommon/cmd.cpp"

#include <string.h>

#include "qcommon/qcommon.h"
#include "t6_assert.h"
#include "t6_static.h"

T6_STATIC cmd_function_s *cmd_functions T6_AT("", "cmd_functions");

#define CMD_MAX_NESTING 8

void Cmd_TokenizeStringKernel(LocalClientNum_t localClientNum, ControllerIndex_t controllerIndex, itemDef_s *itemDef,
                              const char *text_in, int max_tokens, bool evalExpressions, CmdArgs *args);
#ifndef T6_STORE  // compiled out of the Store build (its inlined Cmd_EndTokenizedStringKernel, 1401AD860, has no check)
void AssertCmdArgsConsistency(const CmdArgs *args);
#endif
void *Sys_GetValue(int valueIndex);

// ---- qcommon/cmd.h's inline functions: each object has its own copy, its asserts naming cmd.h as that object saw
// it. These are cgame_mp/cg_consolecmds_mp.cpp's (Cmd_Argc, Cmd_Argv) and cmd.cpp's own (the rest) ----------------
#define CMD_H_CGAME "c:\\t6\\code\\src\\cgame_mp\\../qcommon/cmd.h"
#define CMD_H "c:\\t6\\code\\src\\qcommon\\cmd.h"

// qcommon/cmd.h:197 (inlined): this thread's command arguments
static inline CmdArgs *Cmd_Args(const char *file)
{
	CmdArgs *cmd_args = (CmdArgs *)Sys_GetValue(4);
	assert_in(file, 200, cmd_args != 0);
	return cmd_args;
}

// 0042DBA0  qcommon/cmd.h:207 (cgame_mp/cg_consolecmds_mp.cpp's copy)
// The current command's argument count.
int Cmd_Argc()
{
	CmdArgs *cmd_args = Cmd_Args(CMD_H_CGAME);
	bcassert_in(CMD_H_CGAME, 209, cmd_args->nesting, CMD_MAX_NESTING);
	return cmd_args->argc[cmd_args->nesting];
}

// 0042DC20  qcommon/cmd.h:223 (cgame_mp/cg_consolecmds_mp.cpp's copy)
// The current command's argument argIndex, or "" past the last.
const char *Cmd_Argv(int argIndex)
{
	CmdArgs *cmd_args = Cmd_Args(CMD_H_CGAME);
	bcassert_in(CMD_H_CGAME, 225, cmd_args->nesting, CMD_MAX_NESTING);
	assertf_in(CMD_H_CGAME, 226, (argIndex >= 0), "(argIndex) = %i", argIndex);
	if (argIndex >= cmd_args->argc[cmd_args->nesting])
		return "";
	return cmd_args->argv[cmd_args->nesting][argIndex];
}

// 006B2990 qcommon/cmd.cpp:1322
// The command named cmdName (case matters), or null.
cmd_function_s *Cmd_FindCommand(const char *cmdName)
{
	for (cmd_function_s *cmd = cmd_functions; cmd; cmd = cmd->next)
	{
		if (!strcmp(cmdName, cmd->name))
			return cmd;
	}
	return nullptr;
}

// 006B29E0 qcommon/cmd.cpp:1335
// Adds allocedCmd to the front of the list as cmdName, unless a command of that name is there already (which must be
// this same record).
void Cmd_AddCommandInternal(const char *cmdName, void (*function)(), cmd_function_s *allocedCmd)
{
	assert_at(1338, cmdName);
	cmd_function_s *cmd = Cmd_FindCommand(cmdName);
	if (cmd)
	{
		assert_at(1343, cmd == allocedCmd);
#ifndef T6_STORE
		if (function)
			Com_Printf(10, "Cmd_AddCommand: %s already defined\n", cmdName);
#endif
		return;
	}
	allocedCmd->name = cmdName;
	allocedCmd->function = function;
	allocedCmd->next = cmd_functions;
	cmd_functions = allocedCmd;
}

// 006B2710  qcommon/cmd.cpp:1245 (args in ESI: link-time code generation; inlined in the Store build)
// Pops the innermost tokenized string, freeing its arguments and text.
void Cmd_EndTokenizedStringKernel(CmdArgs *args)
{
#ifndef T6_STORE
	AssertCmdArgsConsistency(args);
#endif
	if (args->nesting == -1)
		return;
	bcassert_at(1251, args->nesting, CMD_MAX_NESTING);
	args->totalUsedArgvPool -= args->argc[args->nesting];
	args->totalUsedArgvPool -= args->argshift[args->nesting];
	args->totalUsedTextPool -= args->usedTextPool[args->nesting];
	--args->nesting;
#ifndef T6_STORE
	AssertCmdArgsConsistency(args);
#endif
}

// 006B2880  qcommon/cmd.cpp:1293 (inlined in the Store build)
// Tokenizes text_in as this thread's innermost command, without evaluating expressions.
void Cmd_TokenizeStringNoEval(const char *text_in)
{
	const int max_tokens = 512 - Cmd_Args(CMD_H)->totalUsedArgvPool;
	Cmd_TokenizeStringKernel((LocalClientNum_t)-1, (ControllerIndex_t)0, 0, text_in, max_tokens, false,
	                         Cmd_Args(CMD_H));
}

// 006B2910  qcommon/cmd.cpp:1304 (inlined in the Store build)
void Cmd_EndTokenizedString()
{
	Cmd_EndTokenizedStringKernel(Cmd_Args(CMD_H));
}

// 006B2C10  qcommon/cmd.cpp:1414
// Calls back with every command's name, newest first.
void Cmd_ForEach(void (*callback)(const char *))
{
	for (cmd_function_s *cmd = cmd_functions; cmd; cmd = cmd->next)
		callback(cmd->name);
}

// 006B2C40  qcommon/cmd.cpp:1423
void Cmd_ForEach(LocalClientNum_t localClientNum, void (*callback)(LocalClientNum_t, const char *))
{
	for (cmd_function_s *cmd = cmd_functions; cmd; cmd = cmd->next)
		callback(localClientNum, cmd->name);
}

extern "C" const char **FS_ListFiles(const char *path, const char *extension, int behavior, int *numfiles,
                                     int allocTrackType);  // qcommon/files.cpp (C linkage); FS_LIST_PURE_ONLY = 0

// 006B2C70  qcommon/cmd.cpp:1434
// The files a command completes its argument from (its autocomplete directory and extension); none for a command
// without them.
const char **Cmd_GetAutoCompleteFileList(const char *cmdName, int *fileCount, int allocTrackType)
{
	assert_at(1437, cmdName);
	assert_at(1438, fileCount);
	*fileCount = 0;
	cmd_function_s *cmd = Cmd_FindCommand(cmdName);
	if (!cmd || !cmd->autoCompleteDir || !cmd->autoCompleteExt)
		return nullptr;
	return FS_ListFiles(cmd->autoCompleteDir, cmd->autoCompleteExt, 0, fileCount, allocTrackType);
}

#ifdef T6_STORE
// The server's has a third argument, whether case matters; the Store's callers all pass false and its compiler dropped it.
bool Com_Filter(const char *filter, const char *name);

// 006B2D80  qcommon/cmd.cpp:1642 (140392910): lists the commands, or those a wildcard matches. The Store prints nothing.
void Cmd_List_f()
{
	const char *match = Cmd_Argc() > 1 ? Cmd_Argv(1) : nullptr;
	for (cmd_function_s *cmd = cmd_functions; cmd; cmd = cmd->next)
	{
		if (match)
			Com_Filter(match, cmd->name);
	}
}
#endif
