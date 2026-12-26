// Use distinct numbers for the entity reference, test client and player state. Capture selection,
// weapon verification, removal order and both the bot and player state after each script call.
#include "game_mp_script_probe.h"
#include "server/server.h"

void PlayerCmd_takeWeapon(scr_entref_t);
void PlayerCmd_takeAllWeapons(scr_entref_t);
void PlayerCmd_switchToWeapon(scr_entref_t);
void PlayerCmd_switchToWeaponImmediate(scr_entref_t);
void PlayerCmd_setEverHadWeaponAll(scr_entref_t);

static void (*const methods[])(scr_entref_t) = {
	PlayerCmd_takeWeapon,
	PlayerCmd_takeAllWeapons,
	PlayerCmd_switchToWeapon,
	PlayerCmd_switchToWeaponImmediate,
	PlayerCmd_setEverHadWeaponAll,
};
serverStatic_t svs;
static client_t clients[4];
static char strings[48];
static const void *lookupAddress;
static Weapon weapon;

struct State
{
	gclient_t player;
	bot_t bots[4];
	unsigned lookups;
	int verified;
	int selected;
	Weapon selection;
	int removed;
	Weapon removals[15];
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
void G_SelectWeapon(ClientNum_t clientNum, Weapon value)
{
	state.selected = clientNum + 1;
	state.selection = value;
}
int BG_TakePlayerWeapon(playerState_s *ps, Weapon value)
{
	if (ps != &state.player.ps || state.removed >= 15)
		__builtin_trap();
	state.removals[state.removed++] = value;
	for (auto &slot : ps->heldWeapons)
	{
		if (slot.weapon.weaponData == value.weaponData)
		{
			slot.weapon.weaponData = 0;
			return 1;
		}
	}
	return 0;
}
extern "C" MS Weapon Resolve(const char *name, const void *lookup)
{
	if (lookup != lookupAddress)
		state.lookups += 8;
	return BG_GetWeaponForFullName(name, G_GetWeaponForName_Internal);
}
extern "C" MS char *Format(const char *format, int n) { return va(format, n); }
extern "C" MS void Verify(Weapon value, const char *name) { Scr_VerifyWeaponIndex(value, name); }
extern "C" MS void Select(ClientNum_t client, Weapon value) { G_SelectWeapon(client, value); }
extern "C" MS int Take(playerState_s *ps, Weapon value) { return BG_TakePlayerWeapon(ps, value); }

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	scrMemTreePub.mt_buffer = strings;
	strcpy(strings + 28, "test_mp");
	*reinterpret_cast<scrMemTreePub_t *>(image + offsets[4]) = scrMemTreePub;
	lookupAddress = image + offsets[5];
	reinterpret_cast<serverStatic_t *>(image + offsets[6])->clients = svs.clients = clients;
	binary.game->bots = source.game->bots = state.bots;
	for (int seed = 0; seed < 182; ++seed)
	{
		scr_entref_t ref = {1, static_cast<unsigned short>(seed == 180), seed};
		auto &entity = g_entities[1];
		entity.s.number = 2;
		entity.client = seed == 181 ? nullptr : &state.player;
		binary.entities[1] = entity;
		clients[2].bIsTestClient = seed % 3;
		initial.player.ps.clientNum = 3;
		initial.player.cmd.weapon.weaponData = 0x1337;
		for (int slot = 0; slot < 15; ++slot)
		{
			auto &held = initial.player.ps.heldWeapons[slot];
			held.weapon.weaponData = slot % 4 == 1 ? 0 : slot * 0x101 + 8;
			held.heldBefore = slot % 2;
		}
		weapon.weaponData = seed % 5 == 0 ? 0 : seed % 5 == 1 ? 0x100 : 0x501;
		if (seed % 5 >= 2)
			initial.player.ps.heldWeapons[(seed / 3) % 15].weapon.weaponData = seed & 1 ? 0x501 : 1;
		initial.player.ps.weapon.weaponData = seed % 4 == 2 ? 7 : weapon.weaponData;
		args.count = 1;
		args.integers[0] = seed & 1 ? -1 : 0;
		args.strings[0] = 1;
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			memcpy(&state, &initial, sizeof(state));
			RunScript(binary, methods[i], image + rvas[i], ref);
			state.vm = result;
			memcpy(&expected, &state, sizeof(state));
			memcpy(&state, &initial, sizeof(state));
			RunScript(source, methods[i], nullptr, ref);
			state.vm = result;
			if (memcmp(&state, &expected, sizeof(state)))
				return (i + 1) * 1000 + seed;
		}
	}
	return 0;
}
