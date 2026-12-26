// game/g_vehicle.cpp, Store build: vehicles' types, their seats and who sits in them. Each comment gives the server's
// address and the Store MP's.
#define T6_SOURCE "game/g_vehicle.cpp"
#ifdef T6_STORE
#include "game/g_vehicle_store.h"
#include "game/enthandle_store.h"
#include "game_mp/g_spawn_mp_store.h"
#include "physics/phys_objects_store.h"
#include "universal/com_math.h"

#include <math.h>

VehicleDef *VehicleDef_Register(const char *name);
void VehicleDef_PostLoadFixUp(VehicleDef *def);
extern const dvar_t *vehicle_switch_seat_delay;
extern const dvar_t *vehLocationalVehicleSeatEntry;
void G_DObjGetWorldBoneIndexPos(const gentity_t *ent, int boneIndex, vec3_t &pos);
void SetClientViewAngle(gentity_t *ent, const vec3_t &angle);
void G_UpdateViewAngleClamp(gclient_t *client, const vec3_t &worldAnglesCenter);
void VEH_PlayerExit(gentity_t *ent, gentity_t *player, int unlinkReasonFlag, bool remoteControlled);

// 00645E30  game/g_vehicle.cpp:341 (inlined): the driver's seat, then the gunners' (without the one whose gun the driver has), then from the
// fifth on the passengers'
static bool VEH_IsSeatPresent(const VehicleDef *info, int seat)
{
	if (seat < 1)
		return info->isDrivable || info->remoteControl;
	if (seat < info->numberOfGunners + 1)
		return seat != info->driverControlledGunPos + 1;
	return seat > 4 && seat < info->numberOfSeats - info->isDrivable - info->numberOfGunners + 5;
}

// 006526C0  game/g_vehicle.cpp:520 (14030B5B0)
int G_LoadVehicle(const char *name)
{
	int index = bg_numVehicleDefs;
	if (!level.initializing)
		return -1;
	bg_vehicleDefs[index] = VehicleDef_Register(name);
	VehicleDef_PostLoadFixUp(bg_vehicleDefs[index]);
	for (int i = 0; i < 4; ++i)
	{
		Weapon weapon = G_GetWeaponForName(bg_vehicleDefs[index]->gunnerWeapon[i]);
		bg_vehicleDefs[index]->gunnerWeaponIndex[i] = weapon.weaponIdx;
	}
	SV_SetConfigstring(CS_VEHICLES + bg_numVehicleDefs, name);
	++bg_numVehicleDefs;
	return index;
}

// universal/q_shared.cpp's I_stricmp, inlined at one of the two places VEH_GetDefFromName uses it
static bool SameName(const char *s0, const char *s1)
{
	if (!s1)
		return false;
	int c0;
	do
	{
		c0 = static_cast<unsigned char>(*s0++);
		int c1 = static_cast<unsigned char>(*s1++);
		if (c0 != c1)
		{
			if (c0 >= 'A' && c0 <= 'Z')
				c0 += 'a' - 'A';
			if (c1 >= 'A' && c1 <= 'Z')
				c1 += 'a' - 'A';
			if (c0 != c1)
				return false;
		}
	} while (c0);
	return true;
}

// 006527F0  game/g_vehicle.cpp:557 (14030B690): a type's number, loaded if it isn't yet; for one that can't be loaded the
// default vehicle's
int VEH_GetDefFromName(const char *name)
{
	if (!name || !*name)
		return -1;
	int count = bg_numVehicleDefs;
	for (int i = 0; i < count; ++i)
	{
		if (!I_stricmp(name, bg_vehicleDefs[i]->name))
			return i;
	}
	int index = G_LoadVehicle(name);
	if (index >= 0)
		return index;
	for (int i = 0; i < bg_numVehicleDefs; ++i)
	{
		if (SameName("defaultvehicle_mp", bg_vehicleDefs[i]->name))
			return i;
	}
	index = G_LoadVehicle("defaultvehicle_mp");
	if (index >= 0)
		return index;
	Com_Error(ERR_DROP, "\x15" "Cannot find vehicle info for 'defaultvehicle'. This is a default vehicle info that you "
	                    "should have.\n");
	return -1;
}

