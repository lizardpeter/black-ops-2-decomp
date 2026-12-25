// game/g_vehicle.cpp, Store build: what the vehicles' script commands and the rest of the vehicle code share.
#pragma once
#ifdef T6_STORE
#include "bgame/bg_vehicle_store.h"
#include "game/g_script_args_store.h"

extern VehicleDef *bg_vehicleDefs[32];
extern int bg_numVehicleDefs;
enum
{
	VEHICLE_PLANE = 3,       // VehicleDef.type; descriptive, setmaxpitchroll takes the first and the last
	VEHICLE_BOAT = 4,
	VEHICLE_HELICOPTER = 6,
	MAX_SEATS = 11,
	VEH_USED = 0x1,          // entityState_s.animState: a player is aboard
	VEH_ON_PATH = 0x2,       // vehicle_t.flags; these three descriptive
	VEH_AVOIDANCE = 0x8,
	SEAT_FREE = 0x3FF,       // vehicle_t.riders
	SEAT_SET_OCCUPIED = 0x3FE,
};
#define MPH_TO_INCHES_PER_SECOND 17.6f  // name made up: scripts give speeds in miles an hour

// bgame/bg_vehicleinfo.cpp (inlined)
inline VehicleDef *BG_GetVehicleDef(int index)
{
	return bg_vehicleDefs[index];
}

int VEH_GetDefFromName(const char *name);
int G_LoadVehicle(const char *name);
int VEH_GetSeatPlayerOccupies(gentity_t *ent, gentity_t *player);
void VEH_JoltBody(gentity_t *ent, const vec3_t &dir, float intensity, float speedFrac, float decel);
bool VEH_IsImmune(gentity_t *ent, int mod, int damageFlags, Weapon weapon);
gentity_t *VEH_FireGunnerWeapon(gentity_t *ent, int gunnerIndex, gentity_t *attacker);
void VEH_LinkPlayer(gentity_t *ent, gentity_t *player, int seatIndex, bool changingSeats);
void VEH_SwitchClientToSeat(gentity_t *ent, gentity_t *player, int seatIndex);
int VEH_GetNextSeat(const VehicleDef *info, int currentSeat);
bool VEH_IsSeatOccupied(gentity_t *ent, int seatIndex);
int VEH_GetSeatToEnter(gentity_t *ent, gentity_t *player, bool scriptUse, int *entryPoint);
void VEH_SetLinkAngleClamps(const VehicleDef *info, gentity_t *player, int seatIndex, vec3_t &playerAngles);
float VEH_GetRadius(vehicle_physic_t *phys);
bool VEH_IsOccupied(gentity_t *ent);
void VEH_SetPlayerVehicle(gentity_t *ent, bool enable);
void G_FreeVehicle(gentity_t *ent);
void G_SpawnVehicle(gentity_t *ent, const char *typeName, int load);
#endif
