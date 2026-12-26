// game/g_vehicle_script_cmd.cpp, Store build: vehicles' script commands. Each comment gives the server's address and
// the Store MP's.
#define T6_SOURCE "game/g_vehicle_script_cmd.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_stringlist.h"
#include "game/g_vehicle_path_store.h"
#include "game/g_vehicle_store.h"
#include "physics/phys_objects_store.h"
#include "universal/surfaceflags_store.h"

#include <math.h>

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

enum meansOfDeath_t : int;
meansOfDeath_t G_MeansOfDeathFromScriptParam(int index);
void G_DObjGetWorldBoneIndexMatrix(const gentity_t *ent, int boneIndex, vec3_t *const tagMat);
void vectoangles(const vec3_t &vec, vec3_t &angles);
void AnglesSubtract(const vec3_t &a, const vec3_t &b, vec3_t &out);

// 00664660  game/g_vehicle_script_cmd.cpp's check and VEH_GetVehicle in one (1403271A0)
gentity_t *CMD_VEH_GetVehicle(scr_entref_t entref)
{
	if (entref.classnum)
	{
		Scr_ObjectError(SCRIPTINSTANCE_SERVER, "not an entity");
		return nullptr;
	}
	gentity_t *ent = &g_entities[entref.entnum];
	if (ent->classname != scr_const.script_vehicle)
		SCR_ERROR(va("entity %i is not a script_vehicle\n", entref.entnum));
	if (!ent->vehicle)
		SCR_ERROR(va("entity %i doesn't have a script_vehicle\n", entref.entnum));
	return ent;
}

// vehicle/nitrous_vehicle.cpp's NitrousVehicle::get_max_speed (inlined), the boost's share included
static float GetMaxSpeed(const NitrousVehicle *nitrous)
{
	float speed = nitrous->m_parameter->m_speed_max;
	if (nitrous->m_flags & NITROUS_BOOSTING)
		speed *= nitrous->m_vehicle_def->boostSpeedIncrease;
	return speed;
}

// 00645EC0  game/g_vehicle.cpp:364 (inlined)
static Weapon VEH_GetSeatWeapon(const gentity_t *ent, int seat)
{
	if (seat == 0)
		return ent->s.weapon;
	const VehicleDef *info = BG_GetVehicleDef(ent->vehicle->defIndex);
	if (seat - 1 < info->numberOfGunners)
		return G_GetWeaponForName(info->gunnerWeapon[seat - 1]);
	Weapon none;
	none.weaponData = 0;
	return none;
}

// 00664720  game/g_vehicle_script_cmd.cpp:441 (140327280)
int VEH_GetSeatFiringOriginAngles(gentity_t *const ent, int seat, vec3_t &origin, vec3_t &angles)
{
	if (isWeaponNone(VEH_GetSeatWeapon(ent, seat)))
		return 0;
	const vehicle_t *vehicle = ent->vehicle;
	int bone;
	if (seat == 0)
		bone = vehicle->flashTags[vehicle->turret.fireBarrel];
	else if (vehicle->gunnerTurrets[seat - 1].fireBarrel == 0)
		bone = vehicle->gunnerTags[seat - 1].flash;
	else
		bone = vehicle->gunnerTags[seat - 1].flash2;
	if (bone < 0)
		return 0;
	vec3_t matrix[4];  // forward, left, up, then where it is
	G_DObjGetWorldBoneIndexMatrix(ent, bone, matrix);
	vec3_t forward = matrix[0];
	vectoangles(forward, angles);
	origin = matrix[3];
	return 1;
}

// 00664D50  game/g_vehicle_script_cmd.cpp:720 (1403279D0)
void GScr_PrecacheVehicle()
{
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	if (!level.initializing)
		SCR_ERROR("precacheVehicle must be called before any wait statements in the level script\n");
	int index = VEH_GetDefFromName(name);
	if (index < 0)
		SCR_ERROR(va("Cannot find vehicle info for [%s]\n", name));
	G_GetWeaponForName(BG_GetVehicleDef(index)->turretWeapon);
}

