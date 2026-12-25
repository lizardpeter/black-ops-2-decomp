// cgame_mp/cg_scr_main_mp.cpp, Store build: the client scripts' commands that are multiplayer's own. Each comment gives
// the server's address and line and the Store MP's address. What follows an error is the original's too (see
// cgame/cg_scr_main_store.cpp).
#define T6_SOURCE "cgame_mp/cg_scr_main_mp.cpp"
#ifdef T6_STORE
#include "bgame/bg_actor_store.h"
#include "cgame/cg_scr_commands_store.h"
#include "EffectsCore/fx_system_store.h"
#include "bgame/bg_pmove_store.h"
#include "clientscript/cscr_internal_store.h"
#include "demo/demo.h"

#include "game/g_scr_main_store.h"

#include <xmmintrin.h>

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
void DB_FlushGump(int slot);  // CL_FlushGump, inlined
void DynEntCl_Enable(unsigned short absDynEntId, bool enable);
unsigned int BG_GetPerkIndexForName(const char *perkName);
bool CG_ClientHasPerk(LocalClientNum_t localClientNum, ClientNum_t clientNum, unsigned int perkIndex);


// physics/rope.h: a rope's particles, as far as this reads them
struct par_t
{
	vec3_t p;
	unsigned char unknownC[0x28 - 0xC];
};
struct rope_t
{
	par_t m_particles[25];
	unsigned char unknown3E8[0x73C - 0x3E8];  // m_constraints, m_entity_anchors
	int m_num_particles;
	unsigned char unknown740[0xC78 - 0x740];
};
static_assert(sizeof(rope_t) == 0xC78 && __builtin_offsetof(rope_t, m_num_particles) == 0x73C, "rope_t (Store)");
extern rope_t *g_ropes;

// universal/curve.h: a curve through some points
class cCurve
{
public:
	enum eCurveType
	{
		CURVE_BSPLINE = 3,
	};
	struct nodeData
	{
		unsigned char unknown0[0x24];
	};
	nodeData mNodes[300];
	int mNotifyEntNum;
	int mCameraEntNum;
	bool mNotifyLevel;
	float mSpeed;
	int mNumNodes;
	bool mActive;
	int mCurveType;  // eCurveType
	float mDistance;
	bool mDraw;
	vec4_t mDrawColor;
	bool mUseColor;
	bool mPaused;
	float mCurPos;
	float mCurServerPos;
	int mLastNode;
	int mIndex;
	void AddNode(vec3_t &point);
	void Build();
	void GetPos(float frac, vec3_t &pos);
	void Reinit()  // 00770890, inlined
	{
		mActive = true;
		mNumNodes = 0;
		mCurveType = 0;
		mDistance = 0.0f;
		mCurPos = 0.0f;
		mCurServerPos = 0.0f;
		mDraw = false;
		mUseColor = false;
		mPaused = true;
		mNotifyEntNum = ENTITYNUM_NONE;
		mNotifyLevel = false;
		mCameraEntNum = ENTITYNUM_NONE;
		mLastNode = -1;
	}
};
static_assert(sizeof(cCurve) == 0x2A78 && __builtin_offsetof(cCurve, mNumNodes) == 0x2A40, "cCurve");
extern cCurve g_ropeCurve;

// The fog client scripts set, until they switch to it
struct FogSettings
{
	float start;
	float r, g, b;
	float density;
	float heightDensity;
	float baseHeight;
	float fogColorScale;
	float sunFogColorR, sunFogColorG, sunFogColorB;
	float sunFogDirX, sunFogDirY, sunFogDirZ;
	float sunFogStartAng;
	float sunFogEndAng;
	float fogMaxOpacity;
};
extern FogSettings clientFogSettings;
void R_SetFogFromServer(int localClientNum, float start, float r, float g, float b, float density, float heightDensity,
                        float baseHeight, float fogColorScale, float sunFogColorR, float sunFogColorG, float sunFogColorB,
                        float sunFogDirX, float sunFogDirY, float sunFogDirZ, float sunFogStartAng, float sunFogEndAng,
                        float fogMaxOpacity);
void R_SwitchFog(int localClientNum, int fogvar, int startTime, int transitionTime);

struct WeaponVariantDef;
extern WeaponVariantDef *bg_weaponVariantDefs[];
Weapon CG_GetWeaponForName_Internal(const char *name);
struct zombieBoxWeapon_t
{
	unsigned short weaponNameIndex;  // of its model
	const WeaponVariantDef *pWeapDef;
	bool bIsDualWield;
};
static_assert(sizeof(zombieBoxWeapon_t) == 0x18, "zombieBoxWeapon_t (Store)");
extern zombieBoxWeapon_t zombieBoxWeapons[32];
extern int gNumZombieWeaponsInBox;

extern unsigned char bg_shellshockParms[][0x204];  // shellshock_parms_t
struct PhysPreset;
void AnglesToAxis(const vec3_t &angles, vec3_t *const axis);
void AxisToQuat(const vec3_t *const mat, vec4_t &out);
unsigned short DynEntCl_CreateEntityModel(XModel *model, const vec4_t &quat, const vec3_t &origin, const vec3_t &hitPos,
                                          const vec3_t &force, int flags, PhysPreset *physPreset);
struct XModelPhysics  // name made up: an XModel, as far as this reads it
{
	unsigned char unknown0[0x110];
	PhysPreset *physPreset;
};

