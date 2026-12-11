// universal/dvar.cpp (CoDMPServer_PC: dvar.obj)
//
// Console variables. So far the typed getters: each reads its own type and converts from the others (the server
// warns when it has to; the Store revision converts silently).
#define T6_ASSERT_DIR "c:\\t6\\code\\src\\universal\\"
#define T6_ASSERT_FILE T6_ASSERT_DIR "dvar.cpp"
#define T6_SOURCE "universal/dvar.cpp"

#include "universal/dvar.h"

#include <ctype.h>
#include <float.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "qcommon/qcommon.h"
#include "universal/com_memory.h"
#include "t6_assert.h"
#include "t6_compiler.h"
#include "t6_static.h"

#ifdef T6_STORE
#include <windows.h>
#endif

T6_STATIC const char *s_dvarTypeNames[DVAR_TYPE_COUNT] T6_AT("", "s_dvarTypeNames");
#ifndef T6_STORE  // a global in the Store build (universal/dvar.h)
T6_STATIC dvar_t *s_sortedDvars[0x1000] T6_AT("", "s_sortedDvars");
#endif

// 00788190  universal/dvar.cpp:223
// Calls back with every dvar's name, in sorted order.
void Dvar_ForEachName(void (*callback)(const char *))
{
	Dvar_Sort();
	for (int dvarIter = 0; dvarIter < g_dvarCount; ++dvarIter)
	{
		const dvar_t *dvar = s_sortedDvars[dvarIter];
		callback(dvar ? dvar->name : "");
	}
}

// 007881E0  universal/dvar.cpp:233
void Dvar_ForEachName(LocalClientNum_t localClientNum, void (*callback)(LocalClientNum_t, const char *))
{
	Dvar_Sort();
	for (int dvarIter = 0; dvarIter < g_dvarCount; ++dvarIter)
	{
		const dvar_t *dvar = s_sortedDvars[dvarIter];
		callback(localClientNum, dvar ? dvar->name : "");
	}
}

// 007725F0  universal/dvar.cpp:473
bool Dvar_StringToBool(const char *string)
{
	assert_at(474, string);
	return atoi(string) != 0;
}

// 00772630  universal/dvar.cpp:480
int Dvar_StringToInt(const char *string)
{
	assert_at(481, string);
	return atoi(string);
}

// 00772690  universal/dvar.cpp:494
// atof's double comes back unrounded on the x86 server (ST0); the Store rounds it to float.
X87_MATH float Dvar_StringToFloat(const char *string)
{
	assert_at(495, string);
	return atof(string);
}

// 00772BA0  universal/dvar.cpp:640
const char *Dvar_DisplayableValue(const dvar_t *dvar)
{
	assert_at(641, dvar);
	return Dvar_ValueToString(dvar, dvar->current);
}

// 00772BF0  universal/dvar.cpp:648
const char *Dvar_DisplayableResetValue(const dvar_t *dvar)
{
	assert_at(649, dvar);
	return Dvar_ValueToString(dvar, dvar->reset);
}

// 00772C40  universal/dvar.cpp:656
const char *Dvar_DisplayableLatchedValue(const dvar_t *dvar)
{
	assert_at(657, dvar);
	return Dvar_ValueToString(dvar, dvar->latched);
}

extern "C" int _snprintf(char *buffer, size_t count, const char *format, ...);

// 00773270  universal/dvar.cpp:826 (components in ESI, the domain, outBuffer in EDX, outBufferLen in ECX)
void Dvar_VectorDomainToString(int components, DvarLimits domain, char *outBuffer, int outBufferLen)
{
	if (domain.vector.min == -FLT_MAX)
	{
		if (domain.vector.max == FLT_MAX)
			_snprintf(outBuffer, outBufferLen, "Domain is any %iD vector", components);
		else
			_snprintf(outBuffer, outBufferLen, "Domain is any %iD vector with components %g or smaller", components,
			          (double)domain.vector.max);
	}
	else if (domain.vector.max == FLT_MAX)
		_snprintf(outBuffer, outBufferLen, "Domain is any %iD vector with components %g or bigger", components,
		          (double)domain.vector.min);
	else
		_snprintf(outBuffer, outBufferLen, "Domain is any %iD vector with components from %g to %g", components,
		          (double)domain.vector.min, (double)domain.vector.max);
}