// 006653C0  game/g_vehicle_script_cmd.cpp:1009 (140328110)
void CMD_VEH_StartPath(scr_entref_t entref)
{
	vehicle_t *vehicle = CMD_VEH_GetVehicle(entref)->vehicle;
	const VehicleDef *info = BG_GetVehicleDef(vehicle->defIndex);
	if (vehicle->pathPos.nodeIdx < 0)
		SCR_ERROR("Can't start path on a vehicle that hasn't been attached");
	if (info->isNitrous && !vehicle->nitrousVehicle)
		SCR_ERROR("Can't start physics vehicles on path until the physics is setup");
	if (vehicle->nitrousVehicle)
		vehicle->nitrousVehicle->start_path(0);
	vehicle->flags |= VEH_ON_PATH;
	if (vehicle->pathTransitionTime != 0.0f)
	{
		vehicle->pathTransitionOffset.x = vehicle->phys.origin.x - vehicle->pathPos.origin.x;
		vehicle->pathTransitionOffset.y = vehicle->phys.origin.y - vehicle->pathPos.origin.y;
		vehicle->pathTransitionOffset.z = vehicle->phys.origin.z - vehicle->pathPos.origin.z;
		AnglesSubtract(vehicle->phys.angles, vehicle->pathPos.angles, vehicle->pathTransitionAngleOffset);
	}
}

// 00665BF0  game/g_vehicle_script_cmd.cpp:1339 (140328B50)
void CMD_VEH_SetDrivePathPhysicsScale(scr_entref_t entref)
{
	vehicle_t *vehicle = CMD_VEH_GetVehicle(entref)->vehicle;
	const VehicleDef *info = BG_GetVehicleDef(vehicle->defIndex);
	float scale = 3.0f;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) == 1)
		scale = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	if (info->isNitrous && !vehicle->nitrousVehicle)
		SCR_ERROR("Can't SetDrivePathPhysicsScale until the physics is setup");
	if (!vehicle->nitrousVehicle)
		SCR_ERROR("SetDrivePathPhysicsScale can only be called on physics vehicles");
	if (vehicle->nitrousVehicle)
		vehicle->nitrousVehicle->m_drivepath_scale = scale;
}

// 00665D20  game/g_vehicle_script_cmd.cpp:1387 (140328CE0): speed, acceleration and deceleration, half the
// acceleration when it isn't given
void CMD_VEH_Script_SetSpeed(gentity_t *ent)
{
	vehicle_t *vehicle = ent->vehicle;
	vehicle->manualMode = 1;
	vehicle->manualSpeed = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0) * MPH_TO_INCHES_PER_SECOND;
	if (vehicle->nitrousVehicle)
		vehicle->nitrousVehicle->m_script_goal_speed = vehicle->manualSpeed;
	if (!(vehicle->manualSpeed >= 0.0f) && !vehicle->pathPos.path_type)
	{
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "Cannot set negative speed on vehicle");
		vehicle->manualSpeed = 0.0f;
	}
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 1)
		vehicle->manualAccel = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1) * MPH_TO_INCHES_PER_SECOND;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 2)
		vehicle->manualDecel = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 2) * MPH_TO_INCHES_PER_SECOND;
	else
		vehicle->manualDecel = vehicle->manualAccel * 0.5f;
	if (!(vehicle->manualAccel > 0.0f) || !(vehicle->manualDecel > 0.0f))
	{
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 1, "Acceleration/deceleration must be > 0");
		vehicle->manualAccel = MPH_TO_INCHES_PER_SECOND;
		vehicle->manualDecel = MPH_TO_INCHES_PER_SECOND;
	}
}

// 00666520  game/g_vehicle_script_cmd.cpp:1731 (140329430)
void CMD_VEH_ResumeSpeed(scr_entref_t entref)
{
	vehicle_t *vehicle = CMD_VEH_GetVehicle(entref)->vehicle;
	vehicle->manualMode = 2;
	vehicle->manualAccel = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0) * MPH_TO_INCHES_PER_SECOND;
	if (vehicle->nitrousVehicle)
	{
		vehicle->nitrousVehicle->m_script_goal_speed = GetMaxSpeed(vehicle->nitrousVehicle);
		vehicle->nitrousVehicle->m_speed_scale = 1.0f;
	}
	if (!(vehicle->manualAccel > 0.0f))
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "Cannot set negative or zero acceleration on vehicle");
}

