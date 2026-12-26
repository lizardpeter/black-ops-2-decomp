// universal/dvar.cpp: Dvar_SetVariant as the Store builds have it (MP 14046B300, ZM 14046BFF0; server 00775F40).
//
// In its own file because of the state it needs. The Store revision adds the online settings (flag 1 << 17), which the
// main thread may change only while a playlist file is read, and the dvars that queue a call when they change
// (flag 1 << 18); it still formats the log line for a change, though what wrote it is gone.
#define T6_SOURCE "universal/dvar.cpp"
#ifdef T6_STORE
#include "universal/dvar.h"

#include "qcommon/qcommon.h"
#include "universal/com_memory.h"
#include "universal/q_shared.h"

#include <ctype.h>

struct StoreQueuedCall
{
	bool pending;
	void (*func)(void *);
	void *arg;
};

bool Sys_IsMainThread();
void Dvar_AssignCurrentStringValue(dvar_t *dvar, DvarValue *dest, const char *string);
extern int store_14413FEE8;                    // the number of queued calls
extern StoreQueuedCall store_1441AFEF0[];      // Com_Frame_Try_Block_Function runs the pending ones
extern bool s_canSetConfigDvars;
extern void *store_logfile;
extern unsigned int g_dvar_modifiedFlags;

namespace
{
// Dvar_ValueInDomain, inlined
bool ValueInDomain(dvarType_t type, const DvarValue &value, const DvarLimits &domain)
{
	int lanes = 0;
	switch (type)
	{
	case DVAR_TYPE_BOOL:
	case DVAR_TYPE_STRING:
	case DVAR_TYPE_COLOR:
		return true;
	case DVAR_TYPE_FLOAT:
		return value.value >= domain.value.min && value.value <= domain.value.max;
	case DVAR_TYPE_INT:
		return value.integer >= domain.integer.min && value.integer <= domain.integer.max;
	case DVAR_TYPE_INT64:
		return value.integer64 >= domain.integer64.min && value.integer64 <= domain.integer64.max;
	case DVAR_TYPE_ENUM:
		return (value.integer >= 0 && value.integer < domain.enumeration.stringCount) || value.integer == 0;
	case DVAR_TYPE_FLOAT_2:
		lanes = 2;
		break;
	case DVAR_TYPE_FLOAT_3:
	case DVAR_TYPE_LINEAR_COLOR_RGB:
	case DVAR_TYPE_COLOR_XYZ:
		lanes = 3;
		break;
	case DVAR_TYPE_FLOAT_4:
		lanes = 4;
		break;
	default:
		return false;
	}
	for (int i = 0; i < lanes; ++i)
		if (!(value.vector[i] >= domain.vector.min && value.vector[i] <= domain.vector.max))
			return false;
	return true;
}
}  // namespace

