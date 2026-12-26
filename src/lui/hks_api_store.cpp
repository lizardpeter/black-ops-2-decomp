// lui/hks.h's functions that the Store keeps out of line: the Lua C API of Havok Script, as the game's code calls it.
// No symbols: the names are Lua's. An index above 0 is an argument, below 0 a place from the stack's top, and below
// -9999 the registry, the running function's environment, the globals, or a value the function was made with.
#ifdef T6_STORE

#include <xmmintrin.h>

#include "lui/hks.h"

enum { HKS_REGISTRY = 0x1E0 };  // name made up: where the global state has the registry

struct HksClosure  // a C function's; only what is used here is named
{
	unsigned char unknown0[0x18];
	void *environment;
	unsigned char unknown20[0x30 - 0x20];
	HksObject upvalues[1];
};
static_assert(__builtin_offsetof(HksClosure, upvalues) == 0x30, "HksClosure");

const char *hks_obj_tolstring(lua_State *s, HksObject *object, size_t *length);
int hks_obj_setmetatable(lua_State *s, const HksObject *object, const HksObject *metatable);
HksObject hks_obj_gettable(lua_State *s, const HksObject *table, const HksObject *key);

// Inlined in each of the functions below (name made up)
static inline HksObject *hks_specialIndex(lua_State *s, int index)
{
	if (index == LUA_REGISTRYINDEX)
		return reinterpret_cast<HksObject *>(s->global + HKS_REGISTRY);
	if (index == LUA_GLOBALSINDEX)
		return &s->globals;
	HksClosure *closure = static_cast<HksClosure *>(s->base[-1].v.ptr);
	if (index == LUA_ENVIRONINDEX)
	{
		s->environment.v.ptr = closure->environment;
		s->environment.t = TTABLE;
		return &s->environment;
	}
	return &closure->upvalues[LUA_GLOBALSINDEX - 1 - index];
}

// The value at an index, or null when the stack has none there (name made up)
static inline HksObject *hks_index(lua_State *s, int index)
{
	if (index <= LUA_REGISTRYINDEX)
		return hks_specialIndex(s, index);
	if (index > 0)
	{
		HksObject *object = &s->base[index - 1];
		return object < s->top ? object : nullptr;
	}
	if (index == 0)
		return nullptr;
	HksObject *object = &s->top[index];
	return object >= s->base ? object : nullptr;
}

// 140662570: 0 for nil, false and no value
int lua_toboolean(lua_State *s, int index)
{
	const HksObject *object = hks_index(s, index);
	if (!object || (object->t & 15) == TNIL)
		return 0;
	return (object->t & 15) != TBOOLEAN || object->v.boolean;
}

// 140662210
int lua_isboolean(lua_State *s, int index)
{
	const HksObject *object = hks_index(s, index);
	return object && (object->t & 15) == TBOOLEAN;
}

// 1406623F0: a Lua function or a C one
int lua_isfunction(lua_State *s, int index)
{
	const HksObject *object = hks_index(s, index);
	return object && ((object->t & 15) == TIFUNCTION || (object->t & 15) == TCFUNCTION);
}

// A number, or a string that reads as one; 0 for the rest (inlined in the next two; name made up)
static inline float hks_obj_tonumber(const HksObject *object)
{
	if ((object->t & 15) == TNUMBER)
		return object->v.number;
	if ((object->t & 15) == TSTRING)
	{
		const HksString *string = static_cast<const HksString *>(object->v.ptr);
		float number;
		if (hks_str2number(string->text, string->length & 0x3FFFFFFFFFFFFFFF, &number))
			return number;
	}
	return 0.0f;
}

// 140218970
float lua_tonumber(lua_State *s, int index)
{
	const HksObject *object = hks_index(s, index);
	return object ? hks_obj_tonumber(object) : 0.0f;
}

// 140218A80
int lua_tointeger(lua_State *s, int index)
{
	const HksObject *object = hks_index(s, index);
	return object ? _mm_cvttss_si32(_mm_set_ss(hks_obj_tonumber(object))) : 0;
}

// 140218B90
const char *lua_tostring(lua_State *s, int index)
{
	HksObject *object = hks_index(s, index);
	return object ? hks_obj_tolstring(s, object, nullptr) : nullptr;
}

// 140662630: a light user datum's pointer, or a full one's data
void *lua_touserdata(lua_State *s, int index)
{
	enum { TUSERDATA = 7, HKS_USERDATA_HEADER = 0x20 };
	const HksObject *object = hks_index(s, index);
	if (!object)
		return nullptr;
	if ((object->t & 15) == TUSERDATA)
		return static_cast<unsigned char *>(object->v.ptr) + HKS_USERDATA_HEADER;
	return (object->t & 15) == TLIGHTUSERDATA ? object->v.ptr : nullptr;
}

// 140218EA0: the table on the stack's top becomes the metatable of the value at the index
int lua_setmetatable(lua_State *s, int index)
{
	if (const HksObject *object = hks_index(s, index))
	{
		hks_obj_setmetatable(s, object, s->top - 1);
		--s->top;
	}
	return 1;
}

// 140492660: leaves the table's value under the name on the stack; the index isn't checked
void lua_getfield(lua_State *s, int index, const char *k)
{
	const HksObject *object;
	if (index <= LUA_REGISTRYINDEX)
		object = hks_specialIndex(s, index);
	else if (index > 0)
		object = &s->base[index - 1];
	else
		object = &s->top[index];
	const HksObject table = *object;
	lua_pushstring(s, k);
	const HksObject key = s->top[-1];
	const HksObject value = hks_obj_gettable(s, &table, &key);
	s->top[-1] = value;
}
#endif