// 006665D0  game/g_vehicle_script_cmd.cpp:1765 (140329500)
void CMD_VEH_SetYawSpeed(scr_entref_t entref)
{
	vehicle_t *vehicle = CMD_VEH_GetVehicle(entref)->vehicle;
	vehicle->phys.maxAngleVel.y = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	vehicle->phys.yawAccel = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1);
	vehicle->phys.yawDecel = vehicle->phys.yawAccel;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 2)
		vehicle->phys.yawDecel = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 2);
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 3)
	{
		vehicle->yawOverShoot = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 3);
		if (!(vehicle->yawOverShoot >= 0.0f) || vehicle->yawOverShoot > 1.0f)
			Scr_ParamError(SCRIPTINSTANCE_SERVER, 3, "Overshoot must be in 0 to 1 range");
	}
	if (vehicle->phys.maxAngleVel.y < 0.0f)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "Cannot set negative yaw speed on vehicle");
	if (vehicle->phys.yawAccel < 0.0f)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 1, "Cannot set negative yaw acceleration on vehicle");
}

// 006666E0  game/g_vehicle_script_cmd.cpp:1805 (140329620)
void CMD_VEH_SetMaxPitchRoll(scr_entref_t entref)
{
	vehicle_t *vehicle = CMD_VEH_GetVehicle(entref)->vehicle;
	const VehicleDef *info = BG_GetVehicleDef(vehicle->defIndex);
	if (info->type != VEHICLE_HELICOPTER && info->type != VEHICLE_PLANE)
		SCR_ERROR("Max Pitch Roll only valid for helicopters and planes.");
	vehicle->phys.maxPitchAngle = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	vehicle->phys.maxRollAngle = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1);
	if (vehicle->phys.maxPitchAngle < 0.0f)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "Cannot set negative max pitch");
	if (vehicle->phys.maxRollAngle < 0.0f)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 1, "Cannot set negative max roll");
}

// 00666B30  game/g_vehicle_script_cmd.cpp:2039 (1403299F0): away from a point
void CMD_VEH_JoltBody(scr_entref_t entref)
{
	gentity_t *ent = CMD_VEH_GetVehicle(entref);
	int numParam = Scr_GetNumParam(SCRIPTINSTANCE_SERVER);
	vec3_t joltPos;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 0, joltPos);
	float intensity = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1);
	float speedFrac = 0.0f;
	float decel = 0.0f;
	if (numParam > 2)
	{
		speedFrac = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 2);
		if (!(speedFrac >= 0.0f) || speedFrac > 1.0f)
			Scr_ParamError(SCRIPTINSTANCE_SERVER, 2, "Speed fraction must be between [0,1]");
		decel = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 3) * MPH_TO_INCHES_PER_SECOND;
		if (!(decel >= 0.0f))
			Scr_ParamError(SCRIPTINSTANCE_SERVER, 3, "Deceleration can't be negative");
	}
	vec3_t dir = {{ent->currentOrigin.x - joltPos.x, ent->currentOrigin.y - joltPos.y,
	               ent->currentOrigin.z - joltPos.z}};
	float length = sqrtf(dir.y * dir.y + dir.x * dir.x + dir.z * dir.z);
	if (length <= 0.0f)
		length = 1.0f;
	float scale = 1.0f / length;
	dir.x *= scale;
	dir.y *= scale;
	dir.z *= scale;
	VEH_JoltBody(ent, dir, intensity, speedFrac, decel);
}

// 00666CF0  game/g_vehicle_script_cmd.cpp:2085 (140329BB0)
void CMD_VEH_FreeVehicle(scr_entref_t entref)
{
	gentity_t *ent = CMD_VEH_GetVehicle(entref);
	if (ent->s.animState & VEH_USED)
		SCR_ERROR(va("Can't free vehicle that a player is using"));
	G_FreeVehicle(ent);
	ent->s.eType = ET_VEHICLE_CORPSE;
	Scr_SetString(&ent->classname, scr_const.script_vehicle_corpse);
	ent->flags |= 0x40000;
	Scr_Notify(ent, scr_const.death, 0);
}

