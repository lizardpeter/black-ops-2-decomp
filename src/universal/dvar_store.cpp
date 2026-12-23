// universal/dvar.cpp: the dvar functions the Store build keeps out of line, other than those in dvar_set_store.cpp.
//
// The Store's values travel by reference to a copy (DvarValue is 16 bytes), its set functions do nothing for a null
// dvar where the server asserts, and its registrations have no description argument but the bool's, int's and float's.
#define T6_SOURCE "universal/dvar.cpp"
#ifdef T6_STORE
#include "universal/dvar.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "qcommon/qcommon.h"
#include "universal/com_memory.h"

const dvar_t *_Dvar_RegisterString(const char *dvarName, const char *value, unsigned int flags);
const dvar_t *_Dvar_RegisterEnum(const char *dvarName, const char **valueList, int defaultIndex, unsigned int flags);
void Dvar_AssignCurrentStringValue(dvar_t *dvar, DvarValue *dest, const char *string);
void Dvar_SetVec4(const dvar_t *dvar, float x, float y, float z, float w);
void Dvar_SetCheatState();
bool Dvar_CompareNames(const dvar_t *dvar0, const dvar_t *dvar1);
dvar_t *Dvar_FindMalleableVar(long hash);
extern "C" int sscanf(const char *buffer, const char *format, ...);

// The standard library's introsort, as the original's std::sort instantiates it (14046DD50): it stays the original's.
namespace std
{
template <class Iterator, class Difference, class Predicate>
void _Sort_unchecked(Iterator first, Iterator last, Difference ideal, Predicate pred);
}

namespace
{
// qcommon/threads_interlock.h, inlined
void Sys_LockRead(FastCriticalSection *critSect)
{
	__sync_add_and_fetch(&critSect->readCount, 1);
	while (critSect->writeCount)
		Sleep(0);
}
void Sys_UnlockRead(FastCriticalSection *critSect)
{
	__sync_sub_and_fetch(&critSect->readCount, 1);
}
void Sys_LockWrite(FastCriticalSection *critSect)
{
	for (;;)
	{
		if (critSect->readCount == 0)
		{
			if (__sync_add_and_fetch(&critSect->writeCount, 1) == 1 && critSect->readCount == 0)
				return;
			__sync_sub_and_fetch(&critSect->writeCount, 1);
		}
		Sleep(0);
	}
}
void Sys_UnlockWrite(FastCriticalSection *critSect)
{
	__sync_sub_and_fetch(&critSect->writeCount, 1);
}

// The Store's compiler tests only for "not equal", so that a NaN is equal to anything
bool FloatsEqual(float a, float b)
{
	return !(a < b || a > b);
}
bool FloatsEqual(const DvarValue &a, const DvarValue &b, int lanes)
{
	for (int i = 0; i < lanes; ++i)
		if (!FloatsEqual(a.vector[i], b.vector[i]))
			return false;
	return true;
}

bool SameString(const char *existing, const char *string)
{
	return existing && (existing == string || !strcmp(string, existing));
}

const dvar_t *RegisterVariant(const char *dvarName, dvarType_t type, unsigned int flags, DvarValue value,
                              DvarLimits domain, const char *description)
{
	dvar_t *dvar = Dvar_FindMalleableVar(dvarName);
	if (!dvar)
		return Dvar_RegisterNew(dvarName, type, flags, value, domain, description);
	Dvar_Reregister(dvar, dvarName, type, flags, value, domain, description);
	return dvar;
}
}  // namespace

// 00771C10  universal/dvar.cpp:185 (14046A340)
bool Dvar_CompareNames(const dvar_t *dvar0, const dvar_t *dvar1)
{
	return I_stricmp(dvar0->name, dvar1->name) < 0;
}

// 007880C0  universal/dvar.cpp:194 (14046A360)
void Dvar_Sort()
{
	Sys_LockWrite(&g_dvarCritSect);
	if (!s_areDvarsSorted)
	{
		std::_Sort_unchecked(s_sortedDvars, s_sortedDvars + g_dvarCount, (long long)g_dvarCount, Dvar_CompareNames);
		s_areDvarsSorted = true;
	}
	Sys_UnlockWrite(&g_dvarCritSect);
}

