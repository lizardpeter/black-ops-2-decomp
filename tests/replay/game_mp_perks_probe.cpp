// All 63 perks, including the boundary between words. Check that weapon perks are queried only
// when the bit in player state is clear and that the script list uses the original name table.
#include "game_mp_script_probe.h"
#include "bgame/bg_weapons_store.h"

void PlayerCmd_SetPerk(scr_entref_t);
void PlayerCmd_HasPerk(scr_entref_t);
void PlayerCmd_GetPerks(scr_entref_t);
void PlayerCmd_UnsetPerk(scr_entref_t);

static void (*const methods[])(scr_entref_t) = {
	PlayerCmd_SetPerk,
	PlayerCmd_HasPerk,
	PlayerCmd_GetPerks,
	PlayerCmd_UnsetPerk,
};
const char *bg_perkNames[PERK_COUNT];
static char strings[48];
static unsigned indexToReturn;

struct State
{
	gclient_t player;
	unsigned weaponPerks[2];
	int lookups;
	int viewmodels;
	int checks;
	unsigned checked[PERK_COUNT];
	bool array;
	int count;
	const char *names[PERK_COUNT];
	ScriptResult vm;
};
static State state, initial, expected;
unsigned BG_GetPerkIndexForName(const char *name)
{
	state.lookups += name == strings + 28 ? 1 : -1;
	return indexToReturn;
}
Weapon BG_GetViewmodelWeaponIndex(const playerState_s *ps)
{
	state.viewmodels += ps == &state.player.ps ? 1 : -1;
	return ps->weapon;
}
bool BG_WeaponHasPerk(Weapon weapon, unsigned perk)
{
	if (weapon.weaponData != state.player.ps.weapon.weaponData || perk >= PERK_COUNT)
		__builtin_trap();
	state.checked[state.checks++] = perk;
	return state.weaponPerks[perk >> 5] & (1u << (perk & 31));
}
void Scr_AddString(scriptInstance_t inst, const char *text)
{
	state.names[state.count] = inst == SCRIPTINSTANCE_SERVER ? text : nullptr;
}
void Scr_MakeArray(scriptInstance_t inst) { state.array = inst == SCRIPTINSTANCE_SERVER; }
void Scr_AddArray(scriptInstance_t inst) { state.count += 1 + inst; }

extern "C" MS char *Format(const char *fmt, unsigned long long arg)
{
	if (strstr(fmt, "%s"))
		return va(fmt, reinterpret_cast<const char *>(arg));
	return va(fmt, static_cast<int>(arg));
}
extern "C" MS unsigned Index(const char *name) { return BG_GetPerkIndexForName(name); }
extern "C" MS Weapon Viewmodel(const playerState_s *ps) { return BG_GetViewmodelWeaponIndex(ps); }
extern "C" MS bool Has(Weapon weapon, unsigned perk) { return BG_WeaponHasPerk(weapon, perk); }
extern "C" MS void Start(scriptInstance_t inst) { Scr_MakeArray(inst); }
extern "C" MS void Append(scriptInstance_t inst) { Scr_AddArray(inst); }
extern "C" MS void Add(scriptInstance_t inst, const char *name) { Scr_AddString(inst, name); }

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	scrMemTreePub.mt_buffer = strings;
	strcpy(strings + 28, "test_perk");
	*reinterpret_cast<scrMemTreePub_t *>(image + offsets[4]) = scrMemTreePub;
	memcpy(bg_perkNames, image + offsets[5], sizeof(bg_perkNames));
	args.count = 1;
	args.strings[0] = 1;
	unsigned random = 124;
	auto next = [&]() { return random = 1664525u * random + 1013904223u; };
	for (int seed = 0; seed < 258; ++seed)
	{
		scr_entref_t ref = {7, static_cast<unsigned short>(seed == 256), 0};
		g_entities[7].client = binary.entities[7].client = seed == 257 ? nullptr : &state.player;
		indexToReturn = seed % 64;
		initial.player.ps.weapon.weaponData = next();
		for (int j = 0; j < 2; ++j)
		{
			initial.player.ps.perks[j] = seed < 64 ? 0 : seed < 128 ? ~0u : next();
			initial.player.perks[j] = next();
			initial.weaponPerks[j] = next();
		}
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