int BG_GetClientFieldSetFromSetName(const char *setName);
struct clientField_t  // name made up: a registered client field, as far as this writes it
{
	unsigned char unknown0[0x24];
	float minFloat;
	float maxFloat;
};
// the server's returns nothing and takes the two numbers
clientField_t *BG_RegisterClientField(int fieldSet, const char *name, int version, unsigned int numBits, unsigned int type,
                                      unsigned __int64 func, int splitScreenHostOnly, int callbacksFor0WhenNew);
unsigned __int64 Scr_GetFunc(scriptInstance_t inst, unsigned int index);

struct LocalClientSlot  // name made up: Com_LocalClient_GetControllerIndex's table, 0x18 bytes a client
{
	int localClientNum;
	int controllerIndex;
	int unknown8[4];
};
extern int store_chatPlacementSplit;  // name made up: the table's start
void store_LUI_UpdateScoreInfo(int controllerIndex, bool force);  // name made up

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
		if (!(intensity >= 0.0f))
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
	cg->cameraData.scriptExtraCam.entNum[camIndex] = entref.entnum;
}

// 004A53C0  cgame_mp/cg_scr_main_mp.cpp:376 (140149C80)
void CScr_PlayFXOnTag()
{
	const LocalClientNum_t localClientNum = CScr_GetLocalClientNum(0);
	const int fxId = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1);
	const scr_entref_t entref = Scr_GetEntityRef(SCRIPTINSTANCE_CLIENT, 2);
	if (!Com_GetClientDObj(entref.entnum, localClientNum))
	{
		CSCR_ERROR(va("CScr_PlayFX: invalid entity for local client %i, either not in the snapshot for the client or dobj does "
		              "not exist yet",
		              localClientNum));
	}
	if (fxId < 1 || fxId >= MAX_EFFECT_NAMES)
		CSCR_ERROR(va("CScr_PlayFX: invalid effect id %d", fxId));
	const FxEffectDef *fxDef = cgsArray->fxs[fxId];
	const unsigned int boneName =
	    SL_FindLowercaseString(SL_ConvertToString(Scr_GetConstLowercaseString(SCRIPTINSTANCE_CLIENT, 3)));
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, static_cast<int>(CG_PlayBoltedEffect(localClientNum, fxDef, entref.entnum, boneName)));
}

// 004A75C0  cgame_mp/cg_scr_main_mp.cpp:1601 (14014C670)
void CScr_Objective_OnEntity()
{
	if (Scr_GetNumParam(SCRIPTINSTANCE_CLIENT) != 6)
		CSCR_ERROR(va("Expected 6 parameters, received %i\n", Scr_GetNumParam(SCRIPTINSTANCE_CLIENT)));
	CScr_GetLocalClientNum(0);
	cg_t *cg = cgArray;
	const int index = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1);
	if (index < 0 || index >= 32)
	{
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, 1,
		               va("index %i is an illegal objective index. Valid indexes are 0 to %i\n", index, 31));
		return;
	}
	const scr_entref_t entref = Scr_GetEntityRef(SCRIPTINSTANCE_CLIENT, 2);
	const bool rotateWithEntity = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 3) != 0;
	const bool clipToMap = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 4) != 0;
	const bool colorMaterialInCode = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 5) != 0;
	cg->clientObjectives[index].entNum = static_cast<short>(entref.entnum);
	for (objectiveMapInfo_t &info : cg->objectiveMapInfo[32 + index])
		info.flags = static_cast<unsigned char>((info.flags & ~0x1A) | rotateWithEntity << 1 | clipToMap << 3 | colorMaterialInCode << 4);
}

// 004A7AD0  cgame_mp/cg_scr_main_mp.cpp:1783 (14014CC00)
void CScr_SetClientVolumetricFog()
{
	const float start = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 0);
	if (!(start >= 0.0f))
		CSCR_ERROR("setClientVolFog: startDist must be greater or equal to 0");
	const float halfwayDist = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
	if (!(halfwayDist > 0.0f))
		CSCR_ERROR("setClientVolFog: halfwayDist must be greater than 0");
	const float halfwayHeight = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 2);
	if (!(halfwayHeight >= 0.0f))
		CSCR_ERROR("setClientVolFog: halfwayHeight must be greater or equal to 0");
	const float baseHeight = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 3);
	const float heightDensity = halfwayHeight >= 1.0f ? 1.0f / halfwayHeight : 0.0f;
	const float r = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 4);
	const float g = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 5);
	const float b = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 6);
	clientFogSettings.start = start;
	clientFogSettings.r = r;
	clientFogSettings.g = g;
	clientFogSettings.b = b;
	clientFogSettings.density = 1.0f / halfwayDist;
	clientFogSettings.heightDensity = heightDensity;
	clientFogSettings.baseHeight = baseHeight;
	if (Scr_GetNumParam(SCRIPTINSTANCE_CLIENT) == 8)
	{
		clientFogSettings.fogColorScale = 1.0f;
		clientFogSettings.sunFogColorR = 0.0f;
		clientFogSettings.sunFogColorG = 0.0f;
		clientFogSettings.sunFogColorB = 0.0f;
		clientFogSettings.sunFogDirX = 0.0f;
		clientFogSettings.sunFogDirY = 0.0f;
		clientFogSettings.sunFogDirZ = 0.0f;
		clientFogSettings.sunFogStartAng = 0.0f;
		clientFogSettings.sunFogEndAng = 0.0f;
		clientFogSettings.fogMaxOpacity = 1.0f;
		return;
	}
	clientFogSettings.fogColorScale = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 7);
	clientFogSettings.sunFogColorR = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 8);
	clientFogSettings.sunFogColorG = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 9);
	clientFogSettings.sunFogColorB = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 10);
	clientFogSettings.sunFogDirX = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 11);
	clientFogSettings.sunFogDirY = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 12);
	clientFogSettings.sunFogDirZ = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 13);
	clientFogSettings.sunFogStartAng = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 14);
	clientFogSettings.sunFogEndAng = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 15);
	clientFogSettings.fogMaxOpacity = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 17);  // 16 is the server's transition time
}