// 00773320  universal/dvar.cpp:845 (type, then the domain, outBuffer in EDI, outBufferLen in EAX, outLineCount)
// The domain in words ("Domain is ..."), always terminated; an enum's choices one per line, counted into
// outLineCount when given.
const char *Dvar_DomainToString_Internal(dvarType_t type, DvarLimits domain, char *outBuffer, int outBufferLen,
                                         int *outLineCount)
{
	assert_at(851, outBufferLen > 0);
	char *const outBufferEnd = &outBuffer[outBufferLen];
	if (outLineCount)
		*outLineCount = 0;
	switch (type)
	{
	case DVAR_TYPE_BOOL:
		_snprintf(outBuffer, outBufferLen, "Domain is 0 or 1");
		break;
	case DVAR_TYPE_FLOAT:
		if (domain.value.min == -FLT_MAX)
		{
			if (domain.value.max == FLT_MAX)
				_snprintf(outBuffer, outBufferLen, "Domain is any number");
			else
				_snprintf(outBuffer, outBufferLen, "Domain is any number %g or smaller", (double)domain.value.max);
		}
		else if (domain.value.max == FLT_MAX)
			_snprintf(outBuffer, outBufferLen, "Domain is any number %g or bigger", (double)domain.value.min);
		else
			_snprintf(outBuffer, outBufferLen, "Domain is any number from %g to %g", (double)domain.value.min,
			          (double)domain.value.max);
		break;
	case DVAR_TYPE_FLOAT_2:
		Dvar_VectorDomainToString(2, domain, outBuffer, outBufferLen);
		break;
	case DVAR_TYPE_FLOAT_3:
	case DVAR_TYPE_LINEAR_COLOR_RGB:
	case DVAR_TYPE_COLOR_XYZ:
		Dvar_VectorDomainToString(3, domain, outBuffer, outBufferLen);
		break;
	case DVAR_TYPE_FLOAT_4:
		Dvar_VectorDomainToString(4, domain, outBuffer, outBufferLen);
		break;
	case DVAR_TYPE_INT:
		if (domain.integer.min == INT_MIN)
		{
			if (domain.integer.max == INT_MAX)
				_snprintf(outBuffer, outBufferLen, "Domain is any integer");
			else
				_snprintf(outBuffer, outBufferLen, "Domain is any integer %i or smaller", domain.integer.max);
		}
		else if (domain.integer.max == INT_MAX)
			_snprintf(outBuffer, outBufferLen, "Domain is any integer %i or bigger", domain.integer.min);
		else
			_snprintf(outBuffer, outBufferLen, "Domain is any integer from %i to %i", domain.integer.min,
			          domain.integer.max);
		break;
	case DVAR_TYPE_ENUM:
	{
		int charsWritten = _snprintf(outBuffer, outBufferEnd - outBuffer, "Domain is one of the following:");
		if (charsWritten < 0)
			break;
		char *outBufferWalk = &outBuffer[charsWritten];
		for (int stringIndex = 0; stringIndex < domain.enumeration.stringCount; ++stringIndex)
		{
			charsWritten = _snprintf(outBufferWalk, outBufferEnd - outBufferWalk, "\n  %2i: %s", stringIndex,
			                         domain.enumeration.strings[stringIndex]);
			if (charsWritten < 0)
				break;
			if (outLineCount)
				++*outLineCount;
			outBufferWalk += charsWritten;
		}
		break;
	}
	case DVAR_TYPE_STRING:
		_snprintf(outBuffer, outBufferLen, "Domain is any text");
		break;
	case DVAR_TYPE_COLOR:
		_snprintf(outBuffer, outBufferLen, "Domain is any 4-component color, in RGBA format");
		break;
	case DVAR_TYPE_INT64:
		if (domain.integer64.min == LLONG_MIN)
		{
			if (domain.integer64.max == LLONG_MAX)
				_snprintf(outBuffer, outBufferLen, "Domain is any integer");
			else
				_snprintf(outBuffer, outBufferLen, "Domain is any integer %lli or smaller", domain.integer64.max);
		}
		else if (domain.integer64.max == LLONG_MAX)
			_snprintf(outBuffer, outBufferLen, "Domain is any integer %lli or bigger", domain.integer64.min);
		else
			_snprintf(outBuffer, outBufferLen, "Domain is any integer from %lli to %lli", domain.integer64.min,
			          domain.integer64.max);
		break;
	default:
#ifndef T6_NO_ASSERTS  // an assert of type 1 with a formatted message (no macro spells it)
		if (!Assert_MyHandler(T6_ASSERT_FILE, 956, 1, "", va("unhandled dvar type '%i'", type)))
			__debugbreak();
#endif
		*outBuffer = 0;
		break;
	}
	outBufferEnd[-1] = 0;
	return outBuffer;
}

