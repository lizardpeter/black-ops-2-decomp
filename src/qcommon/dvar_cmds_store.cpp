// qcommon/dvar_cmds.cpp: the dvar console commands as the Store builds have them.
//
// The console's prints are gone, not what was worked out for them.
#define T6_SOURCE "qcommon/dvar_cmds.cpp"
#ifdef T6_STORE
#include "qcommon/qcommon.h"
#include "universal/dvar.h"
#include "universal/q_shared.h"
#include "win32/win_shared.h"

const dvar_t *_Dvar_RegisterString(const char *dvarName, const char *value, unsigned int flags);
void Dvar_SetFromStringFromSource(const dvar_t *dvar, const char *string, DvarSetSource source);
bool Dvar_IsValidName(const char *dvarName);
bool Dvar_ToggleInternal();
// The server's has a third argument, whether case matters; the Store's callers all pass false and its compiler dropped it.
bool Com_Filter(const char *filter, const char *name);
void FS_Printf(int h, const char *fmt, ...);
void Dvar_ListSingle(const dvar_t *dvar, void *userData);
void Com_DvarDumpSingle(const dvar_t *dvar, void *userData);

struct DvarDumpInfo
{
	int count;
	int channel;
	const char *match;
};
static_assert(__builtin_offsetof(DvarDumpInfo, match) == 8, "DvarDumpInfo (Store)");  // 1403A8EB6

namespace
{
// universal/dvar.cpp's, inlined here
const char *Dvar_GetName(const dvar_t *dvar)
{
	return dvar ? dvar->name : "";
}
unsigned int Dvar_GetFlags(const dvar_t *dvar)
{
	return dvar ? dvar->flags : 0;
}
void Dvar_ForEach(void (*callback)(const dvar_t *, void *), void *userData)
{
	Dvar_Sort();
	for (int i = 0; i < g_dvarCount; ++i)
		callback(s_sortedDvars[i], userData);
}
}  // namespace

// 006C3320  qcommon/dvar_cmds.cpp:377 (1403A88C0): the new value is still turned into text for the print
void Dvar_TogglePrint_f()
{
	if (!Dvar_ToggleInternal())
		return;
	Dvar_DisplayableValue(Dvar_FindVar(Cmd_Argv(1)));
}

// 006C3900  qcommon/dvar_cmds.cpp:608 (1403A8AA0, Dvar_SetCommand inlined)
void Dvar_SetToTime_f()
{
	if (Cmd_Argc() < 2 || !Dvar_IsValidName(Cmd_Argv(1)))
		return;
	const char *string = va("%i", Sys_Milliseconds());
	const char *dvarName = Cmd_Argv(1);
	if (const dvar_t *dvar = Dvar_FindVar(dvarName))
		Dvar_SetFromStringFromSource(dvar, string, DVAR_SOURCE_EXTERNAL);
	else
		_Dvar_RegisterString(dvarName, string, DVAR_EXTERNAL);
}

// 006C39B0  qcommon/dvar_cmds.cpp:653 (1403A8C20): the config file's line for a dvar that is kept
void Dvar_WriteSingleVariable(const dvar_t *dvar, void *userData)
{
	if (!I_stricmp(Dvar_GetName(dvar), "cl_cdkey") || !(Dvar_GetFlags(dvar) & DVAR_ARCHIVE))
		return;
	const int f = *(int *)userData;
	FS_Printf(f, "seta %s \"%s\"\n", dvar->name, Dvar_DisplayableLatchedValue(dvar));
}

// 006C3A30  qcommon/dvar_cmds.cpp:686 (1403A8D10): not for a cheat, read only or external dvar
void Dvar_WriteSingleDefault(const dvar_t *dvar, void *userData)
{
	if (!I_stricmp(Dvar_GetName(dvar), "cl_cdkey") || (Dvar_GetFlags(dvar) & (DVAR_EXTERNAL | DVAR_CHEAT | 1 << 6)))
		return;
	const int f = *(int *)userData;
	FS_Printf(f, "set %s \"%s\"\n", dvar->name, Dvar_DisplayableResetValue(dvar));
}

// 006C3AB0  qcommon/dvar_cmds.cpp:716 (1403A8E00): all that is left is the test of its name
void Dvar_ListSingle(const dvar_t *dvar, void *userData)
{
	if (userData)
		Com_Filter((const char *)userData, Dvar_GetName(dvar));
}

// 006C3C80  qcommon/dvar_cmds.cpp:783 (1403A8E20)
void Dvar_List_f()
{
	const char *match = Cmd_Argc() > 1 ? Cmd_Argv(1) : nullptr;
	Dvar_ForEach(Dvar_ListSingle, (void *)match);
}

// 006C3CC0  qcommon/dvar_cmds.cpp:827 (1403A8EB0)
void Com_DvarDumpSingle(const dvar_t *dvar, void *userData)
{
	DvarDumpInfo *dvarDumpInfo = (DvarDumpInfo *)userData;
	char message[2048];
	++dvarDumpInfo->count;
	if (dvarDumpInfo->match && !Com_Filter(dvarDumpInfo->match, Dvar_GetName(dvar)))
		return;
	if (Dvar_HasLatchedValue(dvar))
	{
		const char *latched = Dvar_DisplayableLatchedValue(dvar);
		const char *current = Dvar_DisplayableValue(dvar);
		Com_sprintf(message, sizeof(message), "      %s \"%s\" -- latched \"%s\"\n", dvar->name, current, latched);
	}
	else
	{
		Com_sprintf(message, sizeof(message), "      %s \"%s\"\n", dvar->name, Dvar_DisplayableValue(dvar));
	}
}

// 006C3E70  qcommon/dvar_cmds.cpp:875 (1403A90A0, Com_DvarDump inlined)
void Dvar_Dump_f()
{
	char summary[128];
	DvarDumpInfo dvarDumpInfo;
	dvarDumpInfo.match = Cmd_Argc() > 1 ? Cmd_Argv(1) : nullptr;
	dvarDumpInfo.count = 0;
	dvarDumpInfo.channel = 0;
	Dvar_ForEach(Com_DvarDumpSingle, &dvarDumpInfo);
	Com_sprintf(summary, sizeof(summary), "\n%i total dvars\n%i dvar indexes\n", dvarDumpInfo.count, g_dvarCount);
}
#endif