// 00646760  game/g_vehicle.cpp:1214 (14030C910): what a hit does to a vehicle without physics of its own
void VEH_JoltBody(gentity_t *ent, const vec3_t &dir, float intensity, float speedFrac, float decel)
{
	vehicle_t *vehicle = ent->vehicle;
	const VehicleDef *info = BG_GetVehicleDef(vehicle->defIndex);
	if (info->isNitrous || !info->joltVehicle)
		return;
	vec3_t axis[3];
	AnglesToAxis(vehicle->phys.angles, axis);
	vehicle->joltDir.x = axis[0].x * dir.x + axis[0].y * dir.y + axis[0].z * dir.z;
	vehicle->joltDir.y = -(axis[1].x * dir.x + axis[1].y * dir.y + axis[1].z * dir.z);
	vehicle->joltTime = info->joltTime + vehicle->joltTime;
	if (vehicle->joltTime > info->joltMaxTime)
		vehicle->joltTime = info->joltMaxTime;
	vehicle->joltWave = 0.0f;
	float length = sqrtf(vehicle->joltDir.x * vehicle->joltDir.x + vehicle->joltDir.y * vehicle->joltDir.y);
	if (length <= 0.0f)
		length = 1.0f;
	float scale = 1.0f / length;
	vehicle->joltDir.x *= scale;
	vehicle->joltDir.y *= scale;
	vehicle->joltDir.x *= intensity * info->maxBodyPitch;
	vehicle->joltDir.y *= intensity * info->maxBodyRoll;
	vehicle->joltSpeed = speedFrac * vehicle->speed;
	vehicle->joltDecel = decel;
}

// 0064FA50  game/g_vehicle.cpp:7285 (14031B9C0). Negative entries separate groups of seats.
// At the end of the group the order wraps to its first entry.
int VEH_GetNextSeat(const VehicleDef *info, int currentSeat)
{
	const int *order = info->seatSwitchOrder;
	for (int i = 0; i < MAX_SEATS; ++i)
	{
		if (order[i] != currentSeat)
			continue;
		if (i + 1 < MAX_SEATS && order[i + 1] >= 0)
			return order[i + 1];
		while (i > 0 && order[i - 1] >= 0)
			--i;
		return order[i];
	}
	return -1;
}

// 00650330  game/g_vehicle.cpp:7995 (14031CD30)
bool VEH_IsSeatOccupied(gentity_t *ent, int seatIndex)
{
	vehicle_t *vehicle = ent->vehicle;
	if (!vehicle)
		return false;
	// B0433: the seat presence test assumes a valid index, treating a negative index as the driver.
	if (!VEH_IsSeatPresent(BG_GetVehicleDef(vehicle->defIndex), seatIndex))
		Com_Error(ERR_DROP, "\x15VEH_IsSeatOccupied() called on invalid seat position\n");
	return vehicle->riders[seatIndex] != SEAT_FREE;
}

extern const dvar_t *vehLocationalVehicleSeatEntry;
void G_DObjGetWorldBoneIndexPos(const gentity_t *ent, int boneIndex, vec3_t &pos);

// 00650440  game/g_vehicle.cpp:8047 (14031CEC0). Store inlines the only value of scriptUse, false.
int VEH_GetSeatToEnter(gentity_t *ent, gentity_t *player, bool, int *entryPoint)
{
	if (!(player->currentOrigin.z <= ent->currentOrigin.z + ent->maxs.z) || !ent->vehicle)
		return -1;
	const vehicle_t *vehicle = ent->vehicle;
	const VehicleDef *info = BG_GetVehicleDef(vehicle->defIndex);
	const bool locational = Dvar_GetBool(vehLocationalVehicleSeatEntry);
	int seat = -1;
	if (!locational)
	{
		for (seat = 0; seat < MAX_SEATS; ++seat)
			if (VEH_IsSeatPresent(info, seat) && !VEH_IsSeatOccupied(ent, seat))
				break;
		if (seat == MAX_SEATS)
			return -1;
	}

	bool found = false;
	float bestDist = 40000.0f;
	for (int i = 0; i < 5; ++i)
	{
		if (vehicle->entryPoints[i] < 0)
			continue;
		vec3_t pos;
		G_DObjGetWorldBoneIndexPos(ent, vehicle->entryPoints[i], pos);
		float dx = player->currentOrigin.x - pos.x, dy = player->currentOrigin.y - pos.y;
		float dist = dy * dy + dx * dx;
		float radius = info->entryPointRadius[i];
		if (dist >= bestDist || dist >= radius * radius)  // B0434: unordered passes both range tests
			continue;
		// B0434: without locational entry the last point in range wins, even when a closer one exists.
		if (locational)
		{
			if (!VEH_IsSeatPresent(info, i) || VEH_IsSeatOccupied(ent, i))
				continue;
			bestDist = dist;
			seat = i;
		}
		if (entryPoint)
			*entryPoint = i;
		found = true;
	}
	return found ? seat : -1;
}

