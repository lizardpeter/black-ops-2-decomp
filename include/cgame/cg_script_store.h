// cgame/cg_scr_main.cpp and cgame_mp/cg_scr_main_mp.cpp, Store build: what the client scripts' commands share, most of it
// inlined at every use there. The server scripts' counterpart is game/g_script_args_store.h.
#pragma once
#ifdef T6_STORE
#include "bgame/bg_vehicle_store.h"
#include "cgame/cg_local.h"
#include "cgame_mp/cg_local_mp.h"
#include "client/cl_parse.h"
#include "client/client.h"
#include "clientscript/cscr_vm.h"
#include "game/g_script.h"
#include "qcommon/bitarray.h"
#include "scr_const.h"

#define CSCR_ERROR(text) Scr_Error(SCRIPTINSTANCE_CLIENT, text)

enum
{
	MAX_GAME_MODELS = 512,   // cgs_t.gameModels
	MAX_EFFECT_NAMES = 196,  // cgs_t.fxs
	MAX_FAKE_ENTITIES = 768, // the client's own entities, after the MAX_GENTITIES of the server's
	NEXT_VALID = 0x2,        // centity_t.packed_bits[0]: in the next snapshot
	CS_EFFECT_NAMES = 0x636,  // the first of their configstrings
	CLIENT_VIEWMODEL_DOBJ = MAX_LOCAL_CENTITIES,  // descriptive: the view model's handle among an entity's DObjs
};
enum
{
	SPECIES_DOG = 0,  // LerpEntityState.u.actor.species; the server's G_IsSpeciesDog and G_IsSpeciesBigDog test them
	SPECIES_BIG_DOG = 1,
	SPECIES_ZOMBIE = 2,
	SPECIES_ZOMBIE_DOG = 3,
};

// A field of an entity that scripts read and write by name
struct cent_field_s
{
	const char *name;
	unsigned int constId;
	int ofs;
	int size[1];
	int type;  // fieldtype_t
	void (*setter)(centity_t *cent, const cent_field_s *pField);
	void (*getter)(centity_t *cent, const cent_field_s *pField);
};
static_assert(sizeof(cent_field_s) == 0x28 && __builtin_offsetof(cent_field_s, type) == 0x14, "cent_field_s (Store)");

struct DObj;
extern VehicleDef *bg_vehicleDefs[32];
extern bitarray<MAX_FAKE_ENTITIES> cg_fakeEntitiesInuseBitArray[1];
void MT_FreeIndex(unsigned int nodeNum, int numBytes);
unsigned int CG_PlayBoltedEffect(LocalClientNum_t localClientNum, const FxEffectDef *fxDef, int dobjHandle, unsigned int boneName);
void Sys_Error(const char *error, ...);

// client/splitscreen.cpp's CL_LocalClient_IsActive (inlined)
inline bool LocalClientIsActive(int localClientNum)  // name made up: the server's is declared by its own name elsewhere
{
	return (clientUIActives[localClientNum].flags & 1) != 0;
}

// name made up: which entity a command was called on, the server's code in every one of them: the local player's own is
// the predicted one
inline centity_t *CScr_GetEntity(scr_entref_t entref)
{
	if (entref.classnum)
	{
		CSCR_ERROR("not an entity");
		return nullptr;
	}
	if (cgArray[entref.client].clientNum == entref.entnum)
		return &cgArray->predictedPlayerEntity;
	return CG_GetEntity(static_cast<LocalClientNum_t>(entref.client), entref.entnum);
}

// 0045BCC0  cgame/cg_local.h:509 (inlined): the local client the entity is the player of, -1 for none
inline int CG_GetLocalClientFromEntity(int entnumber)
{
	for (int i = 0; i < MAX_LOCAL_CLIENTS; ++i)
	{
		if (!LocalClientIsActive(i) || !cgArray)
			continue;
		const snapshot_s *snap = cgArray->nextSnap;
		if (snap && (snap->ps.otherFlags & 6) && entnumber == snap->ps.clientNum)
			return i;
	}
	return -1;
}

// name made up: argument `index` as a local client's number, which nothing but the message stops when it isn't one
inline LocalClientNum_t CScr_GetLocalClientNum(unsigned int index)
{
	const int localClientNum = Scr_GetInt(SCRIPTINSTANCE_CLIENT, index);
	if (localClientNum < 0 || localClientNum >= MAX_LOCAL_CLIENTS)
		CSCR_ERROR(va("Trying to get a local client index for a client '%d' that is not a local client.", localClientNum));
	return static_cast<LocalClientNum_t>(localClientNum);
}

// 004BB880  cgame/cg_vehicle.cpp (inlined)
inline const VehicleDef *CG_Vehicle_GetVehicleDef(const centity_t *cent)
{
	return bg_vehicleDefs[cent->nextState.vehicleState.defIndex];
}
// names made up: the types of entity that are vehicles, and of those the ones with wheels
inline bool IsVehicleType(short eType)
{
	return eType >= ET_HELICOPTER && eType <= ET_VEHICLE_CORPSE;
}
inline bool IsWheeledVehicleType(short eType)
{
	return eType == ET_VEHICLE || eType == ET_VEHICLE_CORPSE;
}
inline bool IsActorType(short eType)  // name made up: an actor or its corpse
{
	return eType == ET_ACTOR || eType == ET_ACTOR_CORPSE;
}

inline const char *XModelName(const XModel *model)  // name made up: XModel's first field
{
	return *reinterpret_cast<const char *const *>(model);
}
// 004B8740  cgame/cg_spawn.cpp:503 (inlined): the model's place among the precached ones, -1 when it isn't
inline int CG_GetModelIndex(const char *name, LocalClientNum_t)
{
	for (int i = 0; i < MAX_GAME_MODELS; ++i)
	{
		if (cgsArray->gameModels[i] && !I_stricmp(name, XModelName(cgsArray->gameModels[i])))
			return i;
	}
	return -1;
}
// 004A8800  cgame_mp/cg_scr_main_mp.cpp:2200 (inlined)
inline XModel *CG_GetXModel(const char *name, LocalClientNum_t localClientNum)
{
	const int index = CG_GetModelIndex(name, localClientNum);
	return index < 0 ? nullptr : cgsArray->gameModels[index];
}

// qcommon/dobj_management.cpp's Com_GetClientDObj (inlined)
inline DObj *Com_GetClientDObj(int handle, int localClientNum)
{
	const short index = clientObjMap[localClientNum * (MAX_LOCAL_CENTITIES + 1) + handle];
	return index ? reinterpret_cast<DObj *>(&objBuf[0x90 * index]) : nullptr;
}

// 00430E20  cgame/cg_local.h:232 (inlined, without its bound assert)
inline bool CG_FakeEntInUse(LocalClientNum_t localClientNum, int fakeEntNum)
{
	return cg_fakeEntitiesInuseBitArray[localClientNum].testBit(static_cast<unsigned int>(fakeEntNum));
}
#endif