// 004A81F0  cgame_mp/cg_scr_main_mp.cpp:1910 (14014D270)
void CScr_SwitchToClientVolumetricFog()
{
	if (Scr_GetNumParam(SCRIPTINSTANCE_CLIENT) != 1)
		CSCR_ERROR("Incorrect number of parameters\nUSAGE: SwitchToClientVolumetricFog(localClientNum)\n");
	const LocalClientNum_t localClientNum = CScr_GetLocalClientNum(0);
	const int startTime = cgArray->time;
	const FogSettings &fog = clientFogSettings;
	R_SetFogFromServer(localClientNum, fog.start, fog.r, fog.g, fog.b, fog.density, fog.heightDensity, fog.baseHeight,
	                   fog.fogColorScale, fog.sunFogColorR, fog.sunFogColorG, fog.sunFogColorB, fog.sunFogDirX, fog.sunFogDirY,
	                   fog.sunFogDirZ, fog.sunFogStartAng, fog.sunFogEndAng, fog.fogMaxOpacity);
	R_SwitchFog(localClientNum, 1, startTime, 0);
}

// 004A8880  cgame_mp/cg_scr_main_mp.cpp:2236 (14014D8E0)
void CScr_SpawnDynEnt()
{
	const char *modelName = Scr_GetString(SCRIPTINSTANCE_CLIENT, 0);
	XModel *model = CG_GetXModel(modelName, LOCAL_CLIENT_0);
	if (!model)
	{
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, 0, va("spawndynent, failed to find model %s.", modelName));
		return;
	}
	if (!reinterpret_cast<const XModelPhysics *>(model)->physPreset)
	{
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, 0,
		               va("spawndynent, failed to spawn %s dyn ent because no physPreset is specified in the xmodel GDT.",
		                  modelName));
		return;
	}
	vec3_t origin, angles, axis[3];
	vec4_t quat;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 1, origin);
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 2, angles);
	AnglesToAxis(angles, axis);  // AnglesToQuat, inlined
	AxisToQuat(axis, quat);
	vec3_t hitPos = {}, force = {};
	const unsigned short absDynEntId = DynEntCl_CreateEntityModel(model, quat, origin, hitPos, force, 0, nullptr);
	Scr_AddObject(SCRIPTINSTANCE_CLIENT, Scr_GetEntityId(SCRIPTINSTANCE_CLIENT, absDynEntId, 4, Com_LocalClients_GetPrimary()));
}

// 004A8CD0  cgame_mp/cg_scr_main_mp.cpp:2504 (14014E070; Dvar_SetString inlined)
void CScr_flushGump()
{
	const int slot = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	Dvar_SetString(gump_name[slot], "");
	Sys_GumpPrint("GScr_flushGump %u\n", slot);
	DB_FlushGump(slot);
}

// 0040E6D0  bgame/bg_clientfields.cpp:239 (inlined)
static unsigned int BG_GetClientFieldTypeFromTypeName(unsigned short typeName)
{
	if (typeName == scr_const.cf_int)
		return 0;
	if (typeName == scr_const.cf_float)
		return 1;
	Com_Error(ERR_DROP, "Unknown type passed to BG_GetClientFieldTypeFromTypeName");
	return 0;
}

// 004A8FB0  cgame_mp/cg_scr_main_mp.cpp:2670 (14014E5E0)
void CScr_RegisterClientField()
{
	const char *setName = Scr_GetString(SCRIPTINSTANCE_CLIENT, 0);
	const char *fieldName = Scr_GetString(SCRIPTINSTANCE_CLIENT, 1);
	const int version = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 2);
	const int numBits = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 3);
	const unsigned short typeName = static_cast<unsigned short>(Scr_GetConstString(SCRIPTINSTANCE_CLIENT, 4));
	unsigned __int64 func = 0;
	if (Scr_GetType(SCRIPTINSTANCE_CLIENT, 5) != VAR_UNDEFINED)
		func = Scr_GetFunc(SCRIPTINSTANCE_CLIENT, 5);
	const int fieldSet = BG_GetClientFieldSetFromSetName(setName);
	if (fieldSet == -1)
	{
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, 0, va("%s not a valid name for a clientfield set.", setName));
		return;
	}
	if (numBits < 1 || numBits > 32)
	{
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, 1,
		               va("RegisterClientField can only accept bit ranges between 1 and 32.  %i requested.", numBits));
		return;
	}
	const unsigned int type = BG_GetClientFieldTypeFromTypeName(typeName);
	int splitScreenHostOnly = 0;
	int callbacksFor0WhenNew = 0;
	float minFloat = 0.0f;
	float maxFloat = 1.0f;
	if (Scr_GetNumParam(SCRIPTINSTANCE_CLIENT) > 6)
		splitScreenHostOnly = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 6) == 1;
	if (Scr_GetNumParam(SCRIPTINSTANCE_CLIENT) > 7)
		callbacksFor0WhenNew = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 7) == 1;
	if (Scr_GetNumParam(SCRIPTINSTANCE_CLIENT) > 8)
		minFloat = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 8);
	if (Scr_GetNumParam(SCRIPTINSTANCE_CLIENT) > 9)
		maxFloat = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 9);
	clientField_t *field = BG_RegisterClientField(fieldSet, fieldName, version, static_cast<unsigned int>(numBits), type, func,
	                                              splitScreenHostOnly, callbacksFor0WhenNew);
	if (field)
	{
		field->minFloat = minFloat;
		field->maxFloat = maxFloat;
	}
}

