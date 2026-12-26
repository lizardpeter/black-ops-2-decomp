// The Store inlines both mode checks and Dvar_GetBool. Use the existing implementations on the host.
#include <stdlib.h>
#include "universal/dvar.h"

bool Demo_IsEnabled();
const dvar_t *demo_enabled;
const dvar_t *demo_recordPrivateMatch;
int sSessionModeState;
extern "C" { unsigned int store_143ED8224; }
static bool exitAfterConnect;
static int calls;

bool G_ExitAfterConnectPaths()
{
	++calls;
	return exitAfterConnect;
}

extern "C" __attribute__((ms_abi)) bool EnabledExit()
{
	return G_ExitAfterConnectPaths();
}

extern "C" __attribute__((ms_abi)) int EnabledAtoi(const char *s)
{
	return atoi(s);
}

static const dvar_t *makeDvar(dvar_t &dvar, int value)
{
	if (!value)
		return nullptr;
	if (value <= 2)
	{
		dvar.type = DVAR_TYPE_BOOL;
		dvar.current.enabled = value == 2;
	}
	else
	{
		dvar.type = DVAR_TYPE_STRING;
		dvar.current.string = value == 3 ? "0" : " -7rest";
	}
	return &dvar;
}

extern "C" int EnabledRun(char *base, const unsigned int *rva, bool exit, int session, int mode, int enable, int record)
{
	static dvar_t enabled, privateMatch;
	exitAfterConnect = exit;
	sSessionModeState = session;
	store_143ED8224 = mode;
	demo_enabled = makeDvar(enabled, enable);
	demo_recordPrivateMatch = makeDvar(privateMatch, record);
	calls = 0;
	if (base)
	{
		*reinterpret_cast<int *>(base + rva[1]) = session;
		*reinterpret_cast<int *>(base + rva[2]) = mode;
		*reinterpret_cast<const dvar_t **>(base + rva[3]) = demo_enabled;
		*reinterpret_cast<const dvar_t **>(base + rva[4]) = demo_recordPrivateMatch;
	}
	using Original = bool (__attribute__((ms_abi)) *)();
	const bool result = base ? reinterpret_cast<Original>(base + rva[0])() : Demo_IsEnabled();
	return calls * 2 + result;
}
