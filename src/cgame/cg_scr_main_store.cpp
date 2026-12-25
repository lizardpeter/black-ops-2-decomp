// cgame/cg_scr_main.cpp, Store build: the client scripts' commands and entity fields. Each comment gives the server's
// address and line and the Store MP's address.
//
// An error a command raises doesn't leave it when the script VM lets it return (Scr_ErrorInternal), so what follows one is
// the original's too, however odd it reads. Where a comparison is written !(a >= b), a number that isn't one counts as less.
#define T6_SOURCE "cgame/cg_scr_main.cpp"
#ifdef T6_STORE
#include "cgame/cg_script_store.h"
#include "clientscript/cscr_internal_store.h"

#include "game/g_scr_main_store.h"
#include "sound/snd_public_async_store.h"
#include "ui/ui.h"
#include "ui/ui_shared.h"
#include "xanim/xanim_store.h"

#include <string.h>


enum fieldtype_t : int;
void Scr_GetGenericField(scriptInstance_t inst, unsigned char *b, fieldtype_t type, int ofs, unsigned int num);
extern const char *s_vehicleClassNames[];  // bgame/bg_misctables.cpp
extern "C" uiInfo_s store_uiRefresh_info;  // the one uiInfo_s (UI_GetInfo, inline here)
extern UiContext cgDC[1];
void CG_UpdateFakeEntityLink(LocalClientNum_t localClientNum, centity_t *cent, int parentEntNum, int tagName);

scr_anim_s Scr_GetAnim(scriptInstance_t inst, unsigned int index, XAnimTree_s *tree);
void XAnimClearGoalWeightInternal(XAnimTree_s *tree, unsigned int infoIndex, float blendTime, int forceBlendTime, int cmdIndex);
void XAnimClearTreeGoalWeightsInternal(XAnimTree_s *tree, unsigned int infoIndex, float blendTime, int forceBlendTime,
                                       int cmdIndex);
void XAnimSetTime(XAnimTree_s *tree, unsigned int animIndex, float time, int cmdIndex);
extern XAnimInfo g_xAnimInfo[] __asm__("t6s@xanim/xanim.cpp@@g_xAnimInfo");
extern const dvar_t *com_maxclients;
XAnimTree_s *CScr_GetAnimTree(const centity_t *cent);
SndEntHandle CG_SndEntHandle(LocalClientNum_t localClientNum, int entityNum);
int CG_PlaySoundWithHandle(LocalClientNum_t localClientNum, int entitynum, const vec3_t *origin, int fadeMs, bool doNotify,
                           float attenuation, unsigned int id);
unsigned int SND_FindAliasId(const char *name);
void BG_EvaluateTrajectory(const trajectory_t *tr, int atTime, vec3_t &result);
bool Dvar_IsValidName(const char *dvarName);
dvar_t *Dvar_FindMalleableVar(const char *dvarName);
void Dvar_SetFromStringFromSource(const dvar_t *dvar, const char *string, DvarSetSource source);
const dvar_t *_Dvar_RegisterString(const char *dvarName, const char *value, unsigned int flags);
enum msgLocErrType_t
{
	LOCMSG_SAFE = 0,
};
const char *SEH_LocalizeTextMessage(const char *pszInputBuffer, const char *pszMessageType, msgLocErrType_t errType);
bool SEH_ReplaceDirective(LocalClientNum_t localClientNum, unsigned int *searchPos, unsigned int *dstLen, char *const dstString,
                          unsigned int size);
struct surfaceName_t  // name made up: what a surface type is called, and what the map's compiler makes of it
{
	const char *name;
	unsigned int unknown8[4];
};
static_assert(sizeof(surfaceName_t) == 0x18, "surfaceName_t (Store)");
extern surfaceName_t store_surfaceNames[];  // name made up; the first type, 0, has no entry

// universal/com_math.cpp's random numbers, as the client's scripts draw them (the server's have their own holdrand)
extern unsigned int com_math_holdrand __asm__("t6s@universal/com_math.cpp@@holdrand");
static int CScr_RandomInt(int min, int max)  // com_math.cpp's irand, inlined
{
	com_math_holdrand = com_math_holdrand * 214013 + 2531011;
	return static_cast<int>(static_cast<long long>(com_math_holdrand >> 17) * (max - min) >> 15) + min;
}
static float CScr_RandomFloat(float min, float max)  // com_math.cpp's flrand, inlined
{
	com_math_holdrand = com_math_holdrand * 214013 + 2531011;
	return static_cast<float>(static_cast<int>(com_math_holdrand >> 17)) * (max - min) * (1.0f / 32768.0f) + min;
}

// ---- entities' fields -----------------------------------------------------------------------------------------------

// 0048B1B0  cgame/cg_scr_main.cpp:246 (14012A010)
void CScr_ReadOnly(centity_t *, const cent_field_s *pField)
{
	CSCR_ERROR(va("centity field %s is read-only", pField->name));
}

// 0048B7C0  cgame/cg_scr_main.cpp:410 (14012A610)
void VehicleCScr_GetVehicleDefField(centity_t *cent, const cent_field_s *pField)
{
	if (!IsVehicleType(cent->nextState.eType))
		CSCR_ERROR(va(".%s can only be used on vehicles.", pField->name));
	Scr_GetGenericField(SCRIPTINSTANCE_CLIENT,
	                    reinterpret_cast<unsigned char *>(const_cast<VehicleDef *>(CG_Vehicle_GetVehicleDef(cent))),
	                    static_cast<fieldtype_t>(pField->type), pField->ofs, 0);
}

// 0048B880  cgame/cg_scr_main.cpp (14012A6A0)
void CScr_GetVehicleClass(centity_t *cent, const cent_field_s *)
{
	if (!IsVehicleType(cent->nextState.eType))
		CSCR_ERROR(".vehicleclass can only be used on vehicles.");
	Scr_AddString(SCRIPTINSTANCE_CLIENT, s_vehicleClassNames[CG_Vehicle_GetVehicleDef(cent)->type]);
}

// 00490AB0  cgame/cg_scr_main.cpp:5772 (140134BA0)
void CScr_GetIsDog(centity_t *cent, const cent_field_s *)
{
	if (!IsActorType(cent->nextState.eType))
	{
		CSCR_ERROR(".isdog called on ent that is not actor or corpse.");
		Scr_AddBool(SCRIPTINSTANCE_CLIENT, 0);
		return;
	}
	const int species = cent->nextState.lerp.u.actor.species;
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, species == SPECIES_DOG || species == SPECIES_ZOMBIE_DOG);
}

// 00490B60  cgame/cg_scr_main.cpp:5787 (140134C70)
void CScr_GetIsBigDog(centity_t *cent, const cent_field_s *)
{
	if (!IsActorType(cent->nextState.eType))
	{
		CSCR_ERROR(".isbigdog called on ent that is not actor or corpse.");
		Scr_AddBool(SCRIPTINSTANCE_CLIENT, 0);
		return;
	}
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, cent->nextState.lerp.u.actor.species == SPECIES_BIG_DOG);
}