// 00667080  game/g_vehicle_script_cmd.cpp:2241 (14032A040)
void CMD_VEH_UseVehicle(scr_entref_t entref)
{
	gentity_t *ent = CMD_VEH_GetVehicle(entref);
	gentity_t *player = Scr_GetEntity(0);
	int seat = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	if (!player->client)
		return;
	if (player->client->ps.eFlags & EF_VEHICLE_DRIVER)
		VEH_UnlinkPlayer(player, 0, "CMD_VEH_UseVehicle");
	VEH_LinkPlayer(ent, player, seat, false);
}

// 006672E0  game/g_vehicle_script_cmd.cpp:2299 (14032A2C0)
void CMD_VEH_ResetViewClamp(scr_entref_t entref)
{
	gentity_t *ent = CMD_VEH_GetVehicle(entref);
	const VehicleDef *info = BG_GetVehicleDef(ent->vehicle->defIndex);
	gentity_t *player = Scr_GetEntity(0);
	if (!player->client)
		return;
	int seat = VEH_GetSeatPlayerOccupies(ent, player);
	if (seat < 0)
		SCR_ERROR("ResetViewClamp: Player not on vehicle.");
	VEH_SetLinkAngleClamps(info, player, seat, player->client->ps.viewangles);
}

// 00668410  game/g_vehicle_script_cmd.cpp:3290 (14032B9D0)
void CMD_VEH_SetGunnerTargetVec(scr_entref_t entref)
{
	vehicle_t *vehicle = CMD_VEH_GetVehicle(entref)->vehicle;
	int gunner = 0;
	vec3_t origin;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 0, origin);
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 1)
	{
		gunner = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
		if (gunner > 3 || gunner < 0)
			SCR_ERROR("Invalid gunner index set in SetGunnerTargetVec");
	}
	vehicle_gunner_target_t *target = &vehicle->gunnerTargets[gunner];
	target->targetOrigin = origin;
	target->targetOffset = vec3_t{{0.0f, 0.0f, 0.0f}};
	target->valid = 1;
	target->targetEnt = MAX_GENTITIES - 1;
}

// 00668590  game/g_vehicle_script_cmd.cpp:3351 (14032BB10): without an offset it aims at the eyes or the middle. For a
// player it takes 5 off the vehicle's own target offset, not the gunner's (as on the server)
void CMD_VEH_SetGunnerTargetEnt(scr_entref_t entref)
{
	vehicle_t *vehicle = CMD_VEH_GetVehicle(entref)->vehicle;
	int gunner = 0;
	gentity_t *ent = Scr_GetEntity(0);
	vec3_t offset;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 1)
	{
		Scr_GetVector(SCRIPTINSTANCE_SERVER, 1, offset);
	}
	else
	{
		float height = 0.0f;
		vec3_t shootAtPos;
		if (ent && ent->sentient)
		{
			Sentient_GetEyePosition(ent->sentient, shootAtPos);
			height = shootAtPos.z - ent->currentOrigin.z;
			if (ent->client)
				vehicle->targetOffset.z -= 5.0f;
		}
		else if (ent)
		{
			G_EntityCentroid(ent, shootAtPos);
			height = shootAtPos.z - ent->currentOrigin.z;
		}
		offset = vec3_t{{0.0f, 0.0f, height}};
	}
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 2)
	{
		gunner = Scr_GetInt(SCRIPTINSTANCE_SERVER, 2);
		if (gunner > 3 || gunner < 0)
			SCR_ERROR("Invalid gunner index set in SetGunnerTargetEnt");
	}
	vehicle_gunner_target_t *target = &vehicle->gunnerTargets[gunner];
	target->valid = 1;
	target->targetEnt = ent ? ent->s.number : MAX_GENTITIES - 1;
	target->targetOffset = offset;
	target->targetOrigin = vec3_t{{0.0f, 0.0f, 0.0f}};
}

// 006688B0  game/g_vehicle_script_cmd.cpp:3472 (14032BE10)
void CMD_VEH_GetGunnerTargetEnt(scr_entref_t entref)
{
	vehicle_t *vehicle = CMD_VEH_GetVehicle(entref)->vehicle;
	int gunner = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	if (gunner > 3 || gunner < 0)
		SCR_ERROR("Invalid gunner index set in GetGunnerTargetEnt");
	int target = vehicle->gunnerTargets[gunner].targetEnt;
	if (target != MAX_GENTITIES - 1 && g_entities[target].r.inuse)
		Scr_AddEntity(&g_entities[target]);
	else
		Scr_AddUndefined(SCRIPTINSTANCE_SERVER);
}