// 00773740  universal/dvar.cpp:980
// The domain's description split into lines (counted into outLineCount) in outBuffer.
const char *Dvar_DomainToString_GetLines(dvarType_t type, DvarLimits domain, char *outBuffer, int outBufferLen,
                                         int *outLineCount)
{
	assert_at(982, outLineCount);
	return Dvar_DomainToString_Internal(type, domain, outBuffer, outBufferLen, outLineCount);
}

// 00773C10  universal/dvar.cpp:1209 (inlined in the Store build)
bool Dvar_HasLatchedValue(const dvar_t *dvar)
{
	return !Dvar_ValuesEqual(dvar->type, dvar->current, dvar->latched);
}

// 00773DA0  universal/dvar.cpp:1506
// The dvar of that name, or null (none for a null or empty name).
const dvar_t *Dvar_FindVar(const char *dvarName)
{
	assert_at(1507, dvarName);
	if (!dvarName || !*dvarName)
		return 0;
	return Dvar_FindMalleableVar(dvarName);
}

// 007767A0  universal/dvar.cpp:1568
bool Dvar_GetBool(const dvar_t *dvar)
{
	if (!dvar)
		return false;
	assertf_at(1576, (dvar->type == DVAR_TYPE_BOOL || (dvar->type == DVAR_TYPE_STRING && (dvar->flags & (1 << 14)))),
	           "(dvar->type) = %i", dvar->type);
	if (dvar->type == DVAR_TYPE_BOOL)
		return dvar->current.enabled;
#ifndef T6_STORE
	Com_PrintWarning(23, "Dvar '%s' silently casting to a different type (%s -> bool)\n", dvar->name,
	                 s_dvarTypeNames[dvar->type]);
#endif
	return Dvar_StringToBool(dvar->current.string);
}

// 00776850  universal/dvar.cpp:1588
int Dvar_GetInt(const dvar_t *dvar)
{
	if (!dvar)
		return 0;
	assertf_at(1594, (dvar->type == DVAR_TYPE_BOOL || dvar->type == DVAR_TYPE_INT || dvar->type == DVAR_TYPE_FLOAT || dvar->type == DVAR_TYPE_ENUM || (dvar->type == DVAR_TYPE_STRING && (dvar->flags & (1 << 14)))),
	           "(dvar->type) = %i", dvar->type);
	if (dvar->type == DVAR_TYPE_INT || dvar->type == DVAR_TYPE_ENUM)
		return dvar->current.integer;
#ifndef T6_STORE
	Com_PrintWarning(23, "Dvar '%s' silently casting to a different type (%s -> int)\n", dvar->name,
	                 s_dvarTypeNames[dvar->type]);
#endif
	if (dvar->type == DVAR_TYPE_BOOL)
		return dvar->current.enabled;
	if (dvar->type == DVAR_TYPE_FLOAT)
		return (int)dvar->current.value;
	return Dvar_StringToInt(dvar->current.string);
}

// 007769E0  universal/dvar.cpp:1674
X87_MATH float Dvar_GetFloat(const dvar_t *dvar)
{
	if (!dvar)
		return 0.0f;
	assertf_at(1680, (dvar->type == DVAR_TYPE_FLOAT || dvar->type == DVAR_TYPE_INT ||(dvar->type == DVAR_TYPE_STRING && (dvar->flags & (1 << 14)))),
	           "(dvar->type) = %i", dvar->type);
	if (dvar->type == DVAR_TYPE_FLOAT)
		return dvar->current.value;
#ifndef T6_STORE
	Com_PrintWarning(23, "Dvar '%s' silently casting to a different type (%s -> float)\n", dvar->name,
	                 s_dvarTypeNames[dvar->type]);
#endif
	if (dvar->type == DVAR_TYPE_INT)
		return dvar->current.integer;  // fild: unrounded on the x86 server
	return Dvar_StringToFloat(dvar->current.string);
}