// 0048B230  cgame/cg_scr_main.cpp:256 (14012A050)
void CScr_GetType(centity_t *cent, const cent_field_s *)
{
	switch (cent->nextState.eType)
	{
	case ET_GENERAL:
		Scr_AddString(SCRIPTINSTANCE_CLIENT, "general");
		break;
	case ET_PLAYER:
		Scr_AddString(SCRIPTINSTANCE_CLIENT, "player");
		break;
	case ET_PLAYER_CORPSE:
		Scr_AddString(SCRIPTINSTANCE_CLIENT, "player_corpse");
		break;
	case ET_MISSILE:
		Scr_AddString(SCRIPTINSTANCE_CLIENT, "missile");
		break;
	case ET_SCRIPTMOVER:
		Scr_AddString(SCRIPTINSTANCE_CLIENT, "scriptmover");
		break;
	case ET_TURRET:
		Scr_AddString(SCRIPTINSTANCE_CLIENT, "turret");
		break;
	case ET_HELICOPTER:
		Scr_AddString(SCRIPTINSTANCE_CLIENT, "helicopter");
		break;
	case ET_PLANE:
		Scr_AddString(SCRIPTINSTANCE_CLIENT, "plane");
		break;
	case ET_VEHICLE:
		Scr_AddString(SCRIPTINSTANCE_CLIENT, "vehicle");
		break;
	case ET_ACTOR:
		Scr_AddString(SCRIPTINSTANCE_CLIENT, "actor");
		break;
	case ET_ZBARRIER:
		Scr_AddString(SCRIPTINSTANCE_CLIENT, "zbarrier");
		break;
	default:
		Scr_AddString(SCRIPTINSTANCE_CLIENT, "NA");
		break;
	}
}

// 00490970  cgame/cg_scr_main.cpp:5728 (1401349F0)
void CScr_GetSpecies(centity_t *cent, const cent_field_s *)
{
	switch (cent->nextState.eType)
	{
	case ET_PLAYER:
	case ET_PLAYER_CORPSE:
		Scr_AddString(SCRIPTINSTANCE_CLIENT, "human");
		return;
	case ET_ACTOR:
	case ET_ACTOR_CORPSE:
		break;
	default:
		CSCR_ERROR(".species call on invalid ent type.");
		return;
	}
	switch (cent->nextState.lerp.u.actor.species)
	{
	case SPECIES_DOG:
		Scr_AddString(SCRIPTINSTANCE_CLIENT, "dog");
		break;
	case SPECIES_BIG_DOG:
		Scr_AddString(SCRIPTINSTANCE_CLIENT, "bigdog");
		break;
	case SPECIES_ZOMBIE:
		Scr_AddString(SCRIPTINSTANCE_CLIENT, "zombie");
		break;
	case SPECIES_ZOMBIE_DOG:
		Scr_AddString(SCRIPTINSTANCE_CLIENT, "zombie_dog");
		break;
	default:
		Scr_AddString(SCRIPTINSTANCE_CLIENT, "unknown");
		break;
	}
}

// ---- commands ---------------------------------------------------------------------------------------------------------

// 0048C3E0  cgame/cg_scr_main.cpp:1086 (14012B570)
void CScr_RandomIntRange()
{
	const int min = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	const int max = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1);
	if (max <= min)
		CSCR_ERROR("RandomIntRange range must be positive integer.\n");
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, CScr_RandomInt(min, max));
}

// 0048C440  cgame/cg_scr_main.cpp:1117 (14012B650)
void CScr_RandomFloatRange()
{
	const float min = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 0);
	const float max = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
	if (!(max >= min))
		CSCR_ERROR("Scr_RandomFloatRange range must be positive float.\n");
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, CScr_RandomFloat(min, max));
}

// 0048D100  cgame/cg_scr_main.cpp:1960 (14012CB70)
void CScr_AnimateUI()
{
	const LocalClientNum_t localClientNum = static_cast<LocalClientNum_t>(Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0));
	const char *menuName = Scr_GetString(SCRIPTINSTANCE_CLIENT, 1);
	const char *itemName = Scr_GetString(SCRIPTINSTANCE_CLIENT, 2);
	const char *newStateName = Scr_GetString(SCRIPTINSTANCE_CLIENT, 3);
	const int milliseconds = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 4);
	UiContext *ui = &store_uiRefresh_info.uiDC;
	UI_AnimateItemInternal(localClientNum, ui, Menus_FindByName(ui, menuName), itemName, newStateName, milliseconds, false);
	UiContext *cg = &cgDC[localClientNum];
	UI_AnimateItemInternal(localClientNum, cg, Menus_FindByName(cg, menuName), itemName, newStateName, milliseconds, false);
}

// The inlined ends of sound/snd_public_async.cpp's four commands on one playing sound
static void SetPlayback(SndCommandType type, int id, float value)  // name made up
{
	if (!g_snd_init)
		return;
	SndCommand *cmd = SND_GetNewCommand();
	if (!cmd)
		return;
	cmd->type = type;
	cmd->context.playback.playback_id = id;
	cmd->context.playback.value = value;
	SND_CommandPush(cmd);
}

// 0048EED0  cgame/cg_scr_main.cpp:4571 (140131AA0)
void CScr_SetSoundVolume()
{
	const float attenuation = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
	if (!IsFinite(attenuation))
	{
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, 0, "setsoundvolume cannot be NAN.");
		return;
	}
	SetPlayback(SND_COMMAND_SET_PLAYBACK_ATTENUATION, Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0), attenuation);
}

// 0048EF30  cgame/cg_scr_main.cpp:4585 (140131B50)
void CScr_SetSoundPitch()
{
	const float pitch = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
	if (!IsFinite(pitch))
	{
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, 0, "setsoundpitch cannot be NAN.");
		return;
	}
	SetPlayback(SND_COMMAND_SET_PLAYBACK_PITCH, Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0), pitch);
}

// 0048EF90  cgame/cg_scr_main.cpp:4599 (140131C00)
void CScr_SetSoundVolumeRate()
{
	const float rate = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
	if (!IsFinite(rate))
	{
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, 0, "setsoundvolumerate cannot be NAN.");
		return;
	}
	SetPlayback(SND_COMMAND_SET_PLAYBACK_ATTENUATION_RATE, Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0), rate);
}

// 0048EFF0  cgame/cg_scr_main.cpp:4613 (140131CB0)
void CScr_SetSoundPitchRate()
{
	const float rate = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
	if (!IsFinite(rate))
	{
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, 0, "setsoundpitchrate cannot be NAN.");
		return;
	}
	SetPlayback(SND_COMMAND_SET_PLAYBACK_PITCH_RATE, Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0), rate);
}

// 00491070  cgame/cg_scr_main.cpp:5958 (140135010)
void CScrCmd_GetMaxSpeed(scr_entref_t entref)
{
	const centity_t *cent = CScr_GetEntity(entref);
	if (!IsVehicleType(cent->nextState.eType))
		CSCR_ERROR("GetMaxSpeed not called on a vehicle.");
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, CG_Vehicle_GetVehicleDef(cent)->maxSpeed);
}