// 004A9660  cgame_mp/cg_scr_main_mp.cpp:3000 (14014F0E0): nothing when the box is full
void CScr_AddZombieBoxWeapon()
{
	const char *weaponName = Scr_GetString(SCRIPTINSTANCE_CLIENT, 0);
	const char *modelName = Scr_GetString(SCRIPTINSTANCE_CLIENT, 1);
	const int isDualWield = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 2);
	for (zombieBoxWeapon_t &entry : zombieBoxWeapons)
	{
		if (entry.weaponNameIndex)
			continue;
		entry.weaponNameIndex = static_cast<unsigned short>(CG_GetModelIndex(modelName, LOCAL_CLIENT_0));
		entry.bIsDualWield = isDualWield == 1;
		const Weapon weapon = BG_GetWeaponForFullName(weaponName, CG_GetWeaponForName_Internal);
		if (!weapon.weaponIdx)
			CSCR_ERROR(va("AddZombieBoxWeapon: Failed to find weapon %s", weaponName));
		++gNumZombieWeaponsInBox;
		entry.pWeapDef = bg_weaponVariantDefs[weapon.weaponIdx];
		return;
	}
}

// 004A99D0  cgame_mp/cg_scr_main_mp.cpp:3119 (14014F5D0; Rope_GetPosition inlined): a rope without particles leaves the
// result as the stack had it
void CScr_RopeGetPosition()
{
	const int ropeIndex = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	const float frac = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
	if (!(frac >= 0.0f) || frac > 1.0f)
		CSCR_ERROR("The fraction must be between 0 and 1");
	vec3_t pos;
	rope_t *rope = &g_ropes[ropeIndex];
	if (rope->m_num_particles)
	{
		g_ropeCurve.Reinit();
		for (int i = 0; i < rope->m_num_particles; ++i)
			g_ropeCurve.AddNode(rope->m_particles[i].p);
		if (g_ropeCurve.mCurveType != cCurve::CURVE_BSPLINE)
			g_ropeCurve.mCurveType = cCurve::CURVE_BSPLINE;
		g_ropeCurve.Build();
		g_ropeCurve.GetPos(frac, pos);
	}
	Scr_AddVector(SCRIPTINSTANCE_CLIENT, pos);
}

// 004A9E60  cgame_mp/cg_scr_main_mp.cpp:3424 (1401503C0)
void CScrCmd_ShellShock(scr_entref_t entref)
{
	CG_GetEntity(static_cast<LocalClientNum_t>(entref.client), entref.entnum);
	CScr_GetLocalClientNum(0);
	const char *name = Scr_GetString(SCRIPTINSTANCE_CLIENT, 1);
	const int duration = RoundHalfUp(Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 2) * 1000.0f);
	if (duration < 0 || duration > 60000)
	{
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, 1,
		               va("duration %g should be >= 0 and <= 60", static_cast<double>(duration * 0.001f)));
	}
	cg_t *cg = cgArray;
	for (int i = 1; i < MAX_SHELLSHOCKS; ++i)
	{
		if (I_stricmp(CL_GetConfigString(CS_SHELLSHOCKS + i), name))
			continue;
		cg->shellshock.duration = duration;
		cg->shellshock.parms = reinterpret_cast<const shellshock_parms_t *>(bg_shellshockParms[i]);
		cg->shellshock.startTime = cg->time;
		return;
	}
	CSCR_ERROR(va("shellshock '%s' was not precached.  You need to precache it in the server script before calling it on the "
	              "client.\n",
	              name));
}

static void SetTeamFlagAway(LocalClientNum_t localClientNum, int team, int away)  // name made up
{
	// Com_LocalClient_GetControllerIndex, inlined
	const LocalClientSlot &slot = reinterpret_cast<const LocalClientSlot *>(&store_chatPlacementSplit)[localClientNum];
	const int controllerIndex = slot.localClientNum == localClientNum ? slot.controllerIndex : -1;
	switch (team)
	{
	case 1:
		cgArray->alliesFlagAway = away != 0;
		break;
	case 2:
		cgArray->axisFlagAway = away != 0;
		break;
	}
	store_LUI_UpdateScoreInfo(controllerIndex, true);
}

// 004AA630  cgame_mp/cg_scr_main_mp.cpp:3848 (140150CB0)
void CScr_SetFlagAsAway(scr_entref_t entref)
{
	const centity_t *cent = CScr_GetEntity(entref);
	if (!(cent->packed_bits[0] & NEXT_VALID))
	{
		CSCR_ERROR("SetFlagAsAway must be called on a valid entity");
		return;
	}
	const LocalClientNum_t localClientNum = CScr_GetLocalClientNum(0);
	const int away = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1);
	SetTeamFlagAway(localClientNum, cent->nextState.lerp.teamAndOwnerIndex & 0xF, away);
}

// 004A9A80  cgame_mp/cg_scr_main_mp.cpp:3165 (14014F7D0)
void CScr_SetTeamFlagAsAway()
{
	const LocalClientNum_t localClientNum = CScr_GetLocalClientNum(0);
	const int team = Scr_GetTeam(SCRIPTINSTANCE_CLIENT, 1);
	const int away = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 2);
	SetTeamFlagAway(localClientNum, team, away);
}