// 00650A60  game/g_vehicle.cpp:8331 (14031D570). The larger horizontal extent, ignoring height.
float VEH_GetRadius(vehicle_physic_t *phys)
{
	float minX = fabsf(phys->mins.x), maxX = fabsf(phys->maxs.x);
	float minY = fabsf(phys->mins.y), maxY = fabsf(phys->maxs.y);
	float x = maxX - minX >= 0.0f ? maxX : minX;
	float y = maxY - minY >= 0.0f ? maxY : minY;
	return x - y >= 0.0f ? x : y;
}

// (14031CCC0): the team of the first player aboard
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

// 00650390  game/g_vehicle.cpp:8016 (14031CE00): -1 for a player who isn't aboard
int VEH_GetSeatPlayerOccupies(gentity_t *ent, gentity_t *player)
{
	vehicle_t *vehicle = ent->vehicle;
	if (!vehicle)
		return -1;
	const VehicleDef *info = BG_GetVehicleDef(vehicle->defIndex);
	for (int seat = 0; seat < MAX_SEATS; ++seat)
	{
		if (VEH_IsSeatPresent(info, seat) && vehicle->riders[seat] == player->s.number)
			return seat;
	}
	return -1;
}

// 006599C0  game/g_vehicle.cpp:7356 (14031BA60, with VEH_NextAvailableSeat inlined)
void VEH_SwitchClientToNextSeat(gentity_t *ent, gentity_t *player)
{
	float seconds = static_cast<float>(level.time - player->client->switchSeatTime) * 0.001f;
	if (!(seconds >= Dvar_GetFloat(vehicle_switch_seat_delay)))
		return;
	short number = player->client->ps.viewlocked_entNum;
	if (number == MAX_GENTITIES - 1)
		return;
	gentity_t *vehicleEnt = &g_entities[number];
	if (!vehicleEnt->vehicle)
		return;
	int current = VEH_GetSeatPlayerOccupies(vehicleEnt, player);
	const VehicleDef *info = BG_GetVehicleDef(vehicleEnt->vehicle->defIndex);
	for (int seat = VEH_GetNextSeat(info, current); seat >= 0 && seat != current; seat = VEH_GetNextSeat(info, seat))
	{
		if (VEH_IsSeatPresent(BG_GetVehicleDef(vehicleEnt->vehicle->defIndex), seat) &&
		    !VEH_IsSeatOccupied(vehicleEnt, seat))
		{
			player->client->switchSeatTime = level.time;
			VEH_SwitchClientToSeat(ent, player, seat);
			return;
		}
	}
}

// 006515B0  game/g_vehicle.cpp:9807 (140320000)
void Scr_Vehicle_Use(gentity_t *ent, gentity_t *other, gentity_t *)
{
	if (!other->client || other->client->ps.eFlags & EF_VEHICLE_DRIVER)
		return;
	int team = VEH_GetOccupantsTeam(ent);
	if (team && team != other->client->team)
		return;
	int entryPoint = -1;
	int seat = VEH_GetSeatToEnter(ent, other, false, &entryPoint);
	if (seat == -1)
		return;
	VEH_LinkPlayer(ent, other, seat, false);
	if (seat == 0)
		Scr_Notify(other, scr_const.vehicle_driver, 0);
}