// 00490DF0  cgame/cg_scr_main.cpp:5900 (140134D30)
void CScrCmd_GetThrottle(scr_entref_t entref)
{
	const centity_t *cent = CScr_GetEntity(entref);
	if (!IsVehicleType(cent->nextState.eType))
		CSCR_ERROR("GetThrottle not called on a vehicle.");
	if (cent->nitrousVeh)
		Scr_AddFloat(SCRIPTINSTANCE_CLIENT, cent->nitrousVeh->m_throttle);
	else
		Scr_AddFloat(SCRIPTINSTANCE_CLIENT, cent->nextState.lerp.u.vehicle.throttle * (1.0f / 32767.0f));
}

// 00490F30  cgame/cg_scr_main.cpp:5928 (140134EA0): a vehicle without physics gives its throttle
void CScrCmd_GetBrake(scr_entref_t entref)
{
	const centity_t *cent = CScr_GetEntity(entref);
	if (!IsVehicleType(cent->nextState.eType))
		CSCR_ERROR("GetBrake not called on a vehicle.");
	if (cent->nitrousVeh)
		Scr_AddFloat(SCRIPTINSTANCE_CLIENT, cent->nitrousVeh->m_brake);
	else
		Scr_AddFloat(SCRIPTINSTANCE_CLIENT, cent->nextState.lerp.u.vehicle.throttle * (1.0f / 32767.0f));
}

// 00491150  cgame/cg_scr_main.cpp:5981 (140135170)
void CScrCmd_GetSteering(scr_entref_t entref)
{
	const centity_t *cent = CScr_GetEntity(entref);
	if (!IsVehicleType(cent->nextState.eType))
		CSCR_ERROR("GetSteerFactor not called on a vehicle.");
	if (!cent->nitrousVeh)
		CSCR_ERROR("GetSteerFactor not called on a PHYSICS vehicle.");
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, cent->nitrousVeh->m_steer_current_angle / cent->nitrousVeh->m_steer_max_angle);
}

// 004918F0  cgame/cg_scr_main.cpp:6160 (140135A90): nothing when no local client drives it
void CScrCmd_GetLocalClientDriver(scr_entref_t entref)
{
	const centity_t *cent = CScr_GetEntity(entref);
	if (!IsVehicleType(cent->nextState.eType))
		CSCR_ERROR("GetLocalClientDriver not called on a vehicle.");
	for (int i = 0; i < MAX_LOCAL_CLIENTS; ++i)
	{
		if (LocalClientIsActive(i) && cgArray->bgs.clientinfo[cgArray->clientNum].attachedVehEntNum == cent->nextState.number)
		{
			Scr_AddInt(SCRIPTINSTANCE_CLIENT, i);
			return;
		}
	}
}

// 00492510  cgame/cg_scr_main.cpp:6593 (140136C00): the throttle nearly all the way down below a wheel's own speed
void CScrCmd_IsVehiclePeelingOut(scr_entref_t entref)
{
	const centity_t *cent = CScr_GetEntity(entref);
	if (!IsWheeledVehicleType(cent->nextState.eType))
		CSCR_ERROR("IsPeelingOut not called on a wheeled vehicle.");
	const NitrousVehicle *vehicle = cent->nitrousVeh;
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, vehicle && vehicle->m_throttle > 0.9f &&
	                                       vehicle->m_parameter->m_peel_out_max_speed > vehicle->m_forward_vel);
}

// 004928D0  cgame/cg_scr_main.cpp:6738 (140136EF0): the text goes to a profiler the Store hasn't got
void CScr_PixBeginEvent()
{
	va("CSCRIPT: %s", Scr_GetString(SCRIPTINSTANCE_CLIENT, 0));
}

// 00493CF0  cgame/cg_scr_main.cpp:7544 (140138780)
void CScr_PrecacheRumble()
{
	const char *name = Scr_GetString(SCRIPTINSTANCE_CLIENT, 0);
	int i;
	for (i = 0; i < MAX_RUMBLES; ++i)
	{
		if (!I_stricmp(CL_GetConfigString(CS_RUMBLES + i), name))
			break;
	}
	if (i == MAX_RUMBLES)
	{
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, 0,
		               va("Rumble %s needs to be precached in server script, before it's refered to in client script.", name));
		return;
	}
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, i);
}

// 00494D90  cgame/cg_scr_main.cpp:8464 (140139A40)
void CScr_GameModeIsMode()
{
	if (Scr_GetNumParam(SCRIPTINSTANCE_CLIENT) != 1)
		CSCR_ERROR("GameModeIsMode: usage GameModeIsMode( <mode> )\n");
	const int mode = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	if (mode < 0 || mode >= 8)
		CSCR_ERROR(va("GameModeIsMode: Invalid argument %i. Not a valid gamemode\n", mode));
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, Com_GameMode_IsMode(static_cast<eGameModes>(mode)));
}

// 00496070  cgame/cg_scr_main.cpp:10421 (14013C0E0)
void CScrCmd_SetScale(scr_entref_t entref)
{
	centity_t *cent = CG_GetEntity(static_cast<LocalClientNum_t>(entref.client), entref.entnum);
	const float scale = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 0);
	if (cent->nextState.eType != ET_SCRIPTMOVER)
		CSCR_ERROR("Can only set scale on script movers");
	// CG_SetEntityScale (cgame/cg_pose.h), inlined: from 0 to 10, unchecked
	cent->nextState.lerp.u.scriptMover.scale = static_cast<short>(static_cast<int>(scale * 6553.5f + 0.5f));
}

// 00496B60  cgame/cg_scr_main.cpp:10831 (14013D1E0)
void CScr_GetLightColor(scr_entref_t entref)
{
	const centity_t *cent = CScr_GetEntity(entref);
	if (cent->nextState.eType != ET_LIGHT)
		CSCR_ERROR("Function can only be called on a 'light' entity.");
	const unsigned char *packed = cent->nextState.lerp.u.primaryLight.colorAndExp;
	vec3_t color;
	for (int i = 0; i < 3; ++i)
		color.v[i] = packed[i] * (1.0f / 255.0f);
	Scr_AddVector(SCRIPTINSTANCE_CLIENT, color);
}

// name made up: which local client's scripts see the entity as their player; the view's part of it goes to the script
static const cg_t *CScr_GetPlayerCamera(scr_entref_t entref, const char *error)
{
	const centity_t *cent = CScr_GetEntity(entref);
	if (cent->nextState.eType != ET_PLAYER)
	{
		CSCR_ERROR(error);
		return nullptr;
	}
	if (CG_GetLocalClientFromEntity(entref.entnum) == -1)
		return nullptr;
	for (int i = 0; i < MAX_LOCAL_CLIENTS; ++i)
	{
		if (LocalClientIsActive(i) && cgArray->clientNum == entref.entnum)
			return cgArray;
	}
	return nullptr;
}