// universal/com_math.cpp's AngleSubtract (inlined): a - b, from -180 to 180. floorf as the Store inlines it: a value no
// int holds stays
static float AngleSubtractStore(float a, float b)
{
	float turns = (a - b) * (1.0f / 360.0f);
	float nearest = turns + 0.5f;
	int whole = _mm_cvttss_si32(_mm_set_ss(nearest));
	if (whole != static_cast<int>(0x80000000) && static_cast<float>(whole) != nearest)
		nearest = static_cast<float>(whole - (_mm_movemask_ps(_mm_set1_ps(nearest)) & 1));
	return (turns - nearest) * 360.0f;
}

// 00668950  game/g_vehicle_script_cmd.cpp:3507 (14032BF10): from how the gun rests
void CMD_VEH_GetGunnerAnimPitch(scr_entref_t entref)
{
	gentity_t *ent = CMD_VEH_GetVehicle(entref);
	const VehicleDef *info = BG_GetVehicleDef(ent->vehicle->defIndex);
	int gunner = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	if (gunner > 3 || gunner < 0)
		SCR_ERROR("Invalid gunner index set in GetGunnerAnimPitch");
	float pitch = static_cast<float>(ent->s.lerp.u.vehicle.gunnerAngles[gunner].pitch) * 0.0054933317f;
	Scr_AddFloat(SCRIPTINSTANCE_SERVER, AngleSubtractStore(pitch, info->gunnerRestAngles[gunner].x));
}

// 00668A60  game/g_vehicle_script_cmd.cpp:3537 (14032C040)
void CMD_VEH_GetGunnerAnimYaw(scr_entref_t entref)
{
	gentity_t *ent = CMD_VEH_GetVehicle(entref);
	const VehicleDef *info = BG_GetVehicleDef(ent->vehicle->defIndex);
	int gunner = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	if (gunner > 3 || gunner < 0)
		SCR_ERROR("Invalid gunner index set in GetGunnerAnimYaw");
	float yaw = static_cast<float>(ent->s.lerp.u.vehicle.gunnerAngles[gunner].yaw) * 0.0054933317f;
	Scr_AddFloat(SCRIPTINSTANCE_SERVER, AngleSubtractStore(yaw, info->gunnerRestAngles[gunner].y));
}

// 00668B70  game/g_vehicle_script_cmd.cpp:3567 (14032C170)
void CMD_VEH_SetLookAtEnt(scr_entref_t entref)
{
	gentity_t *ent = CMD_VEH_GetVehicle(entref);
	vehicle_t *vehicle = ent->vehicle;
	if (ent->s.animState & VEH_USED && !(vehicle->flags & VEH_ON_PATH))
		SCR_ERROR(va("Can't set target on player's vehicle"));
	if (static_cast<float>(ent->health) <= 0.0f)
		SCR_ERROR(va("Vehicle must have health to control"));
	gentity_t *target = Scr_GetEntity(0);
	if (!target)
		SCR_ERROR(va("Invalid entity"));
	vehicle->lookAtEnt.setEnt(target);
}

// 00669EB0  game/g_vehicle_script_cmd.cpp:4154 (14032DA00)
void CMD_VEH_FireGunnerWeapon(scr_entref_t entref)
{
	gentity_t *ent = CMD_VEH_GetVehicle(entref);
	gentity_t *attacker = nullptr;
	int gunner = 0;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER))
		gunner = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 1)
		attacker = Scr_GetEntity(1);
	if (gunner > 3 || gunner < 0)
		SCR_ERROR("Invalid gunner index set in FireGunnerWeapon");
	if (gentity_t *projectile = VEH_FireGunnerWeapon(ent, gunner, attacker))
		Scr_AddEntity(projectile);
}

