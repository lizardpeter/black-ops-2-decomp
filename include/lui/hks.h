// Havok Script (hks), the Lua 5.1 virtual machine the LUI menus run on, as the game's own code uses it: the Lua C API
// functions it calls and the ones its headers inline (pushing a number or a boolean, popping) on the value stack.
// Only what reconstructed code needs so far, from the Store build (the reference server build has no LUI). The
// function names are Lua's: the Store build has no symbols for them.
#pragma once

#include <stddef.h>

enum
{
	LUA_REGISTRYINDEX = -10000,
	LUA_ENVIRONINDEX = -10001,
	LUA_GLOBALSINDEX = -10002,
};

// A value's type tag (the low four bits of HksObject::t)
enum HksObjectType : unsigned int
{
	TNIL = 0,
	TBOOLEAN = 1,
	TLIGHTUSERDATA = 2,
	TNUMBER = 3,  // hks numbers are floats
	TSTRING = 4,
	TTABLE = 5,
	TIFUNCTION = 9,   // a Lua function
	TCFUNCTION = 10,  // a C function
};

struct HksObject
{
	unsigned int t;
	union
	{
		void *ptr;
		float number;
		int boolean;
		unsigned long long bits;
	} v;
};
static_assert(sizeof(HksObject) == 16, "HksObject");

struct lua_State
{
	unsigned char unknown0[0x10];
	unsigned char *global;  // the state all threads share; the registry is in it
	unsigned char unknown18[0x48 - 0x10 - sizeof(void *)];
	HksObject *top;   // the first free stack slot
	HksObject *base;  // the running function's first argument
#ifdef T6_STORE
	unsigned char unknown58[0x70 - 0x58];
	HksObject globals;      // the table of the global variables
	HksObject environment;  // where the running function's environment is put to be read
#endif
};
#if __SIZEOF_POINTER__ == 8
static_assert(__builtin_offsetof(lua_State, top) == 0x48, "lua_State::top");
#ifdef T6_STORE
static_assert(__builtin_offsetof(lua_State, globals) == 0x70 && __builtin_offsetof(lua_State, environment) == 0x80, "lua_State");
#endif
#endif

void lua_getfield(lua_State *s, int index, const char *k);
int lua_isfunction(lua_State *s, int index);
int lua_toboolean(lua_State *s, int index);
int lua_tointeger(lua_State *s, int index);  // Store MP 140218A80
const char *lua_tostring(lua_State *s, int index);  // Store MP 140218B90
int lua_pcall(lua_State *s, int nargs, int nresults, int errfunc);
#ifdef T6_STORE
float lua_tonumber(lua_State *s, int index);        // Store MP 140218970
void *lua_touserdata(lua_State *s, int index);      // Store MP 140662630
int lua_isboolean(lua_State *s, int index);         // Store MP 140662210
void lua_settable(lua_State *s, int index);         // Store MP 140218F80
void hksi_lua_pushlstring(lua_State *s, const char *string, size_t length);  // Store MP 140126780
void *hks_newtable(lua_State *s, int arraySize, int hashSize);  // Store MP 140681180, name made up
int hks_str2number(const char *string, size_t length, float *number);  // Store MP 1406984B0, name made up
void *lua_newuserdata(lua_State *s, size_t size);                      // Store MP 14069EA10
int lua_setmetatable(lua_State *s, int index);                         // Store MP 140218EA0

struct HksString  // what a string value points to; only what is used here is named
{
	unsigned char unknown0[8];
	unsigned long long length;  // the top two bits are flags
	unsigned char unknown10[4];
	char text[1];
};
static_assert(__builtin_offsetof(HksString, text) == 0x14, "HksString");
#endif

// Inlined by hks's header: no check that the stack has room (the caller's frame always does).
inline void lua_pushnumber(lua_State *s, float n)
{
	HksObject *top = s->top;
	top->t = TNUMBER;
	top->v.number = n;
	s->top = top + 1;
}

inline void lua_pushboolean(lua_State *s, int b)
{
	HksObject *top = s->top;
	top->v.boolean = b;
	top->t = TBOOLEAN;
	s->top = top + 1;
}

inline void lua_pushnil(lua_State *s)
{
	HksObject *top = s->top;
	top->t = TNIL;
	s->top = top + 1;
}

#ifdef T6_STORE
inline void lua_pushlightuserdata(lua_State *s, void *p)
{
	HksObject *top = s->top;
	top->v.ptr = p;
	top->t = TLIGHTUSERDATA;
	s->top = top + 1;
}

inline void lua_pushstring(lua_State *s, const char *string)
{
	if (!string)
	{
		lua_pushnil(s);
		return;
	}
	size_t length = 0;
	while (string[length])
		++length;
	hksi_lua_pushlstring(s, string, length);
}

inline void lua_createtable(lua_State *s, int arraySize, int hashSize)
{
	HksObject table;
	table.v.ptr = hks_newtable(s, arraySize, hashSize);
	table.t = TTABLE;
	HksObject *top = s->top;
	*top = table;
	s->top = top + 1;
}

inline int lua_gettop(lua_State *s) { return (int)(s->top - s->base); }

// Inlined for an argument (an index above 0): a number, or a string that reads as one
inline int lua_isnumber(lua_State *s, int index)
{
	const HksObject *object = s->base + index - 1;
	if (object >= s->top)
		return 0;
	const unsigned int type = object->t & 15;
	if (type == TNUMBER)
		return 1;
	if (type != TSTRING)
		return 0;
	const HksString *string = static_cast<const HksString *>(object->v.ptr);
	float number;
	return hks_str2number(string->text, string->length & 0x3FFFFFFFFFFFFFFF, &number);
}

inline int lua_isstring(lua_State *s, int index)  // an argument again; a number will do
{
	const HksObject *object = s->base + index - 1;
	return object < s->top && ((object->t & 15) == TNUMBER || (object->t & 15) == TSTRING);
}
#endif

inline void lua_pop(lua_State *s, int n) { s->top -= n; }