// 00499750  cgame/cg_scr_main.cpp:11960 (14013FE80)
void CScrCmd_GetCamPos(scr_entref_t entref)
{
	if (const cg_t *cg = CScr_GetPlayerCamera(entref, "GetCamPos called on an entity that isn't a player..."))
		Scr_AddVector(SCRIPTINSTANCE_CLIENT, cg->refdef.vieworg);
}

// 00499880  cgame/cg_scr_main.cpp:12004 (140140000)
void CScrCmd_GetCamAngles(scr_entref_t entref)
{
	if (const cg_t *cg = CScr_GetPlayerCamera(entref, "GetCamAngles called on an entity that isn't a player..."))
		Scr_AddVector(SCRIPTINSTANCE_CLIENT, cg->refdefViewAngles);
}

// 0049B9A0  cgame/cg_scr_main.cpp:13671 (140142F50): the offsets it reads go nowhere, as in the server
void CScrCmd_LinkTo(scr_entref_t entref)
{
	vec3_t origin, angles;
	centity_t *cent = CG_GetEntity(static_cast<LocalClientNum_t>(entref.client), entref.entnum);
	const scr_entref_t parent = Scr_GetEntityRef(SCRIPTINSTANCE_CLIENT, 0);
	unsigned int tagName = 0;
	switch (Scr_GetNumParam(SCRIPTINSTANCE_CLIENT))
	{
	case 4:
		Scr_GetVector(SCRIPTINSTANCE_CLIENT, 3, angles);
		[[fallthrough]];
	case 3:
		Scr_GetVector(SCRIPTINSTANCE_CLIENT, 2, origin);
		[[fallthrough]];
	case 2:
		tagName = Scr_GetConstString(SCRIPTINSTANCE_CLIENT, 1);
		if (tagName == scr_const.tag_origin)
			tagName = 0;
	}
	if (entref.entnum < MAX_GENTITIES)
		CSCR_ERROR("LinkTo: Only works on fake entities\n");
	CG_UpdateFakeEntityLink(static_cast<LocalClientNum_t>(entref.client), cent, parent.entnum, static_cast<int>(tagName));
}

// 0049BAD0  cgame/cg_scr_main.cpp:13732 (140143050; CG_UpdateFakeEntityLink inlined for no parent)
void CScrCmd_Unlink(scr_entref_t entref)
{
	centity_t *cent = CG_GetEntity(static_cast<LocalClientNum_t>(entref.client), entref.entnum);
	if (entref.entnum < MAX_GENTITIES)
		CSCR_ERROR("Unlink: Only works on fake entities\n");
	if (cent->linkInfo)
	{
		MT_FreeIndex(static_cast<unsigned int>(reinterpret_cast<RefVector *>(cent->linkInfo) - store_memTreeNodes), 0x48);
		cent->linkInfo = nullptr;
	}
}

// 0049BB20  cgame/cg_scr_main.cpp:13769 (140143120)
void CScr_Map_Material(scr_entref_t entref)
{
	CScr_GetEntity(entref);
	cg_t *cg = cgArray;
	const int index = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	const char *name = Scr_GetString(SCRIPTINSTANCE_CLIENT, 1);
	if (index < 0 || index >= 64)
	{
		CSCR_ERROR("USAGE: ent map_material( <material index 0-63 >, <material name>)\n");
		return;
	}
	cg->genericMaterialMap[index] = Material_RegisterHandle(name, 0, true, -1);
}

// 0049BC30  cgame/cg_scr_main.cpp:13804 (140143230)
void CScr_Set_Filter_Pass_Material(scr_entref_t entref)
{
	CScr_GetEntity(entref);
	cg_t *cg = cgArray;
	const int filter = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	const int pass = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1);
	const int material = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 2);
	if (filter < 0 || filter >= 8 || pass < 0 || pass >= 4 || material < 0 || material >= 64)
	{
		CSCR_ERROR("USAGE: ent set_filter_pass_material( <filterindex 0-3>, <passindex 0-15>, <materialindex 0-63>, "
		           "<targetindex 0-4>, <sampler0index 0-4>, <sampler0index 0-4> )\n");
		return;
	}
	if (!cg->genericMaterialMap[material])
	{
		CSCR_ERROR("USAGE: ent set_filter_pass_material( <filterindex 0-3>, <passindex 0-15>, <materialindex 0-63>, "
		           "<targetindex 0-4>, <sampler0index 0-4>, <sampler0index 0-4> ) - no material at that index\n");
		return;
	}
	cg->genericFilterPassMaterial[filter][pass] = cg->genericMaterialMap[material];
	cg->genericFilterPassTarget[filter][pass] = 0;
	cg->genericFilterPassSampler0[filter][pass] = 0;
	cg->genericFilterPassSampler1[filter][pass] = 0;
}

// 0049BD90  cgame/cg_scr_main.cpp:13849 (140143370)
void CScr_Set_Filter_Pass_Enabled(scr_entref_t entref)
{
	CScr_GetEntity(entref);
	cg_t *cg = cgArray;
	const int filter = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	const int pass = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1);
	const int enabled = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 2);
	if (filter < 0 || filter >= 8 || pass < 0 || pass >= 4)
		CSCR_ERROR("USAGE: ent set_filter_pass_enabled( <filterindex 0-3>, <passindex 0-16>, <enabled true/false> )\n");
	else
		cg->genericFilterPassEnabled[filter][pass] = enabled != 0;
}

// 0049BEC0  cgame/cg_scr_main.cpp:13884 (140143470)
void CScr_Set_Filter_Pass_Quads(scr_entref_t entref)
{
	CScr_GetEntity(entref);
	cg_t *cg = cgArray;
	const int filter = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	const int pass = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1);
	const int quads = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 2);
	if (filter < 0 || filter >= 8 || pass < 0 || pass >= 4 || quads < 0 || quads > 400)
		CSCR_ERROR("USAGE: ent set_filter_pass_quads( <filterindex 0-3>, <passindex 0-15>, <passquads 0-400> )\n");
	else
		cg->genericFilterPassQuads[filter][pass] = quads;
}

// 0049BFF0  cgame/cg_scr_main.cpp:13921 (140143580)
void CScr_Set_Filter_Pass_Constant(scr_entref_t entref)
{
	CScr_GetEntity(entref);
	cg_t *cg = cgArray;
	const int filter = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	const int pass = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1);
	const int constant = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 2);
	const float value = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 3);
	if (filter < 0 || filter >= 8 || pass < 0 || pass >= 4 || constant < 0 || constant >= 16)
		CSCR_ERROR("USAGE: ent set_filter_pass_constant( <filterindex 0-3>, <passindex 0-16>, <constantindex 0-16>, "
		           "<value> )\n");
	else
		cg->genericFilterPassParam[filter][pass][constant] = value;
}

// 0049C150  cgame/cg_scr_main.cpp:13958 (1401436C0)
void CScr_Set_Filter_Bit_Flag(scr_entref_t entref)
{
	CScr_GetEntity(entref);
	cg_t *cg = cgArray;
	const int filter = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	const int bit = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1);
	const int set = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 2);
	if (filter < 0 || filter >= 8 || bit < 0 || bit >= 32)
		CSCR_ERROR("USAGE: ent set_filter_pass_constant( <filterindex 0-7>, <bitindex 0-31>, <setOrClear 0-1> )\n");
	else if (set)
		cg->genericFilterBitFlag[filter] |= 1 << bit;
	else
		cg->genericFilterBitFlag[filter] &= -2 << bit;  // and with it every lower bit: ~(1 << bit) was meant
}

