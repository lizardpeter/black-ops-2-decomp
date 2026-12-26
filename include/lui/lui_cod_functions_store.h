// lui/lui_cod_functions.cpp, Store builds: what the files with the functions the LUI menus call share. A function is
// called with the Lua state, its arguments numbered from 1, and returns how many values it leaves for Lua.
#pragma once
#ifdef T6_STORE
#include "lui/hks.h"
#include "qcommon/qcommon.h"

enum luiReturnCount_e
{
	LUI_RETURN_0 = 0,  // names made up
	LUI_RETURN_1 = 1,
	LUI_RETURN_2 = 2,
};

extern "C" long long _atoi64(const char *string);
extern "C" int atoi(const char *string);

namespace LUI
{
// names made up: the arguments nearly every function starts with
static inline ControllerIndex_t LUI_ToController(lua_State *luaVM, int index)
{
	return (ControllerIndex_t)lua_tointeger(luaVM, index);
}

static inline unsigned long long LUI_ToXuid(lua_State *luaVM, int index)  // as text: Lua's numbers are floats
{
	return (unsigned long long)_atoi64(lua_tostring(luaVM, index));
}
}
#endif
