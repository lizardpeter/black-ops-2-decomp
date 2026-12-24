// cgame/cg_scr_main.cpp, Store build: the client scripts' commands and entity fields. Each comment gives the server's
// address and line and the Store MP's address.
//
// An error a command raises doesn't leave it when the script VM lets it return (Scr_ErrorInternal), so what follows one is
// the original's too, however odd it reads.
#define T6_SOURCE "cgame/cg_scr_main.cpp"
#ifdef T6_STORE
#include "cgame/cg_script_store.h"
#include "clientscript/cscr_internal_store.h"

#include "game/g_scr_main_store.h"
#include "sound/snd_public_async_store.h"
#include "ui/ui.h"
#include "ui/ui_shared.h"


enum fieldtype_t : int;
void Scr_GetGenericField(scriptInstance_t inst, unsigned char *b, fieldtype_t type, int ofs, unsigned int num);
extern const char *s_vehicleClassNames[];  // bgame/bg_misctables.cpp
extern "C" uiInfo_s store_uiRefresh_info;  // the one uiInfo_s (UI_GetInfo, inline here)
extern UiContext cgDC[1];
void CG_UpdateFakeEntityLink(LocalClientNum_t localClientNum, centity_t *cent, int parentEntNum, int tagName);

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
	if (max < min)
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
static void SetPlayback(int type, int id, float value)  // name made up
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
#endif
