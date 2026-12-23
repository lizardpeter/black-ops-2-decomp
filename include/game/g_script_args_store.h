// Store build: what the script commands of players, vehicles, actors and hud elements share, inlined at every use in the
// original.
#pragma once
#ifdef T6_STORE
#include "game/g_script.h"
#include "server/server.h"
#include "universal/dvar.h"

#include <xmmintrin.h>

Weapon BG_GetWeaponForFullName(const char *name, Weapon (*lookup)(const char *));
Weapon G_GetWeaponForName_Internal(const char *name);
int G_ModelIndex(const char *name);
int G_MaterialIndex(const char *name);
int G_LocalizedStringIndex(const char *string);
void SV_SetConfigstring(int index, const char *val);
void Scr_ConstructMessageString(int firstParmIndex, int lastParmIndex, const char *errorContext, char *string,
                                unsigned int stringLimit);
void Sys_Error(const char *error, ...);
void Scr_NotifyId(scriptInstance_t inst, LocalClientNum_t localClientNum, unsigned int id, unsigned int stringValue,
                  unsigned int paramcount);
// 0083CC70  clientscript/cscr_variable.cpp: the object an entity has in the script VM, 0 when it has none
unsigned int FindEntityId(scriptInstance_t inst, int entnum, unsigned int classnum, LocalClientNum_t clientNum);
void AnglesToAxis(const vec3_t &angles, vec3_t *const axis);
void G_EntityCentroid(const gentity_t *ent, vec3_t &centroid);
void VEH_UnlinkPlayer(gentity_t *ent, int useExitTag, const char *reason);
void Sentient_GetEyePosition(const sentient_t *self, vec3_t &eyePosition);

enum
{
	MAX_CONFIGSTRINGS = 2805,

	// where each kind of name starts among the config strings, and how many of it there can be; the ones without a
	// server name are descriptive
	CS_GAMETYPE_NAME = 0x14,
	CS_LOCALIZED_STRINGS = 0x1E8,
	MAX_LOCALIZED_STRINGS = 0x200,
	CS_RUMBLES = 0x3F2,
	MAX_RUMBLES = 0x30,
	CS_MODELS = 0x436,
	MAX_MODELS = 0x200,
	CS_MATERIALS = 0x82A,
	MAX_MATERIALS = 0x100,
	CS_VEHICLES = 0xA82,
};
extern server_t sv;

// 006ED3A0  server_mp/sv_init_mp.cpp (inlined)
inline void SV_GetConfigstring(int index, char *buffer, int bufferSize)
{
	if (static_cast<unsigned int>(index) >= MAX_CONFIGSTRINGS)
		Com_Error(ERR_DROP, "\x15SV_GetConfigstring: bad index %i\n", index);
	const char *text = SL_ConvertToString(sv.configstrings[index]);
	if (text)
		I_strncpyz(buffer, text, bufferSize);
	else
		buffer[0] = '\0';
}

// To the nearest, a half up: floorf as the Store inlines it, so a number no int holds stays what the conversion makes
// of it
inline int RoundHalfUp(float value)
{
	value += 0.5f;
	const int whole = _mm_cvttss_si32(_mm_set_ss(value));
	if (whole != static_cast<int>(0x80000000) && static_cast<float>(whole) != value)
		return _mm_cvttss_si32(_mm_set_ss(static_cast<float>(whole - (_mm_movemask_ps(_mm_set1_ps(value)) & 1))));
	return whole;
}

// 006728A0  game/g_weapon.cpp (inlined)
inline Weapon G_GetWeaponForName(const char *name)
{
	return BG_GetWeaponForFullName(name, G_GetWeaponForName_Internal);
}
inline bool isWeaponNone(Weapon weapon)
{
	return !weapon.weaponData || !weapon.weaponIdx;
}

// 0084AAE0  clientscript/cscr_vm.cpp's Scr_GetEntity (inlined): argument `index`, nullptr when it isn't an entity
inline gentity_t *Scr_GetEntity(unsigned int index)
{
	scr_entref_t entref = Scr_GetEntityRef(SCRIPTINSTANCE_SERVER, index);
	if (entref.classnum)
	{
		Scr_ParamError(SCRIPTINSTANCE_SERVER, index, "not an entity");
		return nullptr;
	}
	return &g_entities[entref.entnum];
}

// game_mp/g_spawn_mp.cpp's Scr_AddEntity (inlined)
inline void Scr_AddEntity(const gentity_t *ent)
{
	Scr_AddObject(SCRIPTINSTANCE_SERVER,
	              Scr_GetEntityId(SCRIPTINSTANCE_SERVER, ent->s.number, 0, Com_LocalClients_GetPrimary()));
}

// game_mp/g_spawn_mp.cpp's Scr_Notify (inlined)
inline void Scr_Notify(const gentity_t *ent, unsigned short stringValue, unsigned int paramcount)
{
	// Scr_NotifyId doesn't read the client's number
	Scr_NotifyId(SCRIPTINSTANCE_SERVER, LOCAL_CLIENT_0,
	             FindEntityId(SCRIPTINSTANCE_SERVER, ent->s.number, 0, Com_LocalClients_GetPrimary()), stringValue,
	             paramcount);
}

// 00847450, 008479A0  clientscript/cscr_vm.cpp (inlined): room for one more returned value, and undefined in it
inline VariableValue *IncInParam(scriptInstance_t inst)
{
	Scr_ClearOutParams(inst);
	if (gScrVmPub[inst].top == gScrVmPub[inst].maxstack)
		Sys_Error("Internal script stack overflow");
	++gScrVmPub[inst].inparamcount;
	return ++gScrVmPub[inst].top;
}
inline void Scr_AddUndefined(scriptInstance_t inst)
{
	IncInParam(inst)->type = VAR_UNDEFINED;
}

// clientscript/cscr_vm.cpp's Scr_GetType (inlined)
inline int Scr_GetType(scriptInstance_t inst, unsigned int index)
{
	if (index < gScrVmPub[inst].outparamcount)
		return (gScrVmPub[inst].top - index)->type;
	Scr_Error(inst, va("parameter %d does not exist", index + 1));
	return VAR_UNDEFINED;
}
#endif