// 00669FA0  game/g_vehicle_script_cmd.cpp:4206 (14032DB20)
void CMD_VEH_IsTurretReady(scr_entref_t entref)
{
	gentity_t *ent = CMD_VEH_GetVehicle(entref);
	vehicle_t *vehicle = ent->vehicle;
	if (!(ent->s.animState & VEH_USED))
		SCR_ERROR(va("Must be called on a player controlled vehicle"));
	Scr_AddInt(SCRIPTINSTANCE_SERVER, vehicle->turret.fireTime <= 0);
}

// 0066A020  game/g_vehicle_script_cmd.cpp:4232 (14032DC00): 0 gives a physics vehicle its own speed back
void CMD_VEH_SetMaxSpeed(scr_entref_t entref)
{
	vehicle_t *vehicle = CMD_VEH_GetVehicle(entref)->vehicle;
	float speed = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	vehicle->maxSpeedOverride = speed * MPH_TO_INCHES_PER_SECOND;
	if (!vehicle->nitrousVehicle)
		return;
	if (Com_SessionMode_IsMode(SESSIONMODE_ONLINE))
		SCR_ERROR("Can not use SetVehMaxSpeed in online games for physics vehicles.");
	if (speed > 0.0f)
		vehicle->nitrousVehicle->m_speed_scale = vehicle->maxSpeedOverride / GetMaxSpeed(vehicle->nitrousVehicle);
	else
		vehicle->nitrousVehicle->m_speed_scale = 1.0f;
}

// 0066A260  game/g_vehicle_script_cmd.cpp:4362 (14032DF20): keeps players out of a seat, or lets them in again
void CMD_VEH_SetSeatOccupied(scr_entref_t entref)
{
	gentity_t *ent = CMD_VEH_GetVehicle(entref);
	int seat = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	int occupied = 1;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 1)
		occupied = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	int *rider = nullptr;
	if (ent->vehicle)
		rider = &ent->vehicle->riders[seat];
	else
		Scr_ObjectError(SCRIPTINSTANCE_SERVER, "VEH_GetSeat(): Entity not a vehicle");
	if (!rider)
		SCR_ERROR("Invalid seat specified for vehicle in SetSeatOccupied.");
	if (occupied)
	{
		if (*rider != SEAT_FREE)
			SCR_ERROR("SetSeatOccupied already has an occupant so you can't call set occupied.");
		*rider = SEAT_SET_OCCUPIED;
	}
	else if (*rider == SEAT_SET_OCCUPIED)
	{
		*rider = SEAT_FREE;
	}
	else
	{
		SCR_ERROR("SetSeatOccupied is either occupied by a player or not set occupied by the script.");
	}
}

// 0066AD80  game/g_vehicle_script_cmd.cpp:4821 (14032EF00)
void CMD_VEH_IsVehicleImmuneToDamage(scr_entref_t entref)
{
	gentity_t *ent = CMD_VEH_GetVehicle(entref);
	int damageFlags = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	int mod = G_MeansOfDeathFromScriptParam(1);
	Weapon weapon = G_GetWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 2));
	Scr_AddBool(SCRIPTINSTANCE_SERVER, VEH_IsImmune(ent, mod, damageFlags, weapon));
}

// game/Avoid.cpp: what moves out of the way of what
struct Avoid
{
	vec3_t pos;
	float radius;
	float maxSpeed;
	float timeHorizon;
	vec2_t vel;
	vec2_t prefVel;
	int priority;
	int entnum;
	int flags;
};
static_assert(sizeof(Avoid) == 0x34, "Avoid");
extern Avoid g_avoids[96];
extern int g_avoidCount;
enum { AVOID_HANDLE_NONE = 'a' };  // name made up: one past the last of the 96
unsigned char Avoid_Allocate(int entnum, vec3_t origin, float radius, float timeHorizon, float maxSpeed, bool stubborn);

// (inlined) nullptr for a handle that isn't in use
static Avoid *Avoid_Get(int handle)
{
	return g_avoids[handle].entnum == MAX_GENTITIES - 1 ? nullptr : &g_avoids[handle];
}

