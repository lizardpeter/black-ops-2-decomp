// cgame_mp/cg_scr_main_mp.cpp, Store build: the client scripts' commands that are multiplayer's own. Each comment gives
// the server's address and line and the Store MP's address. What follows an error is the original's too (see
// cgame/cg_scr_main_store.cpp).
#define T6_SOURCE "cgame_mp/cg_scr_main_mp.cpp"
#ifdef T6_STORE
#include "bgame/bg_actor_store.h"
#include "cgame/cg_script_store.h"
#include "clientscript/cscr_internal_store.h"

#include "game/g_scr_main_store.h"

// A field of a dynamic entity that scripts read and write by name
struct dynent_field_s
{
	const char *name;
	int ofs;
	int type;          // fieldtype_t
	int dynEntStruct;  // dynEntFieldType_t: which of its parts the field is in
	void (*setter)(unsigned short absDynEntId, const dynent_field_s *pField);
	void (*getter)(unsigned short absDynEntId, const dynent_field_s *pField);
};
static_assert(sizeof(dynent_field_s) == 0x28, "dynent_field_s (Store)");

// cgMedia's three icons of a player who can be revived: the Store's cgMedia_t isn't mapped yet, so they are named on
// their own
extern "C" Material *store_clientLastStandWaypoint;
extern "C" Material *store_clientAutoReviveWaypoint;
extern "C" Material *store_clientManualReviveWaypoint;

enum { NUM_PERKS = 0x3F };  // descriptive: BG_GetPerkIndexForName's answer for a name that isn't one's
extern const dvar_t *gump_name[];
void Sys_GumpPrint(const char *fmt, ...);
void Dvar_SetString(const dvar_t *dvar, const char *value);
void CL_FlushGump(int slot);
void DynEntCl_Enable(unsigned short absDynEntId, bool enable);
unsigned int BG_GetPerkIndexForName(const char *perkName);
bool CG_ClientHasPerk(LocalClientNum_t localClientNum, ClientNum_t clientNum, unsigned int perkIndex);


// 004A5E00  cgame_mp/cg_scr_main_mp.cpp:724 (14014AA00)
void CPlayerCmd_HasPerk(scr_entref_t entref)
{
	if (entref.entnum >= MAX_CLIENTS)
		CSCR_ERROR(va("hasperk() can only be called on local players %i", entref.entnum));
	const int localClientNum = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	if (localClientNum >= MAX_LOCAL_CLIENTS)
		CSCR_ERROR(va("player hasperk(<localClientNum>, <perk>): localClientNum out of range"));
	const char *perkName = Scr_GetString(SCRIPTINSTANCE_CLIENT, 1);
	const unsigned int perkIndex = BG_GetPerkIndexForName(perkName);
	if (perkIndex == NUM_PERKS)
		CSCR_ERROR(va("Unknown perk: %s\n", perkName));
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, CG_ClientHasPerk(static_cast<LocalClientNum_t>(localClientNum),
	                                                    static_cast<ClientNum_t>(entref.entnum), perkIndex));
}

// 004A5EC0  cgame_mp/cg_scr_main_mp.cpp:768 (14014AB60): always full
void CScr_GetVehicleHealth(scr_entref_t entref)
{
	const centity_t *cent = CScr_GetEntity(entref);
	if (cent->nextState.eType != ET_VEHICLE)
		CSCR_ERROR("GetVehicleHealth() can only be called on vehicles");
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, 1.0f);
}

// 004A5F80  cgame_mp/cg_scr_main_mp.cpp:794 (14014AC90)
void CScr_GetHeliDamageState(scr_entref_t entref)
{
	const centity_t *cent = CScr_GetEntity(entref);
	if (cent->nextState.eType != ET_HELICOPTER)
	{
		CSCR_ERROR("GetHeliDamageState() can only be called on helicopters");
		Scr_AddInt(SCRIPTINSTANCE_CLIENT, 0);
	}
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, cent->nextState.scale);  // un1.heliStage: the same byte
}

// name made up: an animation state's number, without the bit that says it was set again
static int AnimStateNumber(const centity_t *cent)
{
	return cent->nextState.animState & ~0x100;
}

// 004A6230  cgame_mp/cg_scr_main_mp.cpp:871 (14014AFC0; BG_Actor_GetAnimStateName inlined)
void CScr_GetAnimState(scr_entref_t entref)
{
	const centity_t *cent = CScr_GetEntity(entref);
	if (!IsActorType(cent->nextState.eType))
		CSCR_ERROR("GetAnimState() can only be called on actors");
	Scr_AddString(SCRIPTINSTANCE_CLIENT, SL_ConvertToString(*store_actorAnimStates[AnimStateNumber(cent)].name));
}

