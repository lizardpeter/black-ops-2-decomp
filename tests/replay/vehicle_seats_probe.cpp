// Exercise the same vehicle definitions, rider tables and bone positions on both sides of each query.
#include "game/g_vehicle_store.h"
#include <cstring>

#define MS __attribute__((ms_abi))
VehicleDef *bg_vehicleDefs[32];
WeaponVariantDef *bg_weaponVariantDefs[256];
const dvar_t *vehLocationalVehicleSeatEntry;

namespace
{
unsigned state;
unsigned Next()
{
	state = state * 1664525u + 1013904223u;
	return state >> 8;
}
int error, bones;
vec3_t points[5];
}

void Com_Error(errorParm_t code, const char *fmt, ...)
{
	error = code == ERR_DROP && !strcmp(fmt, "\x15VEH_IsSeatOccupied() called on invalid seat position\n") ? 1 : -1;
}

extern "C" void MS ErrorHook(errorParm_t code, const char *fmt)
{
	Com_Error(code, fmt);
}

void G_DObjGetWorldBoneIndexPos(const gentity_t *, int index, vec3_t &position)
{
	bones = bones * 10 + index + 1;
	position = points[index];
}

extern "C" void MS BoneHook(const gentity_t *ent, int index, vec3_t &position)
{
	G_DObjGetWorldBoneIndexPos(ent, index, position);
}

bool Dvar_GetBool(const dvar_t *var) { return var && var->current.enabled; }
const WeaponDef *BG_GetWeaponDef(Weapon weapon) { return bg_weaponVariantDefs[weapon.weaponIdx]->weapDef; }

extern "C" int CheckVehicle(unsigned char *image, const unsigned *rva, unsigned seed)
{
	state = seed;
	VehicleDef info = {};
	vehicle_t vehicle = {};
	gentity_t ent = {}, player = {};
	dvar_t entry = {};
	WeaponDef def = {};
	WeaponVariantDef variant = {};
	Weapon weapon = {};
	vehicle.defIndex = Next() % 32;
	ent.vehicle = &vehicle;
	bg_vehicleDefs[vehicle.defIndex] = &info;
	reinterpret_cast<VehicleDef **>(image + rva[5])[vehicle.defIndex] = &info;
	weapon.weaponData = Next();
	variant.weapDef = &def;
	bg_weaponVariantDefs[weapon.weaponIdx] = &variant;
	reinterpret_cast<WeaponVariantDef **>(image + rva[6])[weapon.weaponIdx] = &variant;
	entry.type = DVAR_TYPE_BOOL;
	entry.current.enabled = seed & 1;
	vehLocationalVehicleSeatEntry = seed % 9 ? &entry : nullptr;
	*reinterpret_cast<const dvar_t **>(image + rva[7]) = vehLocationalVehicleSeatEntry;

	for (int i = 0; i < MAX_SEATS; i++)
	{
		info.seatSwitchOrder[i] = Next() % 4 ? i : -1;
		vehicle.riders[i] = Next() % 2 ? SEAT_FREE : Next() % 2 ? SEAT_SET_OCCUPIED : Next() % 18;
	}
	int current = int(Next() % 13) - 1;
	if (reinterpret_cast<int (MS *)(const VehicleDef *, int)>(image + rva[0])(&info, current)
	    != VEH_GetNextSeat(&info, current))
		return 1;

	auto extent = []() { return float(int(Next() % 201) - 100); };
	vehicle.phys.mins.x = extent();
	vehicle.phys.mins.y = extent();
	vehicle.phys.maxs.x = extent();
	vehicle.phys.maxs.y = seed % 31 ? extent() : __builtin_nanf("");
	vehicle.phys.maxs.z = 1e4f;
	float orig = reinterpret_cast<float (MS *)(vehicle_physic_t *)>(image + rva[1])(&vehicle.phys);
	float recon = VEH_GetRadius(&vehicle.phys);
	if (memcmp(&orig, &recon, sizeof(float)))
		return 2;

	info.isDrivable = Next() & 1;
	info.remoteControl = Next() & 1;
	info.numberOfGunners = Next() % 5;
	info.driverControlledGunPos = int(Next() % 5) - 1;
	info.numberOfSeats = info.isDrivable + info.numberOfGunners + Next() % 7;
	info.bulletDamage = Next() & 1;
	info.armorPiercingDamage = Next() & 1;
	info.grenadeDamage = Next() & 1;
	info.projectileDamage = Next() & 1;
	info.projectileSplashDamage = Next() & 1;
	info.heavyExplosiveDamage = Next() & 1;
	info.cameraMode = Next() % 6;
	def.projExplosion = Next() % 2 ? 6 : 0;
	int mod = int(seed % 24) - 1, flags = Next();
	if (reinterpret_cast<bool (MS *)(gentity_t *, int, int, Weapon)>(image + rva[2])(&ent, mod, flags, weapon)
	    != VEH_IsImmune(&ent, mod, flags, weapon))
		return 3;

	if (!(seed % 17))
		ent.vehicle = nullptr;
	int seat = Next() % MAX_SEATS;
	error = 0;
	bool occupied = reinterpret_cast<bool (MS *)(gentity_t *, int)>(image + rva[3])(&ent, seat);
	int reported = error;
	error = 0;
	if (occupied != VEH_IsSeatOccupied(&ent, seat) || reported != error || error < 0)
		return 4;

	for (int i = 0; i < 5; ++i)
	{
		vehicle.entryPoints[i] = Next() % 4 ? i : -1;
		info.entryPointRadius[i] = seed % 23 ? (float)(Next() % 256) : __builtin_nanf("");
		points[i].x = extent();
		points[i].y = extent();
		points[i].z = 1000.0f;
	}
	ent.maxs.z = 12.0f;
	player.currentOrigin.x = seed % 19 ? extent() : __builtin_nanf("");
	player.currentOrigin.y = extent();
	player.currentOrigin.z = seed % 5 ? 12.0f : 13.0f;
	int a = -3, b = -3;
	bones = 0;
	using GetSeat = int (MS *)(gentity_t *, gentity_t *, bool, int *);
	int result = reinterpret_cast<GetSeat>(image + rva[4])(&ent, &player, false, seed % 7 ? &a : nullptr);
	int calls = bones;
	bones = 0;
	if (result != VEH_GetSeatToEnter(&ent, &player, false, seed % 7 ? &b : nullptr) || a != b || calls != bones)
		return 5;
	return 0;
}
