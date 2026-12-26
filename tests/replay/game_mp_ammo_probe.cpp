// Exercise shared clips, alternate weapon pools, full and empty slots and counts above their cap.
// Stay on defined inputs for B1025: clip-only updates always have a matching clip slot.
#include "game_mp_script_probe.h"
#include "bgame/bg_weapons_store.h"

void PlayerCmd_hasWeapon(scr_entref_t);
void PlayerCmd_giveMaxAmmo(scr_entref_t);
void PlayerCmd_getFractionStartAmmo(scr_entref_t);
void PlayerCmd_SetWeaponHeatPercent(scr_entref_t);
void PlayerCmd_initialWeaponRaise(scr_entref_t);
void PlayerCmd_SetWeaponAmmoStock(scr_entref_t);
void PlayerCmd_GetWeaponAmmoClip(scr_entref_t);
void PlayerCmd_GetWeaponAmmoStock(scr_entref_t);
void PlayerCmd_AnyAmmoForWeaponModes(scr_entref_t);

static void (*const methods[])(scr_entref_t) = {
	PlayerCmd_hasWeapon,
	PlayerCmd_giveMaxAmmo,
	PlayerCmd_getFractionStartAmmo,
	PlayerCmd_SetWeaponHeatPercent,
	PlayerCmd_initialWeaponRaise,
	PlayerCmd_SetWeaponAmmoStock,
	PlayerCmd_GetWeaponAmmoClip,
	PlayerCmd_GetWeaponAmmoStock,
	PlayerCmd_AnyAmmoForWeaponModes,
};
WeaponVariantDef *bg_weaponVariantDefs[256];
unsigned bg_lastParsedWeaponIndex;
static WeaponVariantDef variant;
static WeaponDef def;
static char strings[48];
static const void *lookupAddress;
static Weapon weapon, alternate, clip, pool;
static int clipSize, maxAmmo, count, altCount;
static gentity_t *active;
struct State
{
	gclient_t player;
	int lookups;
	int verified;
	int switched;
	int added;
	int filled;
	unsigned calls;
	ScriptResult vm;
};
static State initial, state, expected;

Weapon G_GetWeaponForName_Internal(const char *) { return weapon; }
Weapon BG_GetWeaponForFullName(const char *name, Weapon (*lookup)(const char *))
{
	state.lookups += name == strings + 28 && lookup == G_GetWeaponForName_Internal ? 1 : 2;
	return weapon;
}
void Scr_VerifyWeaponIndex(Weapon value, const char *name)
{
	state.verified = value.weaponData == weapon.weaponData && name == strings + 28 ? 1 : -1;
}
void Player_SwitchToWeapon(gentity_t *entity, bool immediate)
{
	state.switched = entity == active && immediate ? 1 : -1;
}
int Add_Ammo(gentity_t *entity, Weapon value, int amount, int fill)
{
	state.added = entity == active && value.weaponData == weapon.weaponData ? amount : -1;
	state.filled = fill;
	return amount;
}
static void Record(unsigned call, Weapon value)
{
	state.calls = state.calls * 10 + (value.weaponData == weapon.weaponData ? call : 9);
}
const Weapon BG_GetWeaponForAmmoClip(Weapon value) { Record(1, value); return clip; }
const Weapon BG_GetWeaponForAmmoPool(Weapon value) { Record(2, value); return pool; }
int BG_GetClipSize(Weapon value) { Record(3, value); return clipSize; }
int BG_GetAmmoPlayerMax(const playerState_s *ps, Weapon value, Weapon skip)
{
	Record(ps == &state.player.ps && !skip.weaponData ? 4 : 8, value);
	return maxAmmo;
}
int BG_WeaponAmmo(const playerState_s *ps, Weapon value)
{
	if (value.weaponData == alternate.weaponData && alternate.weaponData != weapon.weaponData)
	{
		Record(5, weapon);
		return altCount;
	}
	Record(ps == &state.player.ps ? 6 : 8, value);
	return count;
}
Weapon BG_GetAltWeapon(Weapon value) { Record(7, value); return alternate; }