// 004A6300  cgame_mp/cg_scr_main_mp.cpp:896 (14014B100; BG_Actor_GetAnimStateCategoryName inlined)
void CScr_GetAnimStateCategory(scr_entref_t entref)
{
	const centity_t *cent = CScr_GetEntity(entref);
	if (!IsActorType(cent->nextState.eType))
		CSCR_ERROR("GetAnimStateCategory() can only be called on actors");
	const int category = store_actorAnimStates[AnimStateNumber(cent)].category;
	Scr_AddString(SCRIPTINSTANCE_CLIENT, SL_ConvertToString(*store_actorAnimStateCategories[category]));
}

// 004A54F0  cgame_mp/cg_scr_main_mp.cpp:407 (140149E30)
void CScr_PlayViewmodelFX()
{
	const LocalClientNum_t localClientNum = CScr_GetLocalClientNum(0);
	const int fxId = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1);
	const unsigned int tagName = Scr_GetConstString(SCRIPTINSTANCE_CLIENT, 2);
	if (!tagName)
		CSCR_ERROR("PlayViewmodelFX(): unable to find viewmodel tag.\n");
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, static_cast<int>(CG_PlayBoltedEffect(localClientNum, cgsArray->fxs[fxId],
	                                                                       CLIENT_VIEWMODEL_DOBJ + localClientNum, tagName)));
}

// 004A4E50  cgame_mp/cg_scr_main_mp.cpp:184 (140149540)
void CScr_SetRimIntensity()
{
	const int localClientNum = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	if (static_cast<unsigned int>(localClientNum) < 2 && LocalClientIsActive(localClientNum))
	{
		const float intensity = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
		if (intensity < 0.0f)
			CSCR_ERROR("setRimIntensity: intensity must be greater or equal to 0");
		cgArray->refdef.rimIntensity = intensity;
	}
}

// 004A4EC0  cgame_mp/cg_scr_main_mp.cpp:211 (1401495C0)
void CScr_SetGenericSceneValue()
{
	const int localClientNum = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	if (static_cast<unsigned int>(localClientNum) < 2 && LocalClientIsActive(localClientNum))
	{
		const int index = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1);
		if (index < 0 || index > 15)
			CSCR_ERROR("SetGenericSceneValue: index must range from 0-15");
		const float value = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 2);
		if (index >= 0 && index <= 15)
			cgArray->refdef.genericSceneVector[index / 4].v[index % 4] = value;
	}
}

// 004A8450  cgame_mp/cg_scr_main_mp.cpp:2000 (14014D510)
void Scr_SetCustomDynEntFieldReadOnly(unsigned short, const dynent_field_s *pField)
{
	CSCR_ERROR(va("dynent field field %s is read-only", pField->name));
}

// 0056D050  DynEntity/DynEntity_client.cpp (inlined): the first dynamic entity of that name, 0xFFFF for none. The number
// runs across both lists, the brush models' after the models' and the 256 that scripts may add to those.
static unsigned short DynEnt_GetDynEntity(unsigned int targetname)
{
	for (int drawType = 0; drawType < 2; ++drawType)
	{
		for (unsigned short i = 0; i < cm.dynEntCount[drawType]; ++i)
		{
			if (cm.dynEntDefList[drawType][i].targetname == targetname)
				return drawType ? i + cm.originalDynEntCount + 256 : i;
		}
	}
	return 0xFFFF;
}

// 004A8770  cgame_mp/cg_scr_main_mp.cpp:2155 (14014D6A0)
void CScr_GetDynEnt()
{
	const unsigned int targetname = Scr_GetConstString(SCRIPTINSTANCE_CLIENT, 0);
	const unsigned short absDynEntId = DynEnt_GetDynEntity(targetname);
	if (absDynEntId != 0xFFFF)
		Scr_AddObject(SCRIPTINSTANCE_CLIENT,
		              Scr_GetEntityId(SCRIPTINSTANCE_CLIENT, absDynEntId, 4, Com_LocalClients_GetPrimary()));
	else
		CSCR_ERROR(va("getdynent, failed to find dyn ent with targetname %s.", SL_ConvertToString(targetname)));
}

// 004A8BB0  cgame_mp/cg_scr_main_mp.cpp:2404 (14014DD10)
void CScr_SetDynEntEnabled()
{
	const scr_entref_t entref = Scr_GetEntityRef(SCRIPTINSTANCE_CLIENT, 0);
	bool enable = false;
	if (Scr_GetNumParam(SCRIPTINSTANCE_CLIENT) > 1)
		enable = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1) != 0;
	DynEntCl_Enable(entref.entnum, enable);
}