// 0066AE70  game/g_vehicle_script_cmd.cpp:4894 (14032F060): on or off, then its radius and its priority
void CMD_VEH_SetVehicleAvoidance(scr_entref_t entref)
{
	gentity_t *ent = CMD_VEH_GetVehicle(entref);
	if (Scr_GetInt(SCRIPTINSTANCE_SERVER, 0))
	{
		const VehicleDef *info = BG_GetVehicleDef(ent->vehicle->defIndex);
		ent->vehicle->flags |= VEH_AVOIDANCE;
		if (ent->avoidHandle == AVOID_HANDLE_NONE)
		{
			float radius = VEH_GetRadius(&ent->vehicle->phys);
			if (!(radius > 15.0f))
				radius = 15.0f;
			ent->avoidHandle = Avoid_Allocate(ent->s.number, ent->currentOrigin, radius, 2.0f, info->maxSpeed, true);
		}
	}
	else
	{
		ent->vehicle->flags &= ~VEH_AVOIDANCE;
		if (ent->avoidHandle != AVOID_HANDLE_NONE)
		{
			--g_avoidCount;
			g_avoids[ent->avoidHandle].entnum = MAX_GENTITIES - 1;
			ent->avoidHandle = AVOID_HANDLE_NONE;
		}
	}
	const scrVmPub_t &vm = gScrVmPub[SCRIPTINSTANCE_SERVER];
	if (vm.outparamcount > 1 && (vm.top - 1)->type != VAR_UNDEFINED)
	{
		float radius = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1);
		if (ent->avoidHandle != AVOID_HANDLE_NONE)
		{
			if (Avoid *avoid = Avoid_Get(ent->avoidHandle))
				avoid->radius = radius;
		}
	}
	if (vm.outparamcount > 2)
	{
		int priority = Scr_GetInt(SCRIPTINSTANCE_SERVER, 2);
		if (ent->avoidHandle != AVOID_HANDLE_NONE)
		{
			if (Avoid *avoid = Avoid_Get(ent->avoidHandle))
				avoid->priority = priority;
		}
	}
}
// 00664E50  game/g_vehicle_script_cmd.cpp:776 (140327BB0): whether the vehicle's type takes no harm from this
bool VEH_IsImmune(gentity_t *ent, int mod, int damageFlags, Weapon weapon)
{
	const VehicleDef *info = BG_GetVehicleDef(ent->vehicle->defIndex);
	const bool armorPiercing = damageFlags & 2;
	switch (mod)
	{
	case 0:     // MOD_UNKNOWN
	case 0xF:   // MOD_EXPLOSIVE
	case 0x14:  // MOD_GAS
		return false;
	case 1:     // MOD_PISTOL_BULLET
	case 2:     // MOD_RIFLE_BULLET
		return !info->bulletDamage && !(armorPiercing && info->armorPiercingDamage);
	case 3:     // MOD_GRENADE
	case 4:     // MOD_GRENADE_SPLASH
		if (bg_weaponVariantDefs[weapon.weaponIdx]->weapDef->projExplosion == 6)  // WEAPPROJEXP_HEAVY
			return !info->heavyExplosiveDamage;
		return !(armorPiercing && info->armorPiercingDamage) && !info->grenadeDamage;
	case 5:     // MOD_PROJECTILE
	case 0x10:  // MOD_IMPACT
		return !(armorPiercing && info->armorPiercingDamage) && !info->projectileDamage;
	case 6:     // MOD_PROJECTILE_SPLASH
		return !info->projectileSplashDamage;
	case 10:    // MOD_CRUSH
		return info->cameraMode != 4;
	case 0x11:  // MOD_BURNED
		return !info->remoteControl;
	default:
		return true;
	}
}