// ---- the shorter commands ---------------------------------------------------------------------------------------------

scr_animtree_t Scr_GetAnimTree(scriptInstance_t inst, unsigned int index, unsigned int user);
void BG_AnimStateDef_Precache(int aiIndex, scr_animtree_t animtree, unsigned short animStateDefName);

// 004A8E50  cgame_mp/cg_scr_main_mp.cpp:2582 (14014E2A0): the tree itself isn't used
void CScr_ScriptMoversUseAnimTree()
{
	Scr_GetAnimTree(SCRIPTINSTANCE_CLIENT, 0, 0);
}
// 004A8E00  cgame_mp/cg_scr_main_mp.cpp:2554 (14014E210): only for a client whose server is another's
void CScr_PrecacheAnimStateDef()
{
	if (Store_DvarGetBool(sv_running))
		return;
	const int aiIndex = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	const scr_animtree_t animtree = Scr_GetAnimTree(SCRIPTINSTANCE_CLIENT, 1, 0);
	BG_AnimStateDef_Precache(aiIndex, animtree, static_cast<unsigned short>(Scr_GetConstString(SCRIPTINSTANCE_CLIENT, 2)));
}

// 004A65A0  cgame_mp/cg_scr_main_mp.cpp:970 (14014B6B0)
void CScr_GetCurrentWeapon()
{
	CScr_GetLocalClientNum(0);
	Scr_AddString(SCRIPTINSTANCE_CLIENT, bg_weaponVariantDefs[cgArray->predictedPlayerState.weapon.weaponIdx]->szInternalName);
}
// 004A66B0  cgame_mp/cg_scr_main_mp.cpp:999 (14014B720)
void CScr_GetCurrentWeaponIncludingMelee()
{
	CScr_GetLocalClientNum(0);
	const playerState_s *ps = &cgArray->predictedPlayerState;
	const bool isMeleeing = ps->weaponstate >= WEAPONSTATE_MELEE_INIT && ps->weaponstate <= WEAPONSTATE_MELEE_END;
	const Weapon weapon = isMeleeing ? ps->meleeWeapon : ps->weapon;
	Scr_AddString(SCRIPTINSTANCE_CLIENT, bg_weaponVariantDefs[weapon.weaponIdx]->szInternalName);
}

// 004A6910  cgame_mp/cg_scr_main_mp.cpp:1068 (14014B910)
void CScr_SetLocalRadarEnabled()
{
	CScr_GetLocalClientNum(0);
	cg_t *cgameGlob = cgArray;
	cgameGlob->hasLocalRadar = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1) != 0;
}
// 004A69A0  cgame_mp/cg_scr_main_mp.cpp:1094 (14014B980)
void CScr_SetLocalRadarPosition()
{
	CScr_GetLocalClientNum(0);
	cg_t *cgameGlob = cgArray;
	vec3_t origin;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 1, origin);
	cgameGlob->localRadarPos.x = origin.x;
	cgameGlob->localRadarPos.y = origin.y;
}
// 004A6B10  cgame_mp/cg_scr_main_mp.cpp:1145 (14014BAC0)
void CScr_SetExtraCamActive()
{
	CScr_GetLocalClientNum(0);
	cg_t *cgameGlob = cgArray;
	cgameGlob->extraCamActive = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1) != 0;
}
// 004A6C50  cgame_mp/cg_scr_main_mp.cpp:1198 (14014BC20)
void CScr_SetExtraCamStatic()
{
	CScr_GetLocalClientNum(0);
	cg_t *cgameGlob = cgArray;
	cgameGlob->extraCamStatic = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1) != 0;
}
// 004A6CF0  cgame_mp/cg_scr_main_mp.cpp:1228 (14014BCA0)
void CScr_SetExtraCamOrigin()
{
	CScr_GetLocalClientNum(0);
	cg_t *cgameGlob = cgArray;
	vec3_t origin;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 1, origin);
	cgameGlob->extraCamOrigin = origin;
}
// 004A6DC0  cgame_mp/cg_scr_main_mp.cpp:1251 (14014BD30)
void CScr_SetExtraCamAngles()
{
	CScr_GetLocalClientNum(0);
	cg_t *cgameGlob = cgArray;
	vec3_t angles;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 1, angles);
	cgameGlob->extraCamAngles = angles;
}
// 004AADC0  cgame_mp/cg_scr_main_mp.cpp:4387 (1401518E0)
void CScr_SetMultiExtraCamActive(scr_entref_t)
{
	cgArray->cameraData.scriptExtraCam.multiCamRequest = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0) != 0;
}

// 004A7060  cgame_mp/cg_scr_main_mp.cpp:1385 (14014C050)
void CScr_InitClientObjectives()
{
	CScr_GetLocalClientNum(0);
	for (objective_t &objective : cgArray->clientObjectives)
	{
		objective.state = 0;  // OBJST_EMPTY
		objective.origin.x = 0.0f;  // the Store clears eight bytes, the server only the state
	}
}

void DynEntCl_Launch(unsigned short dynEntId, const vec3_t &force, const vec3_t *const hitp);
// 004A8990  cgame_mp/cg_scr_main_mp.cpp:2294 (14014DA80)
void CScr_LaunchDynEnt()
{
	const scr_entref_t entref = Scr_GetEntityRef(SCRIPTINSTANCE_CLIENT, 0);
	vec3_t force;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 1, force);
	if (Scr_GetNumParam(SCRIPTINSTANCE_CLIENT) > 2)
	{
		vec3_t hitp;
		Scr_GetVector(SCRIPTINSTANCE_CLIENT, 2, hitp);
		DynEntCl_Launch(entref.entnum, force, &hitp);
	}
	else
	{
		DynEntCl_Launch(entref.entnum, force, nullptr);
	}
}