// 0065C6B0  game/g_vehicle.cpp:10007 (140320590, with G_SpawnString inlined)
void SP_script_vehicle(gentity_t *ent, SpawnVar *spawnVar)
{
	if (!spawnVar)
		return;
	const char *type = nullptr;
	for (int i = 0; i < spawnVar->numSpawnVars; ++i)
	{
		if (!I_stricmp("vehicletype", spawnVar->spawnVars[i][0]))
		{
			type = spawnVar->spawnVars[i][1];
			break;
		}
	}
	G_SpawnVehicle(ent, type, 1);
}
// 006525E0  game/g_vehicle.cpp:497 (14030B4E0)
bool VEH_IsOccupied(gentity_t *ent)
{
	if (!ent->vehicle)
		return false;
	for (int seat = 0; seat < MAX_SEATS; ++seat)
	{
		if (VEH_IsSeatPresent(BG_GetVehicleDef(ent->vehicle->defIndex), seat) && VEH_IsSeatOccupied(ent, seat))
			return true;
	}
	return false;
}

// 0064EA30  game/g_vehicle.cpp:6511 (140319DA0): how far a rider may turn from the seat. The server also takes the
// vehicle's angles and sets a gunner's goals; here the gunner's limits are only the player state's, by the gun's arcs.
void VEH_SetLinkAngleClamps(const VehicleDef *info, gentity_t *player, int seatIndex, vec3_t &playerAngles)
{
	gclient_t *client = player->client;
	viewClampState &clamp = client->link_viewClamp;
	// G_DefaultViewAngleClampGoal and G_SnapToViewAngleClampGoal
	clamp.min.goal.v[0] = -180.0f;
	clamp.min.goal.v[1] = -180.0f;
	clamp.max.goal.v[0] = 180.0f;
	clamp.max.goal.v[1] = 180.0f;
	clamp.min.current = clamp.min.goal;
	clamp.max.current = clamp.max.goal;
	clamp.min.start = clamp.min.goal;
	clamp.max.start = clamp.max.goal;
	clamp.accelTime = 0.0f;
	clamp.decelTime = 0.0f;
	clamp.totalTime = 0.0f;
	if (seatIndex >= 1 && seatIndex <= 4)
	{
		Weapon weapon;
		weapon.weaponIdx = info->gunnerWeaponIndex[seatIndex - 1];
		const WeaponDef *weapDef = bg_weaponVariantDefs[weapon.weaponIdx]->weapDef;
		vec3_t zero = {{0.0f, 0.0f, 0.0f}};
		SetClientViewAngle(player, zero);
		client->ps.viewAngleClampBase.v[0] = (weapDef->bottomArc - weapDef->topArc) * 0.5f;
		client->ps.viewAngleClampBase.v[1] = (weapDef->leftArc - weapDef->rightArc) * 0.5f;
		client->ps.viewAngleClampRange.v[0] = (fabsf(weapDef->bottomArc) + fabsf(weapDef->topArc)) * 0.5f;
		client->ps.viewAngleClampRange.v[1] = (fabsf(weapDef->rightArc) + fabsf(weapDef->leftArc)) * 0.5f;
		return;
	}
	if (seatIndex == 0)
	{
		if (info->turretClampPlayerView)
		{
			clamp.max.goal.v[0] = info->turretViewLimits.vertSpanDown;
			clamp.min.goal.v[0] = -info->turretViewLimits.vertSpanUp;
			clamp.max.goal.v[1] = info->turretViewLimits.horizSpanLeft;
			clamp.min.goal.v[1] = -info->turretViewLimits.horizSpanRight;
		}
	}
	else
	{
		const view_limits_t &limits = info->passengerViewLimits[seatIndex - 5];
		clamp.max.goal.v[0] = limits.vertSpanDown;
		clamp.min.goal.v[0] = -limits.vertSpanUp;
		clamp.max.goal.v[1] = limits.horizSpanLeft;
		clamp.min.goal.v[1] = -limits.horizSpanRight;
		client->link_useTagAnglesForViewAngles = true;
	}
	G_UpdateViewAngleClamp(player->client, playerAngles);
}

// name made up: what VEH_SetPlayerVehicle does to each shape of the vehicle's body
static void SetPlayerCollision(broad_phase_base *bpb, bool enable)
{
	if (enable)
	{
		bpb->m_env_collision_flags |= 0x20;
		bpb->m_my_collision_type_flags |= 0x80;
	}
	else
	{
		bpb->m_env_collision_flags &= ~0x20;
		bpb->m_my_collision_type_flags &= ~0x80;
	}
}