// 00774040  universal/dvar.cpp:1749
// A three-float (or linear RGB) dvar's value; the origin without a dvar.
void Dvar_GetVec3(const dvar_t *dvar, vec3_t &result)
{
	if (!dvar)
	{
		result.v[0] = vec3_origin.v[0];
		result.v[1] = vec3_origin.v[1];
		result.v[2] = vec3_origin.v[2];
		return;
	}
	assert_at(1758, dvar->type == DVAR_TYPE_FLOAT_3 || dvar->type == DVAR_TYPE_LINEAR_COLOR_RGB);
	result.v[0] = dvar->current.vector[0];
	result.v[1] = dvar->current.vector[1];
	result.v[2] = dvar->current.vector[2];
}

// 007740C0  universal/dvar.cpp:1782
// A four-float dvar's value; the origin without a dvar.
void Dvar_GetVec4(const dvar_t *dvar, vec4_t &result)
{
	if (!dvar)
	{
		result.v[0] = vec4_origin.v[0];
		result.v[1] = vec4_origin.v[1];
		result.v[2] = vec4_origin.v[2];
		result.v[3] = vec4_origin.v[3];
		return;
	}
	assert_at(1791, dvar->type == DVAR_TYPE_FLOAT_4);
	result.v[0] = dvar->current.vector[0];
	result.v[1] = dvar->current.vector[1];
	result.v[2] = dvar->current.vector[2];
	result.v[3] = dvar->current.vector[3];
}

// 007741F0  universal/dvar.cpp:1859
// The dvar's current value as text; "" for no dvar.
const char *Dvar_GetVariantString(const dvar_t *dvar)
{
	if (!dvar)
		return "";
	return Dvar_ValueToString(dvar, dvar->current);
}

// 00774A50  universal/dvar.cpp:2128
const char **Dvar_GetDomainEnumStrings(const dvar_t *dvar)
{
	if (!dvar)
		return 0;
	assert_at(2132, dvar->type == DVAR_TYPE_ENUM);
	return dvar->domain.enumeration.strings;
}

// 00774A90  universal/dvar.cpp:2138
int Dvar_GetDomainEnumStringCount(const dvar_t *dvar)
{
	if (!dvar)
		return 0;
	assert_at(2142, dvar->type == DVAR_TYPE_ENUM);
	return dvar->domain.enumeration.stringCount;
}

// 00774D80  universal/dvar.cpp:2238
dvarType_t Dvar_GetType(const dvar_t *dvar)
{
	if (!dvar)
		return DVAR_TYPE_COUNT;
	return dvar->type;
}

// 00774DE0  universal/dvar.cpp:2260
// A dvar's limits; all zero without a dvar.
DvarLimits Dvar_GetDomain(const dvar_t *dvar)
{
	if (!dvar)
	{
		DvarLimits none;
		memset(&none, 0, sizeof(none));
		return none;
	}
	return dvar->domain;
}

// 00774E20  universal/dvar.cpp:2273
const char *Dvar_GetDescription(const dvar_t *dvar)
{
	if (!dvar)
		return "";
	return dvar->description;
}

// 00776A70  universal/dvar.cpp:2628 (inlined in the Store build)
void Dvar_MakeLatchedValueCurrent(const dvar_t *dvar)
{
	Dvar_SetVariant((dvar_t *)dvar, dvar->latched, DVAR_SOURCE_INTERNAL);
}

// 007776B0  universal/dvar.cpp:2971 (inlined in the Store build)
// A string dvar the UI set is given "1" or "0". The Store revision also does nothing for a null dvar (every inlined
// copy tests it, where the server only asserts).
void Dvar_SetBoolFromSource(const dvar_t *dvar, bool value, DvarSetSource source)
{
#ifdef T6_STORE
	if (!dvar)
		return;
#endif
	assert_at(2974, dvar);
	assert_at(2975, dvar->name);
	assertf_at(2976, (dvar->type == DVAR_TYPE_BOOL || (dvar->type == DVAR_TYPE_STRING && (dvar->flags & (1 << 14)))),
	           "(dvar->name) = %s", dvar->name);
	if (!dvar->name)
		return;
	DvarValue newValue;
	if (dvar->type == DVAR_TYPE_BOOL)
		newValue.enabled = value;
	else
		newValue.string = value ? "1" : "0";
	Dvar_SetVariant((dvar_t *)dvar, newValue, source);
}

