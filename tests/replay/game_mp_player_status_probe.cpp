// Use different objects for ent->client and level.clients[ent->s.number] to check each write's destination.
#include "game_mp_script_probe.h"
#include "server/server.h"

void PlayerCmd_IsFiring(scr_entref_t);
void PlayerCmd_IsMeleeing(scr_entref_t);
void PlayerCmd_IsSwitchingWeapons(scr_entref_t);
void PlayerCmd_IsReloading(scr_entref_t);
void PlayerCmd_IsThrowingGrenade(scr_entref_t);
void PlayerCmd_getOffhandSecondaryClass(scr_entref_t);
void PlayerCmd_WeaponPlayEjectBrass(scr_entref_t);
void PlayerCmd_getLockOnRadius(scr_entref_t);
void PlayerCmd_getLockOnSpeed(scr_entref_t);
void PlayerCmd_inventoryButtonPressed(scr_entref_t);
void PlayerCmd_playerADS(scr_entref_t);
void PlayerCmd_pingPlayer(scr_entref_t);
void PlayerCmd_GetViewmodel(scr_entref_t);
void PlayerCmd_UndoLastStand(scr_entref_t);
void PlayerCmd_TurnedHuman(scr_entref_t);
void PlayerCmd_SetCurrentSpectatorClient(scr_entref_t);
void PlayerCmd_SetOffhandVisible(scr_entref_t);
void PlayerCmd_StartRevive(scr_entref_t);
void PlayerCmd_StopRevive(scr_entref_t);
void PlayerCmd_SetLastStandPrevWeap(scr_entref_t);
void PlayerCmd_ReLinkToTurret(scr_entref_t);
void PlayerCmd_isCarryingTurret(scr_entref_t);

static void (*const methods[])(scr_entref_t) = {
	PlayerCmd_IsFiring,
	PlayerCmd_IsMeleeing,
	PlayerCmd_IsSwitchingWeapons,
	PlayerCmd_IsReloading,
	PlayerCmd_IsThrowingGrenade,
	PlayerCmd_getOffhandSecondaryClass,
	PlayerCmd_WeaponPlayEjectBrass,
	PlayerCmd_getLockOnRadius,
	PlayerCmd_getLockOnSpeed,
	PlayerCmd_inventoryButtonPressed,
	PlayerCmd_playerADS,
	PlayerCmd_pingPlayer,
	PlayerCmd_GetViewmodel,
	PlayerCmd_UndoLastStand,
	PlayerCmd_TurnedHuman,
	PlayerCmd_SetCurrentSpectatorClient,
	PlayerCmd_SetOffhandVisible,
	PlayerCmd_StartRevive,
	PlayerCmd_StopRevive,
	PlayerCmd_SetLastStandPrevWeap,
	PlayerCmd_ReLinkToTurret,
	PlayerCmd_isCarryingTurret,
};

scr_const_t scr_const;
server_t sv;
WeaponVariantDef *bg_weaponVariantDefs[256];
static WeaponDef def;
static WeaponVariantDef variant;
static Weapon weapon;
static char strings[48];
static const void *lookupAddress;

struct State
{
	gclient_t player;
	gclient_t clients[2];
	ScriptResult script;
	int lookups;
	int stringsAdded;
	unsigned name;
};
static State initial, state, expected;

void Scr_AddConstString(scriptInstance_t inst, unsigned name)
{
	state.stringsAdded += 1 + inst;
	state.name = name;
}
Weapon G_GetWeaponForName_Internal(const char *) { return weapon; }
Weapon BG_GetWeaponForFullName(const char *name, Weapon (*lookup)(const char *))
{
	state.lookups += name == strings + 28 && lookup == G_GetWeaponForName_Internal ? 1 : -1;
	return weapon;
}
extern "C" MS Weapon Resolve(const char *name, const void *lookup)
{
	if (lookup != lookupAddress)
		--state.lookups;
	return BG_GetWeaponForFullName(name, G_GetWeaponForName_Internal);
}
extern "C" MS char *Format(const char *format, int n) { return va(format, n); }
extern "C" MS void AddString(scriptInstance_t inst, unsigned name) { Scr_AddConstString(inst, name); }

static void Run(ScriptContext context, unsigned i, unsigned char *original, scr_entref_t ref)
{
	memcpy(&state, &initial, sizeof(state));
	RunScript(context, methods[i], original, ref);
	state.script = result;
}

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	scr_const.flash = 41;
	scr_const.smoke = 155;
	*reinterpret_cast<scr_const_t *>(image + offsets[4]) = scr_const;
	auto *server = reinterpret_cast<server_t *>(image + offsets[5]);
	scrMemTreePub.mt_buffer = strings;
	strcpy(strings + 28, "stored_mp");
	*reinterpret_cast<scrMemTreePub_t *>(image + offsets[7]) = scrMemTreePub;
	lookupAddress = image + offsets[8];
	variant.weapDef = &def;
	bg_weaponVariantDefs[19] = &variant;
	memcpy(image + offsets[6], bg_weaponVariantDefs, sizeof(bg_weaponVariantDefs));
	binary.game->clients = source.game->clients = state.clients;
	unsigned random = 0x29544;
	auto next = [&]() { return random = random * 1664525u + 1013904223u; };
	for (int seed = 0; seed < 160; ++seed)
	{
		scr_entref_t ref = {7, static_cast<unsigned short>(seed == 158), seed};
		auto &ent = g_entities[ref.entnum];
		ent.s.number = 1;
		ent.client = seed == 159 ? nullptr : &state.player;
		binary.entities[ref.entnum] = ent;
		g_entities[11].s.clientNum = seed % 18;
		g_entities[11].s.number = next() % MAX_GENTITIES;
		binary.entities[11] = g_entities[11];
		binary.game->time = source.game->time = next();
		auto &client = initial.player;
		client.spectatorClient = next();
		client.revive = next();
		client.lastStand = next();
		client.lastStandTime = next();
		client.compassPingTime = next();
		client.viewmodelIndex = seed % 512;
		server->configstrings[0x436 + client.viewmodelIndex] = sv.configstrings[0x436 + client.viewmodelIndex] = next();
		client.button_bits.array[1] = seed & 1 ? 0x400 : 0;
		client.button_bitsSinceLastFrame.array[1] = seed & 2 ? 0x400 : 0;
		auto &ps = client.ps;
		ps.eFlags = next();
		ps.weapFlags = next();
		ps.weaponstate = seed % 64 - 1;
		ps.fWeaponPosFrac = seed / 75.0f;
		ps.offhandSecondary = seed % 3;
		ps.weapon.weaponData = 19;
		ps.predictableEventSequence = seed + 200;
		for (int i = 0; i < 4; ++i)
		{
			ps.predictableEvents[i] = next();
			ps.predictableEventParms[i] = next();
		}
		initial.clients[1].beingRevived = next();
		initial.clients[1].lastStandStartTime = next();
		initial.clients[1].turnedHumanTime = next();
		initial.clients[1].offhandWeaponVisible = next();
		def.lockOnRadius = next();
		def.lockOnSpeed = next();
		weapon.weaponData = next();
		args.count = 1;
		args.integers[0] = next();
		args.strings[0] = 1;
		args.entity.entnum = 11;
		args.entity.classnum = seed % 5 == 0;
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			Run(binary, i, image + rvas[i], ref);
			memcpy(&expected, &state, sizeof(state));
			Run(source, i, nullptr, ref);
			if (memcmp(&expected, &state, sizeof(state)))
				return 1000 * (i + 1) + seed;
		}
	}
	return 0;
}