// 004A8C00  cgame_mp/cg_scr_main_mp.cpp:2430 (14014DD50)
void CScr_loadGump()
{
	const char *name = Scr_GetString(SCRIPTINSTANCE_CLIENT, 0);
	if (!name || !*name)
		return;
	const int slot = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1);
	Sys_GumpPrint("GScr_loadGump %s %u\n", name, slot);
	Dvar_SetString(gump_name[slot], name);
	Cbuf_AddText(Com_LocalClients_GetPrimary(), va("loadGump %s %u %u\n", name, 0, slot));
}

// 004A8C70  cgame_mp/cg_scr_main_mp.cpp:2456 (14014DE00)
void CScr_useAlternateReviveIcon()
{
	store_clientLastStandWaypoint =
	    Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0) ? store_clientAutoReviveWaypoint : store_clientManualReviveWaypoint;
}

// 004AA510  cgame_mp/cg_scr_main_mp.cpp:3814 (140150B70): its errors and its result go to the server's scripts, as the
// server's source has it, so a client script gets nothing back
void CScr_GetStance(scr_entref_t entref)
{
	const centity_t *cent = CScr_GetEntity(entref);
	if (!(cent->packed_bits[0] & NEXT_VALID))
		SCR_ERROR("GetStance can not be used on a player that is not in the snapshot.");
	if (cent->nextState.eType != ET_PLAYER && cent->nextState.eType != ET_PLAYER_INVISIBLE)
	{
		SCR_ERROR("GetStance is only defined for players.");
		return;
	}
	if (cent->nextState.lerp.eFlags & 8)
		Scr_AddConstString(SCRIPTINSTANCE_SERVER, scr_const.prone);
	else if (cent->nextState.lerp.eFlags & 4)
		Scr_AddConstString(SCRIPTINSTANCE_SERVER, scr_const.crouch);
	else
		Scr_AddConstString(SCRIPTINSTANCE_SERVER, scr_const.stand);
}

// name made up: the four commands that set a flag of the local player the entity is, in Zombies only
static void SetPlayerFlag(scr_entref_t entref, bool cg_t::*flag, bool value, const char *notPlayer, const char *noEffect)
{
	if (CG_GetLocalClientFromEntity(entref.entnum) == -1)
	{
		CSCR_ERROR(notPlayer);
		return;
	}
	if (!Com_SessionMode_IsMode(SESSIONMODE_ZOMBIES))
		return;
	for (int i = 0; i < MAX_LOCAL_CLIENTS; ++i)
	{
		if (LocalClientIsActive(i) && cgArray->nextSnap && cgArray->clientNum == entref.entnum)
		{
			cgArray->*flag = value;
			return;
		}
	}
	CSCR_ERROR(noEffect);
}

// 004AA980  cgame_mp/cg_scr_main_mp.cpp:4125 (1401515A0)
void CScr_UseAlternateAimParams(scr_entref_t entref)
{
	SetPlayerFlag(entref, &cg_t::useAlternateAimAssistParams, true, "You can only call UseAlternateAim on players.",
	              "UseAlternateAimParams had no effect...");
}

// 004AAA40  cgame_mp/cg_scr_main_mp.cpp:4169 (140151670)
void CScr_ClearAlternateAimParams(scr_entref_t entref)
{
	SetPlayerFlag(entref, &cg_t::useAlternateAimAssistParams, false, "You can only call ClearAlternateAim on players.",
	              "ClearAlternateAimParams had no effect...");
}

// 004AAB00  cgame_mp/cg_scr_main_mp.cpp:4215 (140151740)
void CScr_EquipFlashlight(scr_entref_t entref)
{
	SetPlayerFlag(entref, &cg_t::useFlashLight, true, "You can only call EquipFlashlight on players.",
	              "EquipFlashlight had no effect...");
}

// 004AABC0  cgame_mp/cg_scr_main_mp.cpp:4258 (140151810)
void CScr_RemoveFlashlight(scr_entref_t entref)
{
	SetPlayerFlag(entref, &cg_t::useFlashLight, false, "You can only call RemoveFlashlight on players.",
	              "RemoveFlashlight had no effect...");
}

// 004AAF10  cgame_mp/cg_scr_main_mp.cpp:4429 (1401519B0)
void CScr_IsExtraCam(scr_entref_t entref)
{
	cg_t *cg = cgArray;
	const int camIndex = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	if (camIndex < 0 || camIndex >= 4)
		CSCR_ERROR(va("IsExtraCam: camIndex out of range: %d", camIndex));
	cg->scriptExtraCam.entNum[camIndex] = entref.entnum;
}
#endif
