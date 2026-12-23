// game/: what the server game's script commands share, in the Store revision.
#pragma once

#include "clientscript/cscr_memorytree.h"
#include "clientscript/cscr_vm.h"
#include "game_mp/g_local_mp.h"
#include "qcommon/qcommon.h"
#include "scr_const.h"
#include "universal/q_shared.h"

enum team_t : int;
struct SpawnVar;
struct client_t;

enum svscmd_type
{
	SV_CMD_CAN_IGNORE = 0,
	SV_CMD_RELIABLE = 1,
};
enum : int
{
	ET_PLAYER = 1,
	ET_MISSILE = 4,
	ET_SCRIPTMOVER = 6,
	ET_LIGHT = 10,
	ET_VEHICLE = 14,
	ET_ACTOR = 0x10,
	ET_ACTOR_SPAWNER = 0x11,
};

gentity_t *GetEntity(scr_entref_t entref);
gentity_t *GetPlayerEntity(scr_entref_t entref);
actor_t *Actor_Get(scr_entref_t entref);
// name made up: game/g_vehicle_script_cmd.cpp's check of the entity and VEH_GetVehicle, one function in the Store
gentity_t *CMD_VEH_GetVehicle(scr_entref_t entref);

void SV_GameSendServerCommand(ClientNum_t clientNum, svscmd_type type, const char *text);
void SV_SendServerCommand(client_t *cl, svscmd_type type, const char *fmt, ...);
bool SV_SetBrushModel(gentity_t *ent);
void SV_LinkEntity(gentity_t *ent);
void G_FreeEntity(gentity_t *ent);
void Com_ScriptError(const char *fmt, ...);

// 00852D70, 00852F70  clientscript/cscr_vm.cpp (inlined in the Store)
inline const char *Scr_GetString(scriptInstance_t inst, unsigned int index)
{
	return SL_ConvertToString(Scr_GetConstString(inst, index));
}
inline const char *Scr_GetIString(scriptInstance_t inst, unsigned int index)
{
	return SL_ConvertToString(Scr_GetConstIString(inst, index));
}

// server_mp/sv_main_mp.cpp (inlined in the Store): a client slot a test client (a bot) plays in
extern unsigned char *svs_clients;  // name made up: svs.clients, 0x4E380 bytes each
inline bool SV_IsTestClient(int clientNum)
{
	return *reinterpret_cast<int *>(svs_clients + 0x4E380 * static_cast<long long>(clientNum) + 0x4048C) == 1;
}

#define SCR_ERROR(text) Scr_Error(SCRIPTINSTANCE_SERVER, text)