extern "C" MS Weapon Resolve(const char *name, const void *lookup)
{
	if (lookup != lookupAddress)
		state.lookups += 8;
	return BG_GetWeaponForFullName(name, G_GetWeaponForName_Internal);
}
extern "C" MS char *Format(const char *format, int n) { return va(format, n); }
extern "C" MS void Verify(Weapon value, const char *name) { Scr_VerifyWeaponIndex(value, name); }
extern "C" MS void Switch(gentity_t *entity, bool immediate) { Player_SwitchToWeapon(entity, immediate); }
extern "C" MS int AddAmmo(gentity_t *entity, Weapon value, int amount, int fill) { return Add_Ammo(entity, value, amount, fill); }
extern "C" MS Weapon Clip(Weapon value) { return BG_GetWeaponForAmmoClip(value); }
extern "C" MS Weapon Pool(Weapon value) { return BG_GetWeaponForAmmoPool(value); }
extern "C" MS int Size(Weapon value) { return BG_GetClipSize(value); }
extern "C" MS int Limit(const playerState_s *ps, Weapon value, Weapon skip) { return BG_GetAmmoPlayerMax(ps, value, skip); }
extern "C" MS int Count(const playerState_s *ps, Weapon value) { return BG_WeaponAmmo(ps, value); }
extern "C" MS Weapon Alt(Weapon value) { return BG_GetAltWeapon(value); }

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	scrMemTreePub.mt_buffer = strings;
	strcpy(strings + 28, "test_mp");
	*reinterpret_cast<scrMemTreePub_t *>(image + offsets[4]) = scrMemTreePub;
	lookupAddress = image + offsets[5];
	variant.weapDef = &def;
	for (auto &item : bg_weaponVariantDefs)
		item = &variant;
	memcpy(image + offsets[6], bg_weaponVariantDefs, sizeof(bg_weaponVariantDefs));
	const int counts[] = {-5, 0, 1, 24, 50, 500};
	for (int seed = 0; seed < 362; ++seed)
	{
		scr_entref_t ref = {1, static_cast<unsigned short>(seed == 360), 0};
		auto &entity = g_entities[1];
		entity.s.number = 2;
		entity.client = seed == 361 ? nullptr : &state.player;
		binary.entities[1] = entity;
		bg_lastParsedWeaponIndex = *reinterpret_cast<unsigned *>(image + offsets[7]) = seed % 23;
		auto &ps = initial.player.ps;
		ps.pm_flags = 0x5FC;
		for (int slot = 0; slot < 15; ++slot)
		{
			auto &held = ps.heldWeapons[slot];
			held.weapon.weaponData = slot * 0x101 + 8;
			held.heldBefore = true;
			ps.ammoInClip[slot].count = counts[(slot + seed) % 6];
			ps.ammoNotInClip[slot].count = counts[(slot + seed / 3) % 6];
		}
		weapon = ps.heldWeapons[seed % 15].weapon;
		if (seed % 11 == 0)
			weapon.weaponData = 0;
		else if (seed % 11 == 1)
			weapon.weaponData = 0x100;
		else if (seed % 11 == 2)
			weapon.weaponData |= 0x10000;
		alternate.weaponData = seed % 3 ? 43 : 0;
		clip = ps.heldWeapons[(seed + 2) % 15].weapon;
		pool = ps.heldWeapons[(seed + 5) % 15].weapon;
		if (seed % 7 == 0)
			pool.weaponData = 42;
		def.bClipOnly = seed & 1;
		def.ammoCountClipRelative = seed & 2;
		def.iStartAmmo = counts[seed % 6];
		maxAmmo = counts[(seed / 4) % 6];
		clipSize = counts[(seed / 9) % 6];
		count = counts[seed % 6];
		altCount = seed % 5 ? 5 : -count;
		args.count = 2;
		args.strings[0] = 1;
		args.integers[1] = counts[(seed / 5) % 6];
		args.numbers[1] = seed % 9 ? seed * 0.23f - 15.0f : __builtin_nanf("");
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			active = binary.entities + 1;
			memcpy(&state, &initial, sizeof(state));
			RunScript(binary, methods[i], image + rvas[i], ref);
			state.vm = result;
			memcpy(&expected, &state, sizeof(state));
			active = source.entities + 1;
			memcpy(&state, &initial, sizeof(state));
			RunScript(source, methods[i], nullptr, ref);
			state.vm = result;
			if (memcmp(&state, &expected, sizeof(state)))
				return (i + 1) * 1000 + seed;
		}
	}
	return 0;
}
