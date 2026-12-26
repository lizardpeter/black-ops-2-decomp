// DynEntity/DynEntity_client.cpp, Store build: the client's dynamic entities. Each comment gives the server's address and line
// and the Store MP's address.
#ifdef T6_STORE
#include "cgame/cg_script_store.h"

void DynEntCl_LinkModel(unsigned short dynEntId);
void DynEntCl_LinkBrush(unsigned short dynEntId);
void DynEntCl_Unlink(unsigned short dynEntId, int drawType);
struct PhysObjUserData;
void Phys_ObjDestroy(PhysObjUserData *id);

#include "bgame/hit_location_store.h"
#include "game/g_scr_main_store.h"

enum
{
	CONSTRAINT_LIGHT = 9,
	NO_CONSTRAINT = 0x1FF,
	DYNENT_DRAW_MODEL = 0,
	DYNENT_DRAW_BRUSH = 1,
};

// 0056C560  DynEntity/DynEntity_client.cpp:1802 (14022EB20)
void DynEntCl_TurnOffLight(DynEntityDef *dynEntDef)
{
	for (const short index : dynEntDef->physConstraints)
	{
		if (index == NO_CONSTRAINT || cm.constraints[index].type != CONSTRAINT_LIGHT)
			continue;
		const int entityNum = cm.constraints[index].centity_num[0];
		if (entityNum == -1 || !LocalClientIsActive(LOCAL_CLIENT_0))
			continue;
		if (centity_t *cent = CG_GetEntity(LOCAL_CLIENT_0, entityNum))
			cent->nextState.lerp.u.primaryLight.intensity = 0.0f;
	}
}

// 0056C620  DynEntity/DynEntity_client.cpp:1828 (14022EBE0; DynEnt_GetClientIdDrawType inlined)
void DynEntCl_Enable(unsigned short absId, bool enable)
{
	const unsigned short firstBrush = static_cast<unsigned short>(cm.originalDynEntCount + 256);
	const int drawType = absId >= firstBrush ? DYNENT_DRAW_BRUSH : DYNENT_DRAW_MODEL;
	const unsigned short dynEntId = drawType == DYNENT_DRAW_BRUSH ? static_cast<unsigned short>(absId - firstBrush) : absId;
	DynEntityClient *dynEntClient = &cm.dynEntClientList[drawType][dynEntId];
	if (enable)
	{
		dynEntClient->flags = 3;
		if (drawType == DYNENT_DRAW_MODEL)
			DynEntCl_LinkModel(dynEntId);
		else
			DynEntCl_LinkBrush(dynEntId);
		return;
	}
	dynEntClient->flags &= ~3;
	if (dynEntClient->physObjId)
	{
		Phys_ObjDestroy((PhysObjUserData *)dynEntClient->physObjId);
		dynEntClient->physObjId = nullptr;
	}
	DynEntCl_Unlink(dynEntId, drawType);
}

// 0056C990  DynEntity/DynEntity_client.cpp:1934 (14022EF10; CG_GetLocalClientGlobalsForEnt and CL_GetFirstActiveLocalClient
// inlined): an event one of the local players caused is for him, any other for the first local client
bool DynEntCl_EventNeedsProcessed(LocalClientNum_t localClientNum, int sourceEntityNum)
{
	for (int i = 0; i < MAX_LOCAL_CLIENTS; ++i)
	{
		if (!LocalClientIsActive(i) || clientUIActives[0].connectionState != CA_ACTIVE)
			continue;
		const snapshot_s *snap = cgArray->nextSnap;
		if (snap && (snap->ps.otherFlags & 6) && sourceEntityNum == snap->ps.clientNum)
			return true;
	}
	int first = -1;
	for (int i = 0; i < MAX_LOCAL_CLIENTS; ++i)
	{
		if (LocalClientIsActive(i))
		{
			first = i;
			break;
		}
	}
	return localClientNum == first;
}

// 0056D250  DynEntity/DynEntity_client.cpp:2988 (140231B10): none for the gun and the torso's middle
void MapHitLocationToRagdollBoneName(hitLocation_t hitLoc, unsigned int &boneName)
{
	boneName = 0;
	switch (hitLoc)
	{
	case HITLOC_HELMET:
	case HITLOC_HEAD:
		boneName = SL_FindLowercaseString("j_head");
		break;
	case HITLOC_NECK:
		boneName = SL_FindLowercaseString("j_neck");
		break;
	case HITLOC_TORSO_UPR:
		boneName = SL_FindLowercaseString("j_spineupper");
		break;
	case HITLOC_TORSO_LWR:
		boneName = SL_FindLowercaseString("j_spinelower");
		break;
	case HITLOC_R_ARM_UPR:
		boneName = SL_FindLowercaseString("j_elbow_ri");
		break;
	case HITLOC_L_ARM_UPR:
		boneName = SL_FindLowercaseString("j_elbow_le");
		break;
	case HITLOC_R_ARM_LWR:
	case HITLOC_R_HAND:
		boneName = SL_FindLowercaseString("j_wrist_ri");
		break;
	case HITLOC_L_ARM_LWR:
	case HITLOC_L_HAND:
		boneName = SL_FindLowercaseString("j_wrist_le");
		break;
	case HITLOC_R_LEG_UPR:
		boneName = SL_FindLowercaseString("j_knee_ri");
		break;
	case HITLOC_L_LEG_UPR:
		boneName = SL_FindLowercaseString("j_knee_le");
		break;
	case HITLOC_R_LEG_LWR:
	case HITLOC_R_FOOT:
		boneName = SL_FindLowercaseString("j_ankle_ri");
		break;
	case HITLOC_L_LEG_LWR:
	case HITLOC_L_FOOT:
		boneName = SL_FindLowercaseString("j_ankle_le");
		break;
	case HITLOC_SHIELD:
		boneName = SL_FindLowercaseString("tag_weapon_left");
		break;
	default:
		break;
	}
}
#endif