// 00771D80  universal/dvar.cpp:345 (14046A440): a string the dvar already holds is shared, else a new copy is made
void Dvar_AssignCurrentStringValue(dvar_t *dvar, DvarValue *dest, const char *string)
{
	if (SameString(dvar->latched.string, string))
		dest->string = dvar->latched.string;
	else if (SameString(dvar->reset.string, string))
		dest->string = dvar->reset.string;
	else
		dest->string = CopyString(string);
}

// 00771F80  universal/dvar.cpp:369 (14046A520)
void Dvar_AssignResetStringValue(dvar_t *dvar, DvarValue *dest, const char *string)
{
	if (SameString(dvar->current.string, string))
		dest->string = dvar->current.string;
	else if (SameString(dvar->latched.string, string))
		dest->string = dvar->latched.string;
	else
		dest->string = CopyString(string);
}

// 007722D0  universal/dvar.cpp:425 (14046A6A0). An enum's index isn't checked against its strings (the server asserts).
const char *Dvar_ValueToString(const dvar_t *dvar, DvarValue value)
{
	switch (dvar->type)
	{
	case DVAR_TYPE_BOOL:
		return value.enabled ? "1" : "0";
	case DVAR_TYPE_FLOAT:
		return va("%g", (double)value.value);
	case DVAR_TYPE_FLOAT_2:
		return va("%g %g", (double)value.vector[0], (double)value.vector[1]);
	case DVAR_TYPE_FLOAT_3:
	case DVAR_TYPE_LINEAR_COLOR_RGB:
	case DVAR_TYPE_COLOR_XYZ:
		return va("%g %g %g", (double)value.vector[0], (double)value.vector[1], (double)value.vector[2]);
	case DVAR_TYPE_FLOAT_4:
		return va("%g %g %g %g", (double)value.vector[0], (double)value.vector[1], (double)value.vector[2],
		          (double)value.vector[3]);
	case DVAR_TYPE_INT:
		return va("%i", value.integer);
	case DVAR_TYPE_ENUM:
		if (dvar->domain.enumeration.stringCount)
			return dvar->domain.enumeration.strings[value.integer];
		return "";
	case DVAR_TYPE_STRING:
		return va("%s", value.string);
	case DVAR_TYPE_COLOR:
		return va("%g %g %g %g", (double)((float)value.color[0] * 0.003921569f),
		          (double)((float)value.color[1] * 0.003921569f), (double)((float)value.color[2] * 0.003921569f),
		          (double)((float)value.color[3] * 0.003921569f));
	case DVAR_TYPE_INT64:
		return va("%lli", value.integer64);
	default:
		return "";
	}
}

// 007728D0  universal/dvar.cpp:566 (14046AA10): up to four components, 0 for each one missing, clamped to 0 to 1
void Dvar_StringToColor(const char *string, unsigned char *color)
{
	vec4_t colorVec = {};
	sscanf(string, "%g %g %g %g", &colorVec.v[0], &colorVec.v[1], &colorVec.v[2], &colorVec.v[3]);
	for (int i = 0; i < 4; ++i)
	{
		float component = colorVec.v[i];
		if (component >= 1.0f)
			component = 1.0f;
		else if (!(component > 0.0f))  // <= 0, compiled so that a NaN gives 0
			component = 0.0f;
		color[i] = (unsigned char)(int)(component * 255.0f + 0.5f);  // rounded down (floorf): 0.5 to 255.5
	}
}

// 00773810  universal/dvar.cpp:1004 (14046B010)
int Dvar_ValuesEqual(dvarType_t type, DvarValue val0, DvarValue val1)
{
	switch (type)
	{
	case DVAR_TYPE_BOOL:
		return (unsigned char)val0.color[0] == (unsigned char)val1.color[0];  // enabled, compared as its byte
	case DVAR_TYPE_FLOAT:
		return FloatsEqual(val0, val1, 1);
	case DVAR_TYPE_FLOAT_2:
		return FloatsEqual(val0, val1, 2);
	case DVAR_TYPE_FLOAT_3:
	case DVAR_TYPE_LINEAR_COLOR_RGB:
	case DVAR_TYPE_COLOR_XYZ:
		return FloatsEqual(val0, val1, 3);
	case DVAR_TYPE_FLOAT_4:
		return FloatsEqual(val0, val1, 4);
	case DVAR_TYPE_INT:
	case DVAR_TYPE_ENUM:
	case DVAR_TYPE_COLOR:
		return val0.integer == val1.integer;
	case DVAR_TYPE_STRING:
		return !strcmp(val0.string, val1.string);
	case DVAR_TYPE_INT64:
		return val0.integer64 == val1.integer64;
	default:
		return 0;
	}
}