// 00666D90  game/g_vehicle_script_cmd.cpp:2117 (140329C60): the surface a wheel is on. An error that comes back finds the
// first wheel, or goes on with the one asked for.
void CMD_VEH_GetWheelSurface(scr_entref_t entref)
{
	vehicle_t *vehicle = CMD_VEH_GetVehicle(entref)->vehicle;
	const VehicleDef *info = BG_GetVehicleDef(vehicle->defIndex);
	unsigned int name = Scr_GetConstString(SCRIPTINSTANCE_SERVER, 0);
	if (static_cast<unsigned short>(info->type) > 2)
		SCR_ERROR(va("Vehicle type [%s] has no wheels\n", info->name));
	unsigned int wheel = 0;
	if (name == scr_const.front_left)
		wheel = 0;
	else if (name == scr_const.front_right)
		wheel = 1;
	else if (name == scr_const.back_left)
		wheel = 2;
	else if (name == scr_const.back_right)
		wheel = 3;
	else if (name == scr_const.middle_left)
		wheel = 4;
	else if (name == scr_const.middle_right)
		wheel = 5;
	else
	{
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "Valid wheel names are: [front_left, front_right, back_left, back_right, "
		                                         "middle_left, middle_right]\n");
	}
	if (info->type == 0 && wheel > 3)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "Vehicle has no middle wheels\n");
	int surfaceType = vehicle->phys.wheelSurfType[wheel];
	if (surfaceType)
		Scr_AddString(SCRIPTINSTANCE_SERVER, Com_SurfaceTypeToName(surfaceType));
	else
	{
		// clientscript/cscr_vm.cpp's Scr_AddString, inlined at this one
		VariableValue *top = IncInParam(SCRIPTINSTANCE_SERVER);
		top->type = VAR_STRING;
		gScrVmPub[SCRIPTINSTANCE_SERVER].top->u.stringValue = SL_GetStringOfSize("none", 0, sizeof("none"));
	}
}

// 006654D0  game/g_vehicle_script_cmd.cpp:1051 (140328220)
void CMD_VEH_DrivePath(scr_entref_t entref)
{
	gentity_t *ent = CMD_VEH_GetVehicle(entref);
	vehicle_t *vehicle = ent->vehicle;
	const VehicleDef *info = BG_GetVehicleDef(vehicle->defIndex);
	int allowFreeDrive = 0;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER))
		G_VehSetUpPathPos(&vehicle->pathPos, GScr_GetVehicleNodeIndex(0));
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 1)
		allowFreeDrive = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	vehicle->pathPos.flags |= 4;
	vehicle->stopAtGoal = 0;
	vehicle->stopping = 0;
	vehicle->moveState = 1;  // VEH_MOVESTATE_MOVE
	if (info->isNitrous && !vehicle->nitrousVehicle)
		SCR_ERROR("Can't start physics vehicles on path until the physics is setup");
	if (vehicle->pathPos.nodeIdx < 0)
		SCR_ERROR("Invalid start node to DrivePath");
	if (info->type != VEHICLE_PLANE && info->type != VEHICLE_HELICOPTER && info->type != VEHICLE_BOAT &&
	    !vehicle->nitrousVehicle)
	{
		SCR_ERROR("DrivePath can only be called on helicopters and physics vehicles");
	}
	if (NitrousVehicle *nitrous = vehicle->nitrousVehicle)
	{
		// NitrousVehicle::start_path(1) and end_path, inlined
		Phys_EnterPhysicsCriticalSection();
		if (!allowFreeDrive)
		{
			nitrous->m_flags &= ~(4 | NITROUS_ON_PATH_RAIL);
			nitrous->m_flags |= NITROUS_ON_PATH | 0x2000;
		}
		else
		{
			nitrous->m_flags &= ~(4 | NITROUS_ON_PATH_RAIL | NITROUS_ON_PATH);
			if (nitrous->m_vpc)
			{
				phys_sys::destroy(nitrous->m_vpc->m_urb);  // path_constraint_destroy
				nitrous->m_vpc = nullptr;
			}
		}
		Phys_LeavePhysicsCriticalSection();
	}
	if (vehicle->nitrousVehicle && vehicle->nitrousVehicle->m_script_brake > 0.0f)
		SCR_ERROR("The script brake is set on vehicle that is tyring to drive a path.");
	vehicle->flags |= VEH_ON_PATH | 4;
	if (vehicle->pathPos.path_type == PT_SPLINE)
	{
		vehicle->pathPos.origin = ent->currentOrigin;
		vehicle->pathPos.angles = ent->currentAngles;
		Scr_AddObject(SCRIPTINSTANCE_SERVER, Scr_GetEntityId(SCRIPTINSTANCE_SERVER, vehicle->pathPos.startNodeIdx,
		                                                     CLASS_NUM_VEHICLENODE, Com_LocalClients_GetPrimary()));
		Scr_Notify(ent, scr_const.reached_node, 1);
	}
}
#endif