// 0049C290  cgame/cg_scr_main.cpp:13998 (1401437E0)
void CScr_Set_Overlay_Material(scr_entref_t entref)
{
	CScr_GetEntity(entref);
	cg_t *cg = cgArray;
	const int overlay = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	const int material = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1);
	const int sortIndex = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 2);
	if (overlay < 0 || overlay >= 3 || material < 0 || material >= 64 || sortIndex < 0 || sortIndex >= 3)
	{
		CSCR_ERROR("USAGE: ent set_overlay_material( <overlayIndex 0-3>, <materialindex 0-63>, <sortindex 0-2> )\n");
		return;
	}
	if (!cg->genericMaterialMap[material])
	{
		CSCR_ERROR("USAGE: ent set_overlay_material( <overlayIndex 0-3>, <materialindex 0-63>, <sortindex 0-2> ) - no material "
		           "at that index\n");
		return;
	}
	cg->genericOverlayMaterial[overlay] = cg->genericMaterialMap[material];
	cg->genericOverlaySortIndex[overlay] = sortIndex;
}

// 0049C3E0  cgame/cg_scr_main.cpp:14041 (140143900)
void CScr_Set_Overlay_Constant(scr_entref_t entref)
{
	CScr_GetEntity(entref);
	cg_t *cg = cgArray;
	const int overlay = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	const int constant = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1);
	const float value = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 2);
	if (overlay < 0 || overlay >= 3 || constant < 0 || constant >= 16)
		CSCR_ERROR("USAGE: ent set_overlay_constant( <overlayindex 0-3>, <constantindex 0-16>, <value> )\n");
	else
		cg->genericOverlayParam[overlay][constant] = value;
}

// 0049C780  cgame/cg_scr_main.cpp:14136 (140143C00)
void CScr_Set_Overlay_Enabled(scr_entref_t entref)
{
	CScr_GetEntity(entref);
	cg_t *cg = cgArray;
	const int overlay = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	const int enabled = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1);
	if (overlay < 0 || overlay >= 3)
		CSCR_ERROR("USAGE: ent set_overlay_enabled( <overlayindex 0-3>, <enable true/false> )\n");
	else
		cg->genericOverlayEnabled[overlay] = enabled != 0;
}

// 0049CBF0  cgame/cg_scr_main.cpp:14287 (140144000)
void CScrCmd_GetLocalClientNumber(scr_entref_t entref)
{
	if (CG_GetLocalClientFromEntity(entref.entnum) == -1)
	{
		CSCR_ERROR("You can only call GetLocalClientNumber on players.");
		return;
	}
	for (int i = 0; i < MAX_LOCAL_CLIENTS; ++i)
	{
		if (LocalClientIsActive(i) && cgArray->clientNum == entref.entnum)
		{
			Scr_AddInt(SCRIPTINSTANCE_CLIENT, cgArray->localClientNum);
			return;
		}
	}
}

// 004A18C0  cgame/cg_scr_main.cpp:761 (14012AF10)
void CScr_SetFakeEntOrg()
{
	const LocalClientNum_t localClientNum = CScr_GetLocalClientNum(0);
	const int fakeEntNum = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1);
	vec3_t origin;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 2, origin);
	if (!CG_FakeEntInUse(localClientNum, fakeEntNum))
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, 1, "Fake ent is not in use!");
	cg_entitiesArray[localClientNum][MAX_GENTITIES + fakeEntNum].poseOrigin = origin;
}

// 00490180  cgame/cg_scr_main.cpp:5418 (140133CF0)
void CScr_IsAlive()
{
	const scr_entref_t entref = Scr_GetEntityRef(SCRIPTINSTANCE_CLIENT, 0);
	if (entref.classnum)
	{
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, 0, "IsAlive param isn't an entity.");
		return;
	}
	const centity_t *cent = CG_GetEntity(static_cast<LocalClientNum_t>(entref.client), entref.entnum);
	const short eType = cent->nextState.eType;
	const bool canDie = eType == ET_ACTOR || eType == ET_PLAYER || IsVehicleType(eType);
	if (!canDie)
		CSCR_ERROR("IsAlive called on the wrong kind of entity");
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, canDie && !(cent->nextState.lerp.eFlags & 0x40000));
}

// 00490910  cgame/cg_scr_main.cpp:5714 (1401348A0)
void CScr_MakeLocalizedString()
{
	char displayString[0x400];
	const char *message = Scr_GetString(SCRIPTINSTANCE_CLIENT, 0);
	const LocalClientNum_t localClientNum = Com_LocalClients_GetPrimary();
	// stringed/stringed_hooks.cpp's SEH_TranslateMessage, inlined. A text that doesn't fit is left out, and what is on the
	// stack goes to the script.
	const char *translated = SEH_LocalizeTextMessage(message, "CScript localized string", LOCMSG_SAFE);
	unsigned int length = static_cast<unsigned int>(strlen(translated));
	if (static_cast<int>(length + 1) <= 0x400)
	{
		memcpy(displayString, translated, length);
		displayString[length] = '\0';
		unsigned int searchPos = 0;
		while (SEH_ReplaceDirective(localClientNum, &searchPos, &length, displayString, sizeof(displayString)))
			;
	}
	Scr_AddString(SCRIPTINSTANCE_CLIENT, displayString);
}

// 0048CFC0  cgame/cg_scr_main.cpp:1779 (inlined)
static int Effect_Index(LocalClientNum_t, const char *name)
{
	for (int i = 0; i < MAX_EFFECT_NAMES; ++i)
	{
		if (!I_stricmp(CL_GetConfigString(CS_EFFECT_NAMES + i), name))
			return i;
	}
	return 0;
}

// 0048D030  cgame/cg_scr_main.cpp:1814 (14012C5A0)
void CScr_LoadedFX()
{
	const char *name = Scr_GetString(SCRIPTINSTANCE_CLIENT, 0);
	if (!I_strncmp(name, "fx/", 3))
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, 0, "effect name should start after the 'fx' folder.");
	const int index = Effect_Index(LOCAL_CLIENT_0, name);
	if (!index)
	{
		CSCR_ERROR(va("loadedfx could not find effect %s - ensure that effect is precached in the server script, and included in "
		              "appropriate CSVs.\n",
		              name));
	}
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, index);
}

