// universal/dvar.cpp, enhanced: registration with the enhanced build's settings, for the campaign.
//
// The campaign's exe has Dvar_Reregister inlined into Dvar_RegisterVariant (1403FBB60), which every registration goes
// through, so the settings enhanced/universal/dvar.cpp applies in two functions are applied here in one:
// - P0018: cg_fovScale is registered without DVAR_CHEAT and with DVAR_ARCHIVE. cg_fov isn't: the missions' scripts set
//   it, and an archived one would carry a mission's view into the next run. The settings menu's Field of View is the
//   campaign's own setting and is kept by the game.
// - P0020: r_vsync's default is off. cg_fovScale keeps the original's default of 1: the campaign's scenes are framed
//   for it, and a wider view shows what is outside the frame.
#if defined(T6_STORE) && defined(T6_STORE_SP)
#define T6_SOURCE "universal/dvar.cpp"

#include "universal/q_shared.h"

#include "universal/dvar.h"

// Gives a dvar made by a config file, the command line or a script the flags, name and type of its registration.
void Dvar_ReinterpretDvar(dvar_t *dvar, const char *dvarName, dvarType_t type, unsigned int flags, DvarValue value,
                          DvarLimits domain);

// 1403FBB60
const dvar_t *Dvar_RegisterVariant(const char *dvarName, dvarType_t type, unsigned int flags, DvarValue value,
                                   DvarLimits domain, const char *description)
{
	if (dvarName && !I_stricmp(dvarName, "cg_fovScale"))  // P0018
		flags = (flags & ~DVAR_CHEAT) | DVAR_ARCHIVE;
	if (dvarName && type == DVAR_TYPE_BOOL && !I_stricmp(dvarName, "r_vsync"))  // P0020
		value.enabled = false;

	dvar_t *dvar = Dvar_FindMalleableVar(dvarName);
	if (!dvar)
		return Dvar_RegisterNew(dvarName, type, flags, value, domain, description);
	if ((dvar->flags ^ flags) & (1 << 14))
		Dvar_ReinterpretDvar(dvar, dvarName, type, flags, value, domain);
	if ((dvar->flags & (1 << 14)) && dvar->type != type)
		Dvar_MakeExplicitType(dvar, dvarName, type, flags, value, domain);
	dvar->flags |= flags;
	if (description)
		dvar->description = description;
	if ((dvar->flags & DVAR_CHEAT) && dvar_cheats && !dvar_cheats->current.enabled)
	{
		Dvar_SetVariant(dvar, dvar->reset, DVAR_SOURCE_INTERNAL);
		Dvar_SetLatchedValue(dvar, dvar->reset);
	}
	if (dvar->flags & (1 << 5))
		Dvar_SetVariant(dvar, dvar->latched, DVAR_SOURCE_INTERNAL);
	return dvar;
}
#endif