// 0064ED00  game/g_vehicle.cpp:6576 (14031A010)
void VEH_SetPlayerVehicle(gentity_t *ent, bool enable)
{
	Phys_EnterPhysicsCriticalSection();
	NitrousVehicle *nitrous = ent->vehicle->nitrousVehicle;
	if (enable)
		nitrous->m_flags |= NITROUS_PLAYER;
	else
		nitrous->m_flags &= ~NITROUS_PLAYER;
	if (PhysObjUserData *userData = ent->vehicle->nitrousVehicle->m_phys_user_data)
	{
		broad_phase_base *bpb = userData->m_bpb;
		if (bpb->m_flags & broad_phase_base::FLAG_INFO)
		{
			SetPlayerCollision(bpb, enable);
		}
		else
		{
			for (bpb = static_cast<broad_phase_group *>(bpb)->m_list_bpi_head; bpb; bpb = bpb->m_list_bpb_next)
				SetPlayerCollision(bpb, enable);
		}
	}
	Phys_LeavePhysicsCriticalSection();
}

// 00659380  game/g_vehicle.cpp:7143 (14031B560)
void VEH_UnlinkPlayer(gentity_t *player, int unlinkReasonFlag, const char *reason)
{
	gclient_t *client = player->client;
	if (client->ps.eFlags & 0x300)  // on a turret
		return;
	if (!(client->ps.eFlags & EF_VEHICLE_DRIVER))
		Com_Error(ERR_DROP, "\x15VEH_UnlinkPlayer: Player is not using a vehicle or turret attached to vehicle\n");
	if (!player->ownerNum.number)
	{
		Com_Error(ERR_DROP, "\x15VEH_UnlinkPlayer: Player %i %s doesn't have an owner. Seat %i. %s\n", player->s.number,
		          player->client->name, client->ps.vehiclePos, reason);
	}
	gentity_t *ent = &g_entities[player->ownerNum.number - 1];
	const bool remoteControlled = ent->s.lerp.eFlags2 >> 28 & 1;
	vehicle_t *vehicle = ent->vehicle;
	if (ent->ownerNum.number && &g_entities[ent->ownerNum.number - 1] == player)
	{
		VEH_PlayerExit(ent, player, unlinkReasonFlag, remoteControlled);
		ent->s.animState &= ~VEH_USED;
		if (ent->ownerNum.number)  // EntHandle::setEnt(nullptr), inlined
		{
			RemoveEntHandleInfo(&g_entitiesHandleList[ent->ownerNum.number - 1], ent->ownerNum.infoIndex);
			ent->ownerNum.number = 0;
			ent->ownerNum.infoIndex = 0;
		}
	}
	else
	{
		VEH_PlayerExit(ent, player, unlinkReasonFlag, remoteControlled);
	}
	if (!VEH_IsOccupied(ent))
	{
		ent->s.lerp.eFlags &= ~0x4000;
		ent->clipmask &= ~0x10000;
	}
	ent->s.lerp.eFlags2 &= ~0x10000000;
	if (vehicle->nitrousVehicle)
	{
		if (BG_GetVehicleDef(vehicle->defIndex)->cameraMode == 4)
			ent->vehicle->nitrousVehicle->m_flags &= ~NITROUS_PLAYER;
		else
			VEH_SetPlayerVehicle(ent, false);
	}
}

// clientscript/cscr_vm.cpp's Scr_AddInt (inlined)
static void AddInt(int value)
{
	VariableValue *top = IncInParam(SCRIPTINSTANCE_SERVER);
	top->type = VAR_INTEGER;
	top->u.intValue = value;
}

// 00659690  game/g_vehicle.cpp:7249 (14031B790)
void VEH_SwitchClientToSeat(gentity_t *ent, gentity_t *player, int seatIndex)
{
	int oldSeat = VEH_GetSeatPlayerOccupies(ent, player);
	VEH_UnlinkPlayer(player, 1, "VEH_SwitchClientToSeat");
	VEH_LinkPlayer(ent, player, seatIndex, true);
	AddInt(seatIndex);
	AddInt(oldSeat);
	Scr_AddEntity(ent);
	Scr_Notify(player, scr_const.change_seat, 3);
	AddInt(seatIndex);
	AddInt(oldSeat);
	Scr_AddEntity(player);
	Scr_Notify(ent, scr_const.change_seat, 3);
	if (seatIndex == 0)
		Scr_Notify(player, scr_const.vehicle_driver, 0);
}

#endif