// 00778330  universal/dvar.cpp:3223 (inlined in the Store build)
void Dvar_SetBool(const dvar_t *dvar, bool value)
{
	Dvar_SetBoolFromSource(dvar, value, DVAR_SOURCE_INTERNAL);
}

// 00778350  universal/dvar.cpp:3229 (inlined in the Store build)
void Dvar_SetInt(const dvar_t *dvar, int value)
{
	Dvar_SetIntFromSource(dvar, value, DVAR_SOURCE_INTERNAL);
}

#ifdef T6_STORE
// 00776AA0  universal/dvar.cpp:2643
// Store MP 14046BF10, ZM 14046CC00. A dvar the config or the command line made before the code registers it (flag
// 1<<14) gets the code's name, type, default and domain (Dvar_ReinterpretDvar, with the server's
// Dvar_PerformUnregistration inlined: a value that isn't a string is first turned into one); then the code's flags are
// added, a cheat dvar is put back to its default while cheats are off, and a latched one takes its latched value. The
// asserts are gone.
void Dvar_Reregister(dvar_t *dvar, const char *dvarName, dvarType_t type, unsigned int flags, DvarValue resetValue,
                     DvarLimits domain, const char *description)
{
	unsigned int oldFlags = dvar->flags;
	if (((oldFlags ^ flags) & (1 << 14)) && (oldFlags & (1 << 14)) && !(flags & (1 << 14)))
	{
		if (dvar->type != DVAR_TYPE_STRING)
		{
			const char *copy = CopyString(Dvar_ValueToString(dvar, dvar->latched));
			dvar->current.string = copy;
			const char *latched = dvar->latched.string;
			if (latched && latched != copy && latched != dvar->reset.string)
			{
				FreeString(latched);
				copy = dvar->current.string;
			}
			const char *reset = dvar->reset.string;
			dvar->latched.string = copy;
			if (reset && reset != copy)
				FreeString(reset);
			dvar->reset.string = nullptr;
			DvarValue resetString = dvar->reset;  // B0047: converted after its pointer is cleared
			Dvar_AssignResetStringValue(dvar, &resetString, Dvar_ValueToString(dvar, resetString));
			dvar->reset.string = resetString.string;
			dvar->type = DVAR_TYPE_STRING;
		}
		FreeString(dvar->name);
		dvar->flags &= ~(1 << 14);
		dvar->name = dvarName;
		Dvar_MakeExplicitType(dvar, dvarName, type, flags, resetValue, domain);
		oldFlags = dvar->flags;
	}
	if ((oldFlags & (1 << 14)) && dvar->type != type)
	{
		Dvar_MakeExplicitType(dvar, dvarName, type, flags, resetValue, domain);
		oldFlags = dvar->flags;
	}
	dvar->flags = oldFlags | flags;
	if (description)
		dvar->description = description;
	if ((dvar->flags & (1 << 7)) && dvar_cheats && !dvar_cheats->current.enabled)
	{
		Dvar_SetVariant(dvar, dvar->reset, DVAR_SOURCE_INTERNAL);
		Dvar_SetLatchedValue(dvar, dvar->reset);
	}
	if (dvar->flags & (1 << 5))
		Dvar_SetVariant(dvar, dvar->latched, DVAR_SOURCE_INTERNAL);
}

