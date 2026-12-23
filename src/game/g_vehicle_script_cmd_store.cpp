// game/g_vehicle_script_cmd.cpp, Store build: vehicles' script commands. Each comment gives the server's address and
// the Store MP's.
#define T6_SOURCE "game/g_vehicle_script_cmd.cpp"
#ifdef T6_STORE
#include "game/g_script.h"

int VEH_GetSeatFiringOriginAngles(gentity_t *const ent, int seat, vec3_t &origin, vec3_t &angles);

// name made up: an XModel, as far as this reads it
struct XModelName
{
	const char *name;
};

// 006651E0 (140327E80)
void CMD_VEH_GetModel(scr_entref_t entref)
{
	gentity_t *ent = CMD_VEH_GetVehicle(entref);
	if (ent && ent->vehicle && ent->vehicle->nitrousVehicle && ent->vehicle->nitrousVehicle->m_xmodel)
	{
		Scr_AddString(SCRIPTINSTANCE_SERVER,
		              reinterpret_cast<XModelName *>(ent->vehicle->nitrousVehicle->m_xmodel)->name);
	}
	else
	{
		SCR_ERROR("Incorrect usage of GetModelName()");
	}
}

// 006661E0 (140329150)
void CMD_VEH_SetBrake(scr_entref_t entref)
{
	vehicle_t *vehicle = CMD_VEH_GetVehicle(entref)->vehicle;
	float brake = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	if (!vehicle->nitrousVehicle)
	{
		SCR_ERROR("SetBrake can only be called on nitrous physics vehicles");
		return;
	}
	if (brake != 0.0f)
		vehicle->flags |= 0x800;
	else
		vehicle->flags &= ~0x800;
	vehicle->nitrousVehicle->m_script_brake = brake;
}

// 00666290 (1403291D0)
void CMD_VEH_GetBrake(scr_entref_t entref)
{
	NitrousVehicle *nitrous = CMD_VEH_GetVehicle(entref)->vehicle->nitrousVehicle;
	if (nitrous)
		Scr_AddFloat(SCRIPTINSTANCE_SERVER, nitrous->m_brake);
	else
		SCR_ERROR("GetBrake can only be called on nitrous physics vehicles");
}

// 00666300 (140329270)
void CMD_VEH_GetHandBrake(scr_entref_t entref)
{
	NitrousVehicle *nitrous = CMD_VEH_GetVehicle(entref)->vehicle->nitrousVehicle;
	if (nitrous)
		Scr_AddFloat(SCRIPTINSTANCE_SERVER, nitrous->m_hand_brake);
	else
		SCR_ERROR("GetHandBrake can only be called on nitrous physics vehicles");
}

// 00666370 (140329310)
void CMD_VEH_GetScriptBrake(scr_entref_t entref)
{
	NitrousVehicle *nitrous = CMD_VEH_GetVehicle(entref)->vehicle->nitrousVehicle;
	if (nitrous)
		Scr_AddFloat(SCRIPTINSTANCE_SERVER, nitrous->m_script_brake);
	else
		SCR_ERROR("GetScriptBrake can only be called on nitrous physics vehicles");
}

// 00667390 (14032A3C0)
void CMD_VEH_SetVehicleLookatText(scr_entref_t entref)
{
	vehicle_t *vehicle = CMD_VEH_GetVehicle(entref)->vehicle;
	Scr_SetString(&vehicle->lookAtText0, Scr_GetConstString(SCRIPTINSTANCE_SERVER, 0));
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 1)
		Scr_SetString(&vehicle->lookAtText1, Scr_GetConstIString(SCRIPTINSTANCE_SERVER, 1));
}

// 00667410 (14032A420)
void CMD_VEH_NearGoalNotifyDist(scr_entref_t entref)
{
	vehicle_t *vehicle = CMD_VEH_GetVehicle(entref)->vehicle;
	vehicle->nearGoalNotifyDist = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	if (vehicle->nearGoalNotifyDist <= 30.0f && vehicle->nitrousVehicle)
	{
		vehicle->nearGoalNotifyDist = 35.0f;
		SCR_ERROR(va("SetNearGoalNotifyDist set too small. May not get notify. Must be at least %g", 30.0));
	}
}

// (14032E130)
void CMD_VEH_GetSeatFiringOrigin(scr_entref_t entref)
{
	gentity_t *ent = CMD_VEH_GetVehicle(entref);
	int seat = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	vec3_t origin;
	vec3_t angles;
	if (VEH_GetSeatFiringOriginAngles(ent, seat, origin, angles))
		Scr_AddVector(SCRIPTINSTANCE_SERVER, origin);
	else
		SCR_ERROR(va("Can't get firing origin for a seat that has no weapon or no flash tag (seat %i).", seat));
}

// (14032E1B0)
void CMD_VEH_GetSeatFiringAngles(scr_entref_t entref)
{
	gentity_t *ent = CMD_VEH_GetVehicle(entref);
	int seat = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	vec3_t origin;
	vec3_t angles;
	if (VEH_GetSeatFiringOriginAngles(ent, seat, origin, angles))
		Scr_AddVector(SCRIPTINSTANCE_SERVER, angles);
	else
		SCR_ERROR(va("Can't get firing angles for a seat that has no weapon or no flash tag (seat %i).", seat));
}

// 00668510 (14032BAA0)
void CMD_VEH_GetGunnerTargetVec(scr_entref_t entref)
{
	vehicle_t *vehicle = CMD_VEH_GetVehicle(entref)->vehicle;
	int gunner = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	if (gunner > 3 || gunner < 0)
		SCR_ERROR("Invalid gunner index set in GetGunnerTargetVec");
	Scr_AddVector(SCRIPTINSTANCE_SERVER, vehicle->gunnerTargets[gunner].targetOrigin);
}

// 00668750 (14032BCF0)
void CMD_VEH_ClearGunnerTarget(scr_entref_t entref)
{
	vehicle_t *vehicle = CMD_VEH_GetVehicle(entref)->vehicle;
	int gunner = 0;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER))
	{
		gunner = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
		if (gunner > 3 || gunner < 0)
			SCR_ERROR("Invalid gunner index set in ClearGunnerTarget");
	}
	vehicle_gunner_target_t *target = &vehicle->gunnerTargets[gunner];
	target->valid = 0;
	target->targetEnt = MAX_GENTITIES - 1;
	target->targetOffset = vec3_t{{0.0f, 0.0f, 0.0f}};
	target->targetOrigin = vec3_t{{0.0f, 0.0f, 0.0f}};
}

// 00668810 (14032BD90)
void CMD_VEH_SetGunnerTurretOnTargetRange(scr_entref_t entref)
{
	vehicle_t *vehicle = CMD_VEH_GetVehicle(entref)->vehicle;
	float range = 0.0f;
	int gunner = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 1)
		range = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1);
	if (gunner > 3 || gunner < 0)
		SCR_ERROR("Invalid gunner index set in SetGunnerTurretOnTargetRange");
	vehicle->gunnerTurrets[gunner].onTargetRange = range;
}

// game/g_vehicle.cpp (14031CCC0): the team of the first player aboard
team_t VEH_GetOccupantsTeam(gentity_t *ent)
{
	if (!ent->vehicle)
		return team_t(0);
	for (int seat = 0; seat < 11; ++seat)
	{
		int rider = ent->vehicle->riders[seat];
		if (rider != ENTITYNUM_WORLD && rider != ENTITYNUM_WORLD + 1 && g_entities[rider].client)
			return static_cast<team_t>(g_entities[rider].client->team);
	}
	return team_t(0);
}
#endif
