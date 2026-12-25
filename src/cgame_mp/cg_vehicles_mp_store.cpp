// cgame_mp/cg_vehicles_mp.cpp and cg_predict_mp.cpp, Store build. Each comment gives the server's address, file and line and
// the Store MP's address.
#ifdef T6_STORE
#include "cgame/cg_script_store.h"

clientInfo_t *ClientInfoForEntity(LocalClientNum_t localClientNum, int entNum);

enum
{
	FIRST_VEHICLE_ENTITY = 0x6F,  // descriptive: below are the players, their corpses and the actors
	EF_IN_VEHICLE = 0x4000,       // descriptive: LerpEntityState.eFlags
};

// name made up: the vehicle the player sits in, nullptr for none (both functions below have this part)
static const centity_t *GetPlayerVehicle(LocalClientNum_t localClientNum, int entNum)
{
	const clientInfo_t *ci = ClientInfoForEntity(localClientNum, entNum);
	if (!ci || ci->attachedVehEntNum == ENTITYNUM_NONE || ci->attachedVehEntNum < FIRST_VEHICLE_ENTITY)
		return nullptr;
	if (!(CG_GetEntity(localClientNum, entNum)->nextState.lerp.eFlags & EF_IN_VEHICLE))
		return nullptr;
	return CG_GetEntity(localClientNum, ci->attachedVehEntNum);
}

// 004C0A20  cgame_mp/cg_vehicles_mp.cpp:71 (140169B30)
bool CG_Vehicle_UsingVehicle(LocalClientNum_t localClientNum, int entNum)
{
	const centity_t *vehicle = GetPlayerVehicle(localClientNum, entNum);
	return vehicle && vehicle->nextState.eType == ET_VEHICLE;
}

// 004C0A90  cgame_mp/cg_vehicles_mp.cpp:98 (140169C20)
bool CG_Vehicle_UsingRemoteControlVehicle(LocalClientNum_t localClientNum, int entNum)
{
	const centity_t *vehicle = GetPlayerVehicle(localClientNum, entNum);
	return vehicle && IsVehicleType(vehicle->nextState.eType) && CG_Vehicle_GetVehicleDef(vehicle)->remoteControl;
}

extern int cg_itemEntityCount;
extern centity_t *cg_itemEntities[];
extern int cg_itemLocalClientNum;

// 004832F0  cgame_mp/cg_predict_mp.cpp:73 (140122A90): the items the prediction lets the player pick up
void CG_BuildItemList(LocalClientNum_t localClientNum, const snapshot_s *nextSnap)
{
	cg_itemEntityCount = 0;
	cg_itemLocalClientNum = localClientNum;
	for (int i = 0; i < nextSnap->numEntities; ++i)
	{
		centity_t *cent = CG_GetEntity(localClientNum, nextSnap->entities[i].number);
		if (cent->nextState.eType == ET_ITEM)
			cg_itemEntities[cg_itemEntityCount++] = cent;
	}
}

// 004C0910  cgame_mp/cg_vehicles_mp.cpp:39 (140169A80): of a player's entity, in the game this thread works on
clientInfo_t *ClientInfoForEntity(LocalClientNum_t localClientNum, int entNum)
{
	const centity_t *cent = CG_GetEntity(localClientNum, entNum);
	if (cent->nextState.eType != ET_PLAYER)
		return nullptr;
	return &bgs->clientinfo[cent->nextState.clientNum];
}
#endif