// 0048D5B0  cgame/cg_scr_main.cpp:2243 (14012D1C0)
void CScr_SetSavedDvar()
{
	const char *dvarName = Scr_GetString(SCRIPTINSTANCE_CLIENT, 0);
	if (Scr_GetType(SCRIPTINSTANCE_CLIENT, 1) == VAR_ISTRING)
	{
		CSCR_ERROR("Cannot set saved dvar on client side with a string value");
		return;
	}
	const char *string = Scr_GetString(SCRIPTINSTANCE_CLIENT, 1);
	char outString[0x400];
	memset(outString, 0, sizeof(outString));
	for (int i = 0; i < 0x5000; ++i)  // the wrong limit: a text of 1024 characters or more runs over the stack
	{
		if (!string[i])
			break;
		outString[i] = string[i] == '"' ? '\'' : string[i];
	}
	if (!Dvar_IsValidName(dvarName))
	{
		CSCR_ERROR(va("Dvar %s has an invalid dvar name", dvarName));
		return;
	}
	const dvar_t *dvar = *dvarName ? Dvar_FindMalleableVar(dvarName) : nullptr;
	if (!dvar)
	{
		CSCR_ERROR(va("SetSavedDvar(): The dvar \"%s\" does not exist.", dvarName));
		return;
	}
	if (!(dvar->flags & DVAR_SAVED))
	{
		CSCR_ERROR("SetSavedDvar can only be called on dvars with the SAVED flag set");
		return;
	}
	// Dvar_SetFromStringByNameFromSource, inlined
	if (*dvarName)
	{
		if (dvar_t *found = Dvar_FindMalleableVar(dvarName))
		{
			Dvar_SetFromStringFromSource(found, outString, DVAR_SOURCE_SCRIPT);
			return;
		}
	}
	_Dvar_RegisterString(dvarName, outString, DVAR_EXTERNAL);
}

// 0048D910  cgame/cg_scr_main.cpp:2433 (14012D960)
void CScr_PlaySound()
{
	const LocalClientNum_t localClientNum = CScr_GetLocalClientNum(0);
	const char *name = Scr_GetString(SCRIPTINSTANCE_CLIENT, 1);
	vec3_t origin;
	const bool hasOrigin = Scr_GetNumParam(SCRIPTINSTANCE_CLIENT) > 2;
	if (hasOrigin)
		Scr_GetVector(SCRIPTINSTANCE_CLIENT, 2, origin);
	float volume = 1.0f;
	if (Scr_GetNumParam(SCRIPTINSTANCE_CLIENT) > 3)
	{
		const float value = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 3);
		if (!(value >= 1.0f))
			volume = value > 0.0f ? value : 0.0f;
	}
	float fadeTime = 0.0f;
	if (Scr_GetNumParam(SCRIPTINSTANCE_CLIENT) > 4)
	{
		fadeTime = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 4);
		if (!(fadeTime >= 0.0f) || fadeTime > 32.0f)
		{
			Scr_ParamError(SCRIPTINSTANCE_CLIENT, 4,
			               va("playsound: invalid fade value %f. it must be between 0 and 32 seconds.", fadeTime));
		}
		fadeTime *= 1000.0f;
	}
	const unsigned int id = SND_FindAliasId(name);
	Scr_AddInt(SCRIPTINSTANCE_CLIENT,
	           CG_PlaySoundWithHandle(localClientNum, ENTITYNUM_WORLD, hasOrigin ? &origin : nullptr,
	                                  static_cast<short>(static_cast<int>(fadeTime)), false, volume, id));
}

// 0048DC40  cgame/cg_scr_main.cpp:2598 (14012E090)
void CScr_PlayLoopSoundOnEntity(scr_entref_t entref)
{
	centity_t *cent = CScr_GetEntity(entref);
	const char *name = Scr_GetString(SCRIPTINSTANCE_CLIENT, 0);
	if (!IsFinite(cent->poseOrigin.x) || !IsFinite(cent->poseOrigin.y) || !IsFinite(cent->poseOrigin.z))
	{
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, 0, va("playloopsound: entity %d had NaN position %s", entref.entnum, name));
		return;
	}
	cent->nextState.loopSoundId = SND_FindAliasId(name);
	float fadeTime = 0.0f;
	if (Scr_GetNumParam(SCRIPTINSTANCE_CLIENT) == 2)
	{
		fadeTime = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
		if (!(fadeTime >= 0.0f) || fadeTime > 32.0f)
		{
			Scr_ParamError(SCRIPTINSTANCE_CLIENT, 1,
			               va("playloopsound: invalid fade value %f. it must be between 0 and 32 seconds.", fadeTime));
		}
		fadeTime *= 1000.0f;
	}
	cent->nextState.loopSoundFade = static_cast<short>(static_cast<int>(fadeTime));
	const unsigned int id = SND_FindAliasId(name);
	Scr_AddInt(SCRIPTINSTANCE_CLIENT,
	           CG_PlaySoundWithHandle(static_cast<LocalClientNum_t>(entref.client), entref.entnum, &cent->poseOrigin,
	                                  static_cast<int>(fadeTime), false, 1.0f, id));
}

// 0048E090  cgame/cg_scr_main.cpp:2730 (14012E7F0; SND_SetLoopState inlined)
void CScr_SetLoopState(scr_entref_t entref)
{
	CScr_GetEntity(entref);
	const unsigned int alias = SND_FindAliasId(Scr_GetString(SCRIPTINSTANCE_CLIENT, 0));
	const float attenuation = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
	const float pitch = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 2);
	float attenuationRate = -1.0f;
	float pitchRate = -1.0f;
	if (Scr_GetNumParam(SCRIPTINSTANCE_CLIENT) > 3)
	{
		attenuationRate = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 3);
		if (!IsFinite(attenuationRate))
		{
			Scr_ParamError(SCRIPTINSTANCE_CLIENT, 0, "attenuationRate cannot be NAN.");
			return;
		}
	}
	if (Scr_GetNumParam(SCRIPTINSTANCE_CLIENT) > 4)
	{
		pitchRate = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 4);
		if (!IsFinite(pitchRate))
		{
			Scr_ParamError(SCRIPTINSTANCE_CLIENT, 0, "pitchRate cannot be NAN.");
			return;
		}
	}
	const SndEntHandle ent = CG_SndEntHandle(static_cast<LocalClientNum_t>(entref.client), entref.entnum);
	if (!g_snd_init)
		return;
	SndCommand *cmd = SND_GetNewCommand();
	if (!cmd)
		return;
	cmd->type = SND_COMMAND_SET_LOOP_STATE;
	cmd->context.loop_state.ent = ent;
	cmd->context.loop_state.alias_name = alias;
	cmd->context.loop_state.attenuation = attenuation;
	cmd->context.loop_state.attenuation_rate = attenuationRate;
	cmd->context.loop_state.pitch = pitch;
	cmd->context.loop_state.pitch_rate = pitchRate;
	SND_CommandPush(cmd);
}

// 00491360  cgame/cg_scr_main.cpp:6035 (140135450)
void CScrCmd_IsDriving(scr_entref_t entref)
{
	CScr_GetEntity(entref);
	if (entref.entnum >= Dvar_GetInt(com_maxclients))
	{
		CSCR_ERROR("IsDriving not called on a player.");
		Scr_AddInt(SCRIPTINSTANCE_CLIENT, 0);
		return;
	}
	CScr_GetLocalClientNum(0);
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, cgArray->bgs.clientinfo[entref.entnum].attachedVehEntNum != ENTITYNUM_NONE);
}

