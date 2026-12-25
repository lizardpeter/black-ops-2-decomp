// universal/dvar.cpp, enhanced: registration with the enhanced build's settings (Store build only, the build that is
// played).
//
// Every dvar is registered through Dvar_RegisterNew (the first time) or Dvar_Reregister (again, or after a config file
// or the command line made it first); the typed Dvar_Register* functions, and the registrations the Store inlines into
// their callers (r_vsync's), call one of the two. Both take the registration's flags and default here first:
// - P0018: settings that only change what the player sees are registered without DVAR_CHEAT, so they can be set
//   without sv_cheats and aren't put back to their default when cheats are off (Dvar_Reregister does that to a cheat
//   dvar), and with DVAR_ARCHIVE, so they're kept in t6_enhanced.cfg (P0023) like other settings. On every
//   registration, so re-registering (each map load) doesn't bring the cheat flag back.
// - P0020: different defaults. A dvar's default is its reset value, and its value until something sets it (the gamer
//   profile, a config file, the console); a value already set is kept, as for any default.
// - P0169: the same for cl_connectionAttempts.
// A rule applies only to its own name (compared without case, as the game's lookup does) and type; everything else
// about the registration is the original's (the bodies below are src/universal/dvar.cpp's).
#ifdef T6_STORE
#define T6_ASSERT_DIR "c:\\t6\\code\\src\\universal\\"
#define T6_ASSERT_FILE T6_ASSERT_DIR "dvar.cpp"
#define T6_SOURCE "universal/dvar.cpp"

#include "universal/dvar.h"

#include <ctype.h>
#include <string.h>
#include <windows.h>

#include "qcommon/qcommon.h"
#include "t6_assert.h"
#include "universal/com_memory.h"

namespace
{
// P0018
const char *const s_unlockedCheatDvars[] = {
	"cg_fov",       // the view's field of view
	"cg_fovScale",  // the view's field of view as a multiple of cg_fov
};

// P0020
struct EnhancedDefault
{
	const char *name;
	dvarType_t type;
	float value;  // DVAR_TYPE_FLOAT and DVAR_TYPE_INT: the value; DVAR_TYPE_BOOL: zero for false
};
const EnhancedDefault s_enhancedDefaults[] = {
	{"r_vsync", DVAR_TYPE_BOOL, 0.0f},        // frame rate not tied to the display's refresh (original: on)
	{"cg_fovScale", DVAR_TYPE_FLOAT, 1.6f},  // a wider view (original: 1, range 0.2 to 2)
	// P0169: a host answers nobody while it loads the map. The game asks it every three seconds and gave up on it after
	// ten times (B0256); this is two minutes.
	{"cl_connectionAttempts", DVAR_TYPE_INT, 40.0f},
};

bool SameDvarName(const char *a, const char *b)
{
	for (;; ++a, ++b)
	{
		const char ca = (*a >= 'A' && *a <= 'Z') ? (char)(*a + 32) : *a;
		const char cb = (*b >= 'A' && *b <= 'Z') ? (char)(*b + 32) : *b;
		if (ca != cb)
			return false;
		if (!ca)
			return true;
	}
}

void Dvar_EnhancedRegistration(const char *dvarName, dvarType_t type, unsigned int *flags, DvarValue *value)
{
	if (!dvarName)
		return;
	for (const char *name : s_unlockedCheatDvars)
	{
		if (SameDvarName(dvarName, name))
			*flags = (*flags & ~DVAR_CHEAT) | DVAR_ARCHIVE;
	}
	for (const EnhancedDefault &d : s_enhancedDefaults)
	{
		if (d.type != type || !SameDvarName(dvarName, d.name))
			continue;
		if (type == DVAR_TYPE_BOOL)
			value->enabled = d.value != 0.0f;
		else if (type == DVAR_TYPE_INT)
			value->integer = (int)d.value;
		else
			value->value = d.value;
	}
}
}  // namespace

// 14046BF10 (faithful: src/universal/dvar.cpp)
void Dvar_Reregister(dvar_t *dvar, const char *dvarName, dvarType_t type, unsigned int flags, DvarValue resetValue,
                     DvarLimits domain, const char *description)
{
	Dvar_EnhancedRegistration(dvarName, type, &flags, &resetValue);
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
			DvarValue resetString = dvar->reset;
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

// 14046C1A0 (faithful: src/universal/dvar.cpp)
const dvar_t *Dvar_RegisterNew(const char *dvarName, dvarType_t type, unsigned int flags, DvarValue value,
                               DvarLimits domain, const char *description)
{
	Dvar_EnhancedRegistration(dvarName, type, &flags, &value);
	for (;;)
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
	__sync_sub_and_fetch(&g_dvarCritSect.writeCount, 1);
	return dvar;
}
#endif