// 00773AB0  universal/dvar.cpp:1162 (14046B150). A string only the latched value held is freed after the new one is in.
void Dvar_SetLatchedValue(dvar_t *dvar, DvarValue value)
{
	switch (dvar->type)
	{
	case DVAR_TYPE_FLOAT_2:
		dvar->latched.vector[0] = value.vector[0];
		dvar->latched.vector[1] = value.vector[1];
		break;
	case DVAR_TYPE_FLOAT_3:
	case DVAR_TYPE_LINEAR_COLOR_RGB:
	case DVAR_TYPE_COLOR_XYZ:
		dvar->latched.vector[0] = value.vector[0];
		dvar->latched.vector[1] = value.vector[1];
		dvar->latched.vector[2] = value.vector[2];
		break;
	case DVAR_TYPE_FLOAT_4:
		dvar->latched.vector[0] = value.vector[0];
		dvar->latched.vector[1] = value.vector[1];
		dvar->latched.vector[2] = value.vector[2];
		dvar->latched.vector[3] = value.vector[3];
		break;
	case DVAR_TYPE_STRING:
	{
		const char *oldString = dvar->latched.string;
		if (oldString == value.string)
			break;
		// Dvar_ShouldFreeLatchedString, inlined
		const bool shouldFree = oldString && oldString != dvar->current.string && oldString != dvar->reset.string;
		// Dvar_AssignLatchedStringValue, inlined
		if (SameString(dvar->current.string, value.string))
			dvar->latched.string = dvar->current.string;
		else if (SameString(dvar->reset.string, value.string))
			dvar->latched.string = dvar->reset.string;
		else
			dvar->latched.string = CopyString(value.string);
		if (shouldFree)
			FreeString(oldString);
		break;
	}
	default:
		dvar->latched = value;
		break;
	}
}

// 00773C90  universal/dvar.cpp:1474 (14046B830): the hash alone tells two names apart (records/bugs.tsv B0045)
dvar_t *Dvar_FindMalleableVar(long hash)
{
	Sys_LockRead(&g_dvarCritSect);
	for (dvar_t *var = s_dvarHashTable[hash & 0x3FF]; var; var = var->hashNext)
	{
		if (var->hash == hash)
		{
			Sys_UnlockRead(&g_dvarCritSect);
			return var;
		}
	}
	Sys_UnlockRead(&g_dvarCritSect);
	return nullptr;
}

// 00773D50  universal/dvar.cpp:1494 (14046B8B0)
dvar_t *Dvar_FindMalleableVar(const char *dvarName)
{
	int hash = 0;
	if (dvarName)
	{
		hash = 0x1505;
		for (const char *c = dvarName; *c; ++c)
			hash = hash * 0x21 + tolower(*c);
	}
	return Dvar_FindMalleableVar((long)hash);
}

// 00776E60  universal/dvar.cpp:2804 (14046C4C0)
const dvar_t *_Dvar_RegisterBool(const char *dvarName, bool value, unsigned int flags, const char *description)
{
	DvarValue dvarValue;
	dvarValue.unsignedInt = (unsigned char)value;
	DvarLimits domain;
	domain.integer64.min = 0;
	domain.integer64.max = 0;
	return RegisterVariant(dvarName, DVAR_TYPE_BOOL, flags, dvarValue, domain, description);
}