// 00491750  cgame/cg_scr_main.cpp:6124 (1401358D0)
void CScrCmd_IsLocalClientDriver(scr_entref_t entref)
{
	const centity_t *cent = CScr_GetEntity(entref);
	if (!IsVehicleType(cent->nextState.eType))
		CSCR_ERROR("IsLocalClientDriver not called on a vehicle.");
	if (!cent->vehicle)
	{
		Scr_AddInt(SCRIPTINSTANCE_CLIENT, 0);
		return;
	}
	CScr_GetLocalClientNum(0);
	Scr_AddInt(SCRIPTINSTANCE_CLIENT,
	           cgArray->bgs.clientinfo[cgArray->predictedPlayerState.clientNum].attachedVehEntNum == cent->nextState.number);
}

// name made up: which wheel argument 0 names; the first one after the error
static int CScr_GetWheel()
{
	const unsigned int name = Scr_GetConstString(SCRIPTINSTANCE_CLIENT, 0);
	if (name == scr_const.front_left)
		return 0;
	if (name == scr_const.front_right)
		return 1;
	if (name == scr_const.back_left)
		return 2;
	if (name == scr_const.back_right)
		return 3;
	if (name == scr_const.middle_left)
		return 4;
	if (name == scr_const.middle_right)
		return 5;
	CSCR_ERROR("Bad wheel name. Valid wheel names are: [front_left, front_right, back_left, back_right, middle_left, "
	           "middle_right]\n");
	return 0;
}

// 00791050  universal/surfaceflags.cpp (inlined)
static const char *Com_SurfaceTypeToName(int surfaceType)
{
	if (surfaceType < 1 || surfaceType > 31)
		return "default";
	return store_surfaceNames[surfaceType - 1].name;
}

// 00491A70  cgame/cg_scr_main.cpp:6202 (140135C10)
void CScrCmd_GetWheelSurface(scr_entref_t entref)
{
	const centity_t *cent = CScr_GetEntity(entref);
	if (!IsVehicleType(cent->nextState.eType))
		CSCR_ERROR("GetWheelSurface not called on a vehicle.");
	const int wheel = CScr_GetWheel();
	if (cent->vehicle && cent->vehicle->wheelSurfType[wheel])
		Scr_AddString(SCRIPTINSTANCE_CLIENT, Com_SurfaceTypeToName(cent->vehicle->wheelSurfType[wheel]));
	else
		Scr_AddString(SCRIPTINSTANCE_CLIENT, "none");
}

// 00491C00  cgame/cg_scr_main.cpp:6245 (140135E40)
void CScrCmd_IsWheelSliding(scr_entref_t entref)
{
	const centity_t *cent = CScr_GetEntity(entref);
	if (!IsWheeledVehicleType(cent->nextState.eType))
		CSCR_ERROR("IsWheelSliding not called on a wheeled vehicle.");
	const int wheel = CScr_GetWheel();
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, cent->nitrousVeh && cent->nitrousVeh->m_wheel_state[wheel].m_state == WHEEL_SLIDING);
}

// 00491D70  cgame/cg_scr_main.cpp:6293 (140136060)
void CScrCmd_IsWheelColliding(scr_entref_t entref)
{
	const centity_t *cent = CScr_GetEntity(entref);
	if (!IsWheeledVehicleType(cent->nextState.eType))
		CSCR_ERROR("IsWheelColliding not called on a wheeled vehicle.");
	const int index = CScr_GetWheel();
	const rigid_body_constraint_wheel *wheel = cent->nitrousVeh ? cent->nitrousVeh->m_wheels[index] : nullptr;
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, wheel && (wheel->m_flags & 1));
}

// 00496120  cgame/cg_scr_main.cpp:10449 (14013C190): a model that isn't precached is left out without a word
void CScr_Attach(scr_entref_t entref)
{
	if (entref.classnum)
	{
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, 0, "Attach param isn't an entity.");
		return;
	}
	centity_t *cent = CG_GetEntity(static_cast<LocalClientNum_t>(entref.client), entref.entnum);
	const char *modelName = Scr_GetString(SCRIPTINSTANCE_CLIENT, 0);
	const unsigned int tagName = Scr_GetNumParam(SCRIPTINSTANCE_CLIENT) < 2 ? SL_FindLowercaseString("tag_origin")
	                                                                       : Scr_GetConstString(SCRIPTINSTANCE_CLIENT, 1);
	const int modelIndex = CG_GetModelIndex(modelName, LOCAL_CLIENT_0);
	if (modelIndex == -1)
		return;
	for (int i = 0; i < 2; ++i)
	{
		if (!cent->attachModelNames[i])
		{
			cent->attachModelNames[i] = static_cast<unsigned short>(modelIndex);
			cent->attachTagNames[i] = static_cast<unsigned short>(tagName);
			return;
		}
	}
	CSCR_ERROR(va("failed to attach model '%s' to tag '%s'", modelName, SL_ConvertToString(tagName)));
}

// 00498AA0  cgame/cg_scr_main.cpp:11571 (14013F1F0; CScriptMover_MoveGravity inlined)
void CScrCmd_MoveGravity(scr_entref_t entref)
{
	centity_t *cent = CScr_GetEntity(entref);
	const cg_t *cg = cgArray;
	vec3_t velocity;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 0, velocity);
	if (!IsFinite(velocity.x) || !IsFinite(velocity.y) || !IsFinite(velocity.z))
	{
		CSCR_ERROR(va("invalid velocity parameter in client movegravity command: %f %f %f", velocity.x, velocity.y, velocity.z));
	}
	vec3_t origin = cent->poseOrigin;
	const float totalTime = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
	trajectory_t *pos = &cent->nextState.lerp.pos;
	if (pos->trType)
	{
		// where BG_EvaluateTrajectory would only copy the base, the Store has it here
		if (pos->trType == 1 || pos->trType == 10 || pos->trType == 14)
			origin = pos->trBase;
		else
			BG_EvaluateTrajectory(pos, cg->bgs.time, origin);
	}
	pos->trTime = cgArray->time;
	pos->trDuration = static_cast<int>(totalTime * 10000.0f);
	pos->trBase = origin;
	pos->trDelta = velocity;
	pos->trType = TR_GRAVITY;
	BG_EvaluateTrajectory(pos, cg->bgs.time, origin);
}

// ---- animations -------------------------------------------------------------------------------------------------------

struct DObjTree  // name made up: a DObj's first field
{
	XAnimTree_s *tree;
};

// (140140420) name made up, inlined in the server: the entity's own animation tree, else its DObj's
XAnimTree_s *CScr_GetAnimTree(const centity_t *cent)
{
	if (cent->tree)
		return cent->tree;
	const DObj *obj = Com_GetClientDObj(cent->nextState.number, cent->poseLocalClientNum);
	if (!obj)
		CSCR_ERROR(va("Client entity has no model or animtree."));
	return reinterpret_cast<const DObjTree *>(obj)->tree;
}