void Dvar_SetVariant(dvar_t *dvar, DvarValue value, DvarSetSource source)
{
	if (!dvar || !dvar->name || !dvar->name[0])
		return;
	if ((dvar->flags & (1 << 17)) && Sys_IsMainThread() && !s_canSetConfigDvars)
		return;
	if (store_logfile && !Dvar_ValuesEqual(dvar->type, dvar->current, value))
	{
		char string[1024];
		Com_sprintf(string, sizeof(string), "      dvar set %s %s\n", dvar->name, Dvar_ValueToString(dvar, value));
	}
	if (!ValueInDomain(dvar->type, value, dvar->domain))
	{
		// B0173: the default isn't checked, so with one outside the domain this never ends
		if (dvar->type == DVAR_TYPE_ENUM)
			Dvar_SetVariant(dvar, dvar->reset, source);
		return;
	}
	if (source == DVAR_SOURCE_EXTERNAL || source == DVAR_SOURCE_SCRIPT)
	{
		if (!Dvar_ValuesEqual(dvar->type, value, dvar->reset))
		{
			const char *refused = nullptr;
			if (dvar->flags & (1 << 6))
				refused = "%s is read only.\n";
			else if (dvar->flags & (1 << 4))
				refused = "%s is write protected.\n";
			else if ((dvar->flags & DVAR_CHEAT) && !dvar_cheats->current.enabled)
				refused = "%s is cheat protected.\n";
			if (refused && va(refused, dvar->name))
				return;
		}
		if (dvar->flags & (1 << 5))
		{
			Dvar_SetLatchedValue(dvar, value);
			return;
		}
	}
	if (Dvar_ValuesEqual(dvar->type, dvar->current, value))
	{
		Dvar_SetLatchedValue(dvar, dvar->current);
		return;
	}
	g_dvar_modifiedFlags |= dvar->flags;
	DvarValue *const slots[] = {&dvar->current, &dvar->latched};
	int lanes = 0;
	switch (dvar->type)
	{
	case DVAR_TYPE_STRING:
	{
		const char *old = dvar->current.string;
		const bool freeOld = old && old != dvar->latched.string && old != dvar->reset.string;
		DvarValue copy;
		Dvar_AssignCurrentStringValue(dvar, &copy, value.string);
		const char *latched = dvar->latched.string;
		dvar->current.string = copy.string;
		if (latched && latched != copy.string && latched != dvar->reset.string)
			FreeString(latched);
		dvar->latched.string = dvar->current.string;
		if (freeOld)
			FreeString(old);
		break;
	}
	case DVAR_TYPE_FLOAT_2:
		lanes = 2;
		break;
	case DVAR_TYPE_FLOAT_3:
	case DVAR_TYPE_LINEAR_COLOR_RGB:
	case DVAR_TYPE_COLOR_XYZ:
		lanes = 3;
		break;
	case DVAR_TYPE_FLOAT_4:
		lanes = 4;
		break;
	default:
		dvar->current = value;
		dvar->latched = value;
		break;
	}
	for (DvarValue *slot : slots)
		for (int i = 0; i < lanes; ++i)
			slot->vector[i] = value.vector[i];
	dvar->modified = true;
	if (dvar->flags & (1 << 18))
	{
		StoreQueuedCall *call = nullptr;
		for (int i = 0; i < store_14413FEE8; ++i)
		{
			if (static_cast<const dvar_t *>(store_1441AFEF0[i].arg)->hash == dvar->hash)
			{
				call = &store_1441AFEF0[i];
				break;
			}
		}
		call->pending = true;  // the original stores through null when there is none
	}
}

DvarValue Dvar_StringToValue(dvarType_t type, DvarLimits domain, const char *string);
enum { DVAR_INVALID_ENUM_INDEX = -1337 };
int Dvar_StringToEnum(const DvarLimits *domain, const char *string);

// universal/dvar.cpp (14046A3E0): letters, digits and underscores
bool Dvar_IsValidName(const char *dvarName)
{
	if (!dvarName)
		return false;
	for (; *dvarName; ++dvarName)
	{
		if (!isalnum(*dvarName) && *dvarName != '_')
			return false;
	}
	return true;
}

// universal/dvar.cpp (14046D180): a text dvar takes a copy of at most 1023 letters, any other the number of the choice
// with that name
void Dvar_SetString(const dvar_t *dvar, const char *value)
{
	if (!dvar || !dvar->name)
		return;
	char string[1024];
	DvarValue newValue;
	if (dvar->type == DVAR_TYPE_STRING)
	{
		I_strncpyz(string, value, sizeof(string));
		newValue.string = string;
	}
	else
	{
		newValue.integer = Dvar_StringToEnum(&dvar->domain, value);
	}
	Dvar_SetVariant(const_cast<dvar_t *>(dvar), newValue, DVAR_SOURCE_INTERNAL);
}

// universal/dvar.cpp (14046D3E0): the value a text means for the dvar's type, or its default for a choice it hasn't
void Dvar_SetFromStringFromSource(const dvar_t *dvar, const char *string, DvarSetSource source)
{
	if (!dvar || !dvar->name)
		return;
	char buf[1024];
	I_strncpyz(buf, string, sizeof(buf));
	DvarValue newValue = Dvar_StringToValue(dvar->type, dvar->domain, buf);
	if (dvar->type == DVAR_TYPE_ENUM && newValue.integer == DVAR_INVALID_ENUM_INDEX)
		newValue = dvar->reset;
	Dvar_SetVariant(const_cast<dvar_t *>(dvar), newValue, source);
}
#endif