// 00776EC0  universal/dvar.cpp:2816 (14046C580). As in _Dvar_RegisterFloat, what the value and the domain don't use is
// left as the stack had it, in the ones below too.
const dvar_t *_Dvar_RegisterInt(const char *dvarName, int value, int min, int max, unsigned int flags,
                                const char *description)
{
	DvarValue dvarValue;
	dvarValue.integer = value;
	DvarLimits domain;
	domain.integer.min = min;
	domain.integer.max = max;
	return RegisterVariant(dvarName, DVAR_TYPE_INT, flags, dvarValue, domain, description);
}

// 00777200  universal/dvar.cpp:2887 (14046CA30)
const dvar_t *_Dvar_RegisterString(const char *dvarName, const char *value, unsigned int flags)
{
	DvarValue dvarValue;
	dvarValue.string = value;
	DvarLimits domain;
	domain.integer64.min = 0;
	domain.integer64.max = 0;
	return RegisterVariant(dvarName, DVAR_TYPE_STRING, flags, dvarValue, domain, "");
}

// 007772E0  universal/dvar.cpp:2902 (14046CAF0)
const dvar_t *_Dvar_RegisterEnum(const char *dvarName, const char **valueList, int defaultIndex, unsigned int flags)
{
	DvarLimits domain;
	domain.enumeration.stringCount = 0;
	domain.enumeration.strings = valueList;
	while (valueList[domain.enumeration.stringCount])
		++domain.enumeration.stringCount;
	DvarValue dvarValue;
	dvarValue.integer = defaultIndex;
	return RegisterVariant(dvarName, DVAR_TYPE_ENUM, flags, dvarValue, domain, "");
}

// 007777A0  universal/dvar.cpp:2993 (14046CDF0): any type but an int or an enum is given the number as text
void Dvar_SetIntFromSource(const dvar_t *dvar, int value, DvarSetSource source)
{
	if (!dvar || !dvar->name)
		return;
	DvarValue newValue;
	char string[32];
	if (dvar->type == DVAR_TYPE_INT || dvar->type == DVAR_TYPE_ENUM)
	{
		newValue.integer = value;
	}
	else
	{
		Com_sprintf(string, sizeof(string), "%i", value);
		newValue.string = string;
	}
	Dvar_SetVariant(const_cast<dvar_t *>(dvar), newValue, source);
}

// 007779C0  universal/dvar.cpp:3049 (14046CEF0)
void Dvar_SetFloatFromSource(const dvar_t *dvar, float value, DvarSetSource source)
{
	if (!dvar || !dvar->name)
		return;
	DvarValue newValue;
	char string[32];
	if (dvar->type == DVAR_TYPE_FLOAT)
	{
		newValue.value = value;
	}
	else
	{
		Com_sprintf(string, sizeof(string), "%g", (double)value);
		newValue.string = string;
	}
	Dvar_SetVariant(const_cast<dvar_t *>(dvar), newValue, source);
}

// 00778400  universal/dvar.cpp:3276 (14046CF80, Dvar_SetVec4FromSource inlined)
void Dvar_SetVec4(const dvar_t *dvar, float x, float y, float z, float w)
{
	if (!dvar || !dvar->name)
		return;
	DvarValue newValue;
	char string[128];
	if (dvar->type == DVAR_TYPE_FLOAT_4)
	{
		newValue.vector[0] = x;
		newValue.vector[1] = y;
		newValue.vector[2] = z;
		newValue.vector[3] = w;
	}
	else
	{
		Com_sprintf(string, sizeof(string), "%g %g %g %g", (double)x, (double)y, (double)z, (double)w);
		newValue.string = string;
	}
	Dvar_SetVariant(const_cast<dvar_t *>(dvar), newValue, DVAR_SOURCE_INTERNAL);
}

// 007787D0  universal/dvar.cpp:3494 (14046D4B0): every cheat dvar goes back to its default
void Dvar_SetCheatState()
{
	Sys_LockRead(&g_dvarCritSect);
	for (int i = 0; i < g_dvarCount; ++i)
	{
		dvar_t *dvar = &s_dvarPool[i];
		if (dvar->flags & DVAR_CHEAT)
			Dvar_SetVariant(dvar, dvar->reset, DVAR_SOURCE_INTERNAL);
	}
	Sys_UnlockRead(&g_dvarCritSect);
}
#endif