// 007757A0  universal/dvar.cpp:2677
// Store MP 14046C1A0, ZM 14046CE90. The Store revision: 0x1000 dvars (the server's 0x1068), no hash collision check
// (B0045), the name and a string value interned in the script string table (CopyString, inlined), the write lock
// spinning on Sleep(0), and a vector value writing only its own components into current, latched and reset.
const dvar_t *Dvar_RegisterNew(const char *dvarName, dvarType_t type, unsigned int flags, DvarValue value,
                               DvarLimits domain, const char *description)
{
	for (;;)  // Sys_LockWrite(&g_dvarCritSect)
	{
		if (g_dvarCritSect.readCount == 0)
		{
			if (__sync_add_and_fetch(&g_dvarCritSect.writeCount, 1) == 1 && g_dvarCritSect.readCount == 0)
				break;
			__sync_sub_and_fetch(&g_dvarCritSect.writeCount, 1);
		}
		Sleep(0);
	}
	if (g_dvarCount >= 0x1000)
	{
		__sync_sub_and_fetch(&g_dvarCritSect.writeCount, 1);
		Com_Error(ERR_FATAL, "Can't create dvar '%s': %i dvars already exist", dvarName, 0x1000);
	}
	// B0046: compiled as if Com_Error returned
	const int index = g_dvarCount;
	dvar_t *dvar = &s_dvarPool[index];
	s_areDvarsSorted = false;
	g_dvarCount = index + 1;
	s_sortedDvars[index] = dvar;
	dvar->type = type;
	dvar->name = (flags & (1 << 14)) ? CopyString(dvarName) : dvarName;
	DvarValue *const slots[] = {&dvar->current, &dvar->latched, &dvar->reset};
	switch (type)
	{
	case DVAR_TYPE_FLOAT_2:
		for (DvarValue *slot : slots)
		{
			slot->vector[0] = value.vector[0];
			slot->vector[1] = value.vector[1];
		}
		break;
	case DVAR_TYPE_FLOAT_3:
	case DVAR_TYPE_LINEAR_COLOR_RGB:
	case DVAR_TYPE_COLOR_XYZ:
		for (DvarValue *slot : slots)
		{
			slot->vector[0] = value.vector[0];
			slot->vector[1] = value.vector[1];
			slot->vector[2] = value.vector[2];
		}
		break;
	case DVAR_TYPE_FLOAT_4:
		for (DvarValue *slot : slots)
		{
			slot->vector[0] = value.vector[0];
			slot->vector[1] = value.vector[1];
			slot->vector[2] = value.vector[2];
			slot->vector[3] = value.vector[3];
		}
		break;
	case DVAR_TYPE_STRING:
	{
		const char *copy = CopyString(value.string);
		dvar->current.string = copy;
		dvar->latched.string = copy;
		dvar->reset.string = copy;
		break;
	}
	default:
		dvar->current = value;
		dvar->latched = value;
		dvar->reset = value;
		break;
	}
	dvar->modified = false;
	dvar->flags = flags;
	dvar->domain = domain;
	dvar->description = description;
	int hash = 0;
	if (dvarName)
	{
		hash = 0x1505;
		for (const char *c = dvarName; *c; ++c)
			hash = hash * 0x21 + tolower(*c);
	}
	dvar->hash = hash;
	dvar->hashNext = s_dvarHashTable[hash & 0x3FF];
	s_dvarHashTable[hash & 0x3FF] = dvar;
	__sync_sub_and_fetch(&g_dvarCritSect.writeCount, 1);  // Sys_UnlockWrite
	return dvar;
}
#endif

// 00776D80  universal/dvar.cpp:2787 (inlined in the Store build)
const dvar_t *Dvar_RegisterVariant(const char *dvarName, dvarType_t type, unsigned int flags, DvarValue value,
                                   DvarLimits domain, const char *description)
{
	assertf_at(2790, (flags & DVAR_EXTERNAL) || CanKeepStringPointer(dvarName), "(dvarName) = %s", dvarName);
	dvar_t *dvar = Dvar_FindMalleableVar(dvarName);
	if (!dvar)
		return Dvar_RegisterNew(dvarName, type, flags, value, domain, description);
	Dvar_Reregister(dvar, dvarName, type, flags, value, domain, description);
	return dvar;
}

// 00776FB0  universal/dvar.cpp:2840
// Store MP 14046C650 (tests/replay/verify_dvar_register.py). The value's and the domain's other lanes are left as
// the stack had them, as in the original.
const dvar_t *_Dvar_RegisterFloat(const char *dvarName, float value, float min, float max, unsigned int flags,
                                  const char *description)
{
	DvarValue dvarValue;
	dvarValue.value = value;
	DvarLimits domain;
	domain.value.min = min;
	domain.value.max = max;
	return Dvar_RegisterVariant(dvarName, DVAR_TYPE_FLOAT, flags, dvarValue, domain, description);
}