extern Material *store_clientTeamReviveWaypoint[];  // name made up: cgMedia.clientTeamReviveWaypoint, by team
extern Material *store_defaultMaterial;             // name made up: rgp.defaultMaterial
Material *Material_RegisterHandle(const char *name, int imageTrack, bool errorIfMissing, int waitTime);
// 004A8CA0  cgame_mp/cg_scr_main_mp.cpp:2474 (14014DE30)
void CScr_setTeamReviveIcon()
{
	const int team = Scr_GetTeam(SCRIPTINSTANCE_CLIENT, 0);
	const char *name = CScr_GetString(1);
	store_clientTeamReviveWaypoint[team] = *name ? Material_RegisterHandle(name, 7, false, 0) : store_defaultMaterial;
}

// 004A8E70  cgame_mp/cg_scr_main_mp.cpp:2600 (14014E320)
void CScr_SetLutVolumeActiveBank()
{
	CScr_GetLocalClientNum(0);
	cgArray->refdef.lutBankMask = static_cast<unsigned short>(Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1) & 7);
}
// 004A8EC0  cgame_mp/cg_scr_main_mp.cpp:2614 (14014E380)
void CScr_SetLutScriptIndex()
{
	CScr_GetLocalClientNum(0);
	cgArray->refdef.lutScriptIndex = static_cast<short>(Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1) - 1);
}
// 004A8F10  cgame_mp/cg_scr_main_mp.cpp:2629 (14014E3E0)
void CScr_SetWorldFogActiveBank()
{
	CScr_GetLocalClientNum(0);
	cgArray->refdef.worldFogMode = static_cast<unsigned short>(Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1));
}
// 14014E2B0, name made up: the command enabledarkness, which the server hasn't
void CScr_EnableDarkness()
{
	CScr_GetLocalClientNum(0);
	cgArray->refdef.darkness = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1) > 0;
}

extern int store_serverHighestClientFieldVersion;  // name made up: what CG_GetServerHighestClientFieldVersion returns
// 004A9620  cgame_mp/cg_scr_main_mp.cpp:2989 (14014F050)
void CScr_GetServerHighestClientFieldVersion()
{
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, store_serverHighestClientFieldVersion);
}
// 004A9640  cgame_mp/cg_scr_main_mp.cpp:2994 (14014F0B0)
void CScr_ResetZombieBoxWeapons()
{
	memset(zombieBoxWeapons, 0, sizeof(zombieBoxWeapons));
	gNumZombieWeaponsInBox = 0;
}
// 004A9720  cgame_mp/cg_scr_main_mp.cpp:3041 (14014F260)
void CScr_SetMapLatLong()
{
	cg_level.mapLatLongOrigin.x = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 0);
	cg_level.mapLatLongOrigin.y = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
	cg_level.mapLatLong.x = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 2);
	cg_level.mapLatLong.y = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 3);
}

// ---- radar scramblers

// 004A9FD0  cgame_mp/cg_scr_main_mp.cpp:3501 (1401505C0)
void CScr_SetEnemyGlobalScrambler(scr_entref_t)
{
	cg_t *cgameGlob = cgArray;
	cgameGlob->globalScramblerActive = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
}
// name made up: from 0 to 1. The original raises the error in the server's scripts, not in the client's that asked (B0420)
static float CScr_GetScramblerAmount()
{
	const float amount = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 0);
	if (!(amount >= 0.0f) || amount > 1.0f)
		Scr_Error(SCRIPTINSTANCE_SERVER, "float value must be between 0 and 1");
	return amount;
}
// 004AA030  cgame_mp/cg_scr_main_mp.cpp:3525 (1401505F0)
void CScr_SetEnemyScramblerAmount(scr_entref_t)
{
	cg_t *cgameGlob = cgArray;
	cgameGlob->scramblerEnemyAlpha = CScr_GetScramblerAmount();
}
// 004AA0C0  cgame_mp/cg_scr_main_mp.cpp:3552 (140150650)
void CScr_SetFriendlyScramblerAmount(scr_entref_t)
{
	cg_t *cgameGlob = cgArray;
	cgameGlob->scramblerFriendlyAlpha = CScr_GetScramblerAmount();
}
// 004AA150  cgame_mp/cg_scr_main_mp.cpp:3577 (1401506B0)
void CScr_GetFriendlyScramblerAmount(scr_entref_t)
{
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, cgArray->scramblerFriendlyAlpha);
}
// 004AA1B0  cgame_mp/cg_scr_main_mp.cpp:3595 (140150720)
void CScr_GetEnemyScramblerAmount(scr_entref_t)
{
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, cgArray->scramblerEnemyAlpha);
}
// 004AA210  cgame_mp/cg_scr_main_mp.cpp:3613 (140150790)
void CScr_IsScrambled(scr_entref_t)
{
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, cgArray->scramblerEnemyAlpha > 0.01f);
}
// 004AA280  cgame_mp/cg_scr_main_mp.cpp:3637 (140150810)
void CScr_SetNearestEnemyScrambler(scr_entref_t)
{
	centity_t *cent = CScr_GetAnyEntity(Scr_GetEntityRef(SCRIPTINSTANCE_CLIENT, 0));
	cgArray->closestEnemyScrambler = cent;
}
// 004AA2B0  cgame_mp/cg_scr_main_mp.cpp:3657 (140150870)
void CScr_ClearNearestEnemyScrambler(scr_entref_t)
{
	cgArray->closestEnemyScrambler = nullptr;
}
void CG_AddFriendlyScrambler(LocalClientNum_t localClientNum, float x, float y, int handle);
// 004AA2D0  cgame_mp/cg_scr_main_mp.cpp:3677 (140150890)
void CScr_AddFriendlyScrambler(scr_entref_t entref)
{
	const float x = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 0);
	const float y = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
	const int handle = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 2);
	CG_AddFriendlyScrambler(static_cast<LocalClientNum_t>(entref.client), x, y, handle);
}
// 004AA330  cgame_mp/cg_scr_main_mp.cpp:3703 (1401508F0; CG_RemoveFriendlyScrambler inlined)
void CScr_RemoveFriendlyScrambler(scr_entref_t)
{
	const int handle = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	for (CompassScrambler &scrambler : cgArray->compassScrambler)
	{
		if (scrambler.handle == handle)
		{
			scrambler.startTime = 0;
			scrambler.handle = 0;
			return;
		}
	}
}
// 004AA350  cgame_mp/cg_scr_main_mp.cpp:3723 (140150950; CG_RemoveAllFriendlyScramblers inlined)
void CScr_RemoveAllFriendlyScramblers(scr_entref_t)
{
	for (CompassScrambler &scrambler : cgArray->compassScrambler)
	{
		scrambler.startTime = 0;
		scrambler.handle = 0;
	}
}