// name made up: whether scripts of the client may play the animation: a leaf's parent, or the blend itself, says so
static bool IsClientAnim(const XAnim_s *anims, unsigned int animIndex)
{
	const XAnimEntry *entry = &anims->entries[animIndex];
	if (!entry->numAnims)
		entry = &anims->entries[entry->parent];
	return (entry->animParent.flags >> 5 & 1) != 0;
}

// 00499C20  cgame/cg_scr_main.cpp:12152 (1401405F0)
void CScr_ClearAnim(scr_entref_t entref)
{
	const centity_t *cent = CScr_GetEntity(entref);
	XAnimTree_s *tree = CScr_GetAnimTree(cent);
	if (!tree)
	{
		CSCR_ERROR("ClearAnim called on an entity that doesn't have an anim tree");
		return;
	}
	const unsigned int animIndex = Scr_GetAnim(SCRIPTINSTANCE_CLIENT, 0, tree).index;
	const float blendTime = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
	if (cent->nextState.number < MAX_GENTITIES && !IsClientAnim(tree->anims, animIndex))
		CSCR_ERROR("ClearAnim: Attempting to clear a non-client animation on an entity from the server.");
	if (const unsigned int infoIndex = XAnimGetInfoIndex(tree, animIndex))
		XAnimClearTreeGoalWeightsInternal(tree, infoIndex, blendTime, 1, -1);
}

// 00499D80  cgame/cg_scr_main.cpp:12188 (140140790)
void CScr_ClearAnimLimited(scr_entref_t entref)
{
	const centity_t *cent = CScr_GetEntity(entref);
	XAnimTree_s *tree = CScr_GetAnimTree(cent);
	if (!tree)
	{
		CSCR_ERROR("ClearAnimLimited called on an entity that doesn't have an anim tree");
		return;
	}
	const unsigned int animIndex = Scr_GetAnim(SCRIPTINSTANCE_CLIENT, 0, tree).index;
	const float blendTime = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
	if (cent->nextState.number < MAX_GENTITIES && !IsClientAnim(tree->anims, animIndex))
		CSCR_ERROR("ClearAnimLimited: Attempting to clear a non-client animation on an entity from the server.");
	if (const unsigned int infoIndex = XAnimGetInfoIndex(tree, animIndex))
		XAnimClearGoalWeightInternal(tree, infoIndex, blendTime, 0, -1);
}

// 0049ACF0  cgame/cg_scr_main.cpp:13050 (140141AA0)
void CScr_AnimGetChildAt(scr_entref_t entref)
{
	const centity_t *cent = CScr_GetEntity(entref);
	XAnimTree_s *tree = CScr_GetAnimTree(cent);
	if (!tree)
		CSCR_ERROR("SetAnim*: Entity does not have an animtree.");
	scr_anim_s anim = Scr_GetAnim(SCRIPTINSTANCE_CLIENT, 0, tree);
	const short eType = cent->nextState.eType;
	if (eType == ET_PLAYER || eType == ET_PLAYER_CORPSE || IsActorType(eType))
		CSCR_ERROR("SetAnim*: Can not be called on a player or an actor.");
	const int child = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1);
	const XAnimEntry *entry = &tree->anims->entries[anim.index];
	if (child < 0 || child >= entry->numAnims)
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, child, "must be a valid child index");  // blames argument `child`, not 1
	anim.index = static_cast<unsigned short>(entry->animParent.children + child);
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, 0);  // Scr_AddAnim, inlined
	gScrVmPub[SCRIPTINSTANCE_CLIENT].top->type = VAR_ANIMATION;
	gScrVmPub[SCRIPTINSTANCE_CLIENT].top->u.intValue = anim.index | anim.tree << 16;
}

// name made up: XAnimHasTime (xanim/xanim.cpp), inlined: a leaf, or a blend that is synchronized
static bool AnimHasTime(const XAnimEntry *entry)
{
	return !entry->numAnims || (entry->animParent.flags & 3);
}

// 0049AFD0  cgame/cg_scr_main.cpp:13134 (140141E00)
void CScr_GetAnimTime(scr_entref_t entref)
{
	XAnimTree_s *tree = CScr_GetAnimTree(CScr_GetEntity(entref));
	const unsigned int animIndex = Scr_GetAnim(SCRIPTINSTANCE_CLIENT, 0, tree).index;
	if (!AnimHasTime(&tree->anims->entries[animIndex]))
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, 0, "blended nonsynchronized animation has no concept of time");
	// XAnimGetTime, inlined
	const unsigned int infoIndex = XAnimGetInfoIndex(tree, animIndex);
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, infoIndex ? g_xAnimInfo[infoIndex].state.currentAnimTime : 0.0f);
}

// 0049B240  cgame/cg_scr_main.cpp:13206 (140142150)
void CScr_SetAnimTime(scr_entref_t entref)
{
	XAnimTree_s *tree = CScr_GetAnimTree(CScr_GetEntity(entref));
	if (!tree)
		return;
	const unsigned int animIndex = Scr_GetAnim(SCRIPTINSTANCE_CLIENT, 0, tree).index;
	float time = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
	if (!(time >= 0.0f))
	{
		time = 0.0f;
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, 1, "must be > 0");
	}
	else if (time > 1.0f)
	{
		time = 1.0f;
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, 1, "must be < 1");
	}
	const XAnimEntry *entry = &tree->anims->entries[animIndex];
	if (!AnimHasTime(entry))
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, 0, "not a timed animation");
	if (time == 1.0f && (entry->numAnims ? (entry->animParent.flags & 1) != 0 : entry->parts->bLoop))  // XAnimIsLooped, inlined
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, 1, "cannot set time 1 on looping animation");
	XAnimSetTime(tree, animIndex, time, -1);
}

extern cent_field_s cent_customdynentfields[];  // name made up: CScr_AddFieldsForDynEntity's table
void Scr_SetClassMap(scriptInstance_t inst, unsigned int classnum);
void Scr_AddClassField(scriptInstance_t inst, unsigned int classnum, const char *name, unsigned int offset);
void Scr_AddFields(scriptInstance_t inst, const char *path, const char *extension);
void CScr_AddFieldsForEntity();

enum
{
	CLASS_NUM_COUNT = 6,
	CLASS_NUM_DYNENT = 4,  // descriptive
};

// 004A1590  cgame/cg_scr_main.cpp:16697 (1401493B0; CScr_AddFieldsForDynEntity inlined)
void CScr_PostLoadScripts()
{
	for (unsigned int classnum = 0; classnum < CLASS_NUM_COUNT; ++classnum)
		Scr_SetClassMap(SCRIPTINSTANCE_CLIENT, classnum);
	CScr_AddFieldsForEntity();
	for (const cent_field_s *f = cent_customdynentfields; f->name; ++f)
		Scr_AddClassField(SCRIPTINSTANCE_CLIENT, CLASS_NUM_DYNENT, f->name, static_cast<unsigned short>(f - cent_customdynentfields));
	Scr_AddFields(SCRIPTINSTANCE_CLIENT, "radiant", "txt");
}
#endif
