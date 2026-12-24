// cgame/cg_spawn.cpp, cg_bolt.cpp and cg_vehicle.cpp, Store build: the client's own entities, and the vehicles' icons. Each
// comment gives the server's address, file and line and the Store MP's address.
#ifdef T6_STORE
#include "cgame/cg_script_store.h"
#include "game/g_vehicle_store.h"
#include "ui/ui_shared.h"

centity_t *CG_Spawn(LocalClientNum_t localClientNum);

enum
{
	MAX_BOLTS = 10,
	EF_NODRAW = 0x20,  // descriptive: ScrCmd_ShowToPlayer clears it
};
extern centity_t *g_BoltEnt[1][MAX_BOLTS];
extern int store_nextBolt[1];  // name made up: the one the next bolt uses

// 004B8AE0  cgame/cg_spawn.cpp:667 (140161800): still at the place its pose has
void CG_InitScriptMover(centity_t *cent)
{
	LerpEntityState &lerp = cent->nextState.lerp;
	lerp.eFlags |= 0x10;
	cent->nextState.eType = ET_SCRIPTMOVER;
	cent->poseEType = ET_SCRIPTMOVER;
	lerp.pos.trBase = cent->poseOrigin;
	cent->prevState.pos.trBase = cent->poseOrigin;
	lerp.pos.trType = 0;
	lerp.apos.trBase = cent->poseAngles;
	cent->prevState.apos.trBase = cent->poseAngles;
	lerp.apos.trType = 0;
	__builtin_memset(&lerp.u.scriptMover, 0, sizeof(lerp.u.scriptMover));
	lerp.u.scriptMover.attachedEntNum = ENTITYNUM_NONE;
	lerp.u.scriptMover.attachedEntTime = -1;
}

// 0041D4A0  cgame/cg_bolt.cpp:25 (1400BF570): the crossbow's bolts, hidden until one is shot
void CG_InitBolt(LocalClientNum_t localClientNum)
{
	for (centity_t *&bolt : g_BoltEnt[localClientNum])
	{
		bolt = CG_Spawn(localClientNum);
		if (!bolt)
			continue;
		bolt->nextState.eType = ET_SCRIPTMOVER;
		bolt->nextState.lerp.u.scriptMover.attachedEntNum = ENTITYNUM_NONE;
		bolt->prevState.eFlags |= EF_NODRAW;
		bolt->nextState.lerp.eFlags |= EF_NODRAW;
	}
	store_nextBolt[localClientNum] = 0;
}

extern Material *store_defaultMaterial;  // rgp.defaultMaterial

// 004BBA30  cgame/cg_vehicle.cpp:2560 (140169720)
void CG_Vehicle_RegisterMaterials(LocalClientNum_t)
{
	for (short i = 0; i < bg_numVehicleDefs; ++i)
	{
		VehicleDef *def = bg_vehicleDefs[i];
		if (def->compassIcon)
			def->compassIconMaterial = *def->compassIcon ? Material_RegisterHandle(def->compassIcon, 7, true, -1) : store_defaultMaterial;
	}
}
#endif