// How the names over the players' heads come and go (cgame/cg_draw_names.cpp)
struct OverheadFade
{
	int nextCheckTime;
	int lastTime;
	int startTime;
	bool visible;
	float alphaScale;
};
static_assert(sizeof(OverheadFade) == 0x14, "OverheadFade");
extern OverheadFade overheadFade[1][18];
// 004AA950  cgame_mp/cg_scr_main_mp.cpp:4107 (140151560)
void CScr_SetAlphaFadeForName(scr_entref_t entref)
{
	const float alphaScale = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 0);
	overheadFade[entref.client][entref.entnum].alphaScale = alphaScale;
}

// 004A58B0  cgame_mp/cg_scr_main_mp.cpp:517 (14014A2B0)
void CScr_IsDemoPlaying()
{
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, demo.state == DEMO_STATE_PLAYING ? 1 : 0);
}
// 004A64D0  cgame_mp/cg_scr_main_mp.cpp:948 (14014B610)
void CScr_IsADS()
{
	CScr_GetLocalClientNum(0);
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, !(cgArray->predictedPlayerState.fWeaponPosFrac <= 0.0f)); // true for a NaN too
}
// 004A6BB0  cgame_mp/cg_scr_main_mp.cpp:1174 (14014BB40)
void CScr_GetExtraCamStatic()
{
	CScr_GetLocalClientNum(0);
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, cgArray->extraCamStatic ? 1 : 0);
}
// 004A6E90  cgame_mp/cg_scr_main_mp.cpp:1274 (14014BDC0)
void CScr_IsCameraSpikeToggled()
{
	enum { PWF_CAMERA_SPIKE = 0x800000 };  // descriptive
	CScr_GetLocalClientNum(0);
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, cgArray->predictedPlayerState.weapFlags & PWF_CAMERA_SPIKE ? 1 : 0);
}
// 004A7DC0  cgame_mp/cg_scr_main_mp.cpp:1861 (14014CEE0)
void CScr_GetServerVolumetricFogDensity()
{
	CScr_GetLocalClientNum(0);
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, cgArray->serverFogSettings.density);
}
// 004A6A60  cgame_mp/cg_scr_main_mp.cpp:1117 (14014BA00): undefined for none
void CScr_SetExtraCamEntity()
{
	CScr_GetLocalClientNum(0);
	cg_t *cgameGlob = cgArray;
	if (Scr_GetType(SCRIPTINSTANCE_CLIENT, 1) != VAR_UNDEFINED)
		cgameGlob->extraCamEntity = Scr_GetEntityRef(SCRIPTINSTANCE_CLIENT, 1).entnum;
	else
		cgameGlob->extraCamEntity = ENTITYNUM_NONE;
}
// 004A6FB0  cgame_mp/cg_scr_main_mp.cpp:1308 (14014BF80)
void CScr_GetLocalPlayerTeam()
{
	const LocalClientNum_t localClientNum = CScr_GetLocalClientNum(0);
	if (LocalClientIsActive(localClientNum))
		Scr_AddTeam(SCRIPTINSTANCE_CLIENT, cgArray->bgs.clientinfo[cgArray->predictedPlayerState.clientNum].team);
	else
		Scr_AddUndefined(SCRIPTINSTANCE_CLIENT);
}
static void CScr_AddPlayer(int localClientNum, int entnum)  // name made up: CScr_AddEntity
{
	Scr_AddObject(SCRIPTINSTANCE_CLIENT, Scr_GetEntityId(SCRIPTINSTANCE_CLIENT, entnum, 0, static_cast<LocalClientNum_t>(localClientNum)));
}
// 004A5AB0  cgame_mp/cg_scr_main_mp.cpp:626 (14014A640): the local player while he watches nobody
void CScr_PlayerBeingSpectated()
{
	const LocalClientNum_t localClientNum = CScr_GetLocalClientNum(0);
	const cg_t *cgameGlob = cgArray;
	if (cgameGlob->predictedPlayerState.otherFlags & 0x1A)
		CScr_AddPlayer(localClientNum, CG_GetEntity(localClientNum, cgameGlob->predictedPlayerState.clientNum)->nextState.number);
	else
		CScr_AddPlayer(localClientNum, cgameGlob->predictedPlayerEntity.nextState.number);
}
centity_t *CG_EntGetLinkToParent(LocalClientNum_t localClientNum, centity_t *cent);
// 004AA790  cgame_mp/cg_scr_main_mp.cpp:3891 (140150E50)
void CScr_GetParentEntity(scr_entref_t entref)
{
	const centity_t *parent = CG_EntGetLinkToParent(static_cast<LocalClientNum_t>(entref.client), CScr_GetAnyEntity(entref));
	if (parent)
		CScr_AddPlayer(entref.client, parent->nextState.number);
	else
		Scr_AddUndefined(SCRIPTINSTANCE_CLIENT);
}
static void SetEntityBit(scr_entref_t entref, int bit)  // name made up: one of centity_t's bits from the argument's lowest
{
	centity_t *cent = CScr_GetEntity(entref);
	const unsigned int value = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	cent->packed_bits[1] &= ~(1u << bit);
	cent->packed_bits[1] |= (value & 1) << bit;
}
// 004A6180  cgame_mp/cg_scr_main_mp.cpp:847 (14014AF00)
void CScrCmd_SetRenderInThirdPersonSpectate(scr_entref_t entref)
{
	SetEntityBit(entref, 6);
}
// 004A5D50  cgame_mp/cg_scr_main_mp.cpp:702 (14014A930)
void CScrCmd_OverrideLightingOrigin(scr_entref_t entref)
{
	SetEntityBit(entref, 7);
}
// 004AAE30  cgame_mp/cg_scr_main_mp.cpp:4409 (140151910)
void CScr_SetSonarAttachmentEnabled(scr_entref_t entref)
{
	CScr_GetEntity(entref);
	cg_t *cgameGlob = cgArray;
	cgameGlob->sonarAttachmentFullscreenOn = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0) != 0;
}
// 004A5800  cgame_mp/cg_scr_main_mp.cpp:490 (14014A200; CG_StopWaterSheetFX inlined)
void CScr_StopWaterSheetFX()
{
	CScr_GetLocalClientNum(0);
	float duration = 0.0f;
	if (Scr_GetNumParam(SCRIPTINSTANCE_CLIENT) > 1)
		duration = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
	const int msec = _mm_cvttss_si32(_mm_set_ss(duration * 1000.0f));
	cg_t *cgameGlob = cgArray;
	ScreenFx &fx = cgameGlob->refdef.waterSheetingFx;
	if (msec > 0)
	{
		if (!fx.startMSec)
		{
			fx.duration = msec;
			fx.startMSec = cgameGlob->time;
		}
	}
	else
	{
		fx.enabled = false;
		fx.duration = 0;
		fx.blurRadius = 0.0f;
	}
}
int Sys_Milliseconds();
// 004A8D10  cgame_mp/cg_scr_main_mp.cpp:2522 (14014E140): a gump's change of screen, at once in its colour
void CScr_setHideGumpAlpha()
{
	CScr_GetLocalClientNum(0);
	cg_t *cgameGlob = cgArray;
	cgameGlob->gumpTransitionState = 1;
	cgameGlob->gumpTransitionAlpha = 1.0f;
	cgameGlob->gumpTransitionTime = demo.state == DEMO_STATE_PLAYING ? Sys_Milliseconds() : cgameGlob->time;
	if (Scr_GetNumParam(SCRIPTINSTANCE_CLIENT) > 1)
		Scr_GetVector(SCRIPTINSTANCE_CLIENT, 1, cgameGlob->gumpTransitionColor);
}
unsigned int BG_GetClientFieldVersion(const char *pSetName, const char *pFieldName);
// 004A95F0  cgame_mp/cg_scr_main_mp.cpp:2972 (14014EF90)
void CScr_GetClientFieldVersion()
{
	const char *pSetName = CScr_GetString(0);
	const char *pFieldName = CScr_GetString(1);
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, BG_GetClientFieldVersion(pSetName, pFieldName));
}
// 004A9A60  cgame_mp/cg_scr_main_mp.cpp:3145 (14014F720; GetRopeIndex inlined): its number among the map's, -1 for none
void CScr_GetRope()
{
	enum { CONSTRAINT_ROPE = 8 };
	const unsigned int targetname = Scr_GetConstString(SCRIPTINSTANCE_CLIENT, 0);
	int ropeIndex = 0;
	for (int i = 0;; ++i)
	{
		if (i >= cm.num_constraints)
		{
			ropeIndex = -1;
			break;
		}
		if (cm.constraints[i].type != CONSTRAINT_ROPE)
			continue;
		if (cm.constraints[i].targetname == targetname)
			break;
		++ropeIndex;
	}
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, ropeIndex);
}
// 004A4D90  cgame_mp/cg_scr_main_mp.cpp:157 (140149460): at once, unless the third argument says 0
void CScr_DeleteFX()
{
	const int numParams = Scr_GetNumParam(SCRIPTINSTANCE_CLIENT);
	CScr_GetLocalClientNum(0);
	const unsigned int handle = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1);
	bool forcekill = true;
	if (numParams > 2)
		forcekill = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 2) != 0;
	FX_ThroughWithEffectHandle(fx_systemPool, handle, forcekill);
}
#endif
