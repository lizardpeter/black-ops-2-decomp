// Test named, missing and empty weapons, first and last matching clips and the two ways to clear.
#include "game_mp_script_probe.h"
#include "bgame/bg_weapons_store.h"
#include "bgame/bg_animation_store.h"

void GScr_GetAmmoCount(scr_entref_t);
void ScrCmd_SetStowedWeapon(scr_entref_t);
void ScrCmd_ClearStowedWeapon(scr_entref_t);
void ScrCmd_GetStowedWeapon(scr_entref_t);

static void (*const methods[])(scr_entref_t) = {
	GScr_GetAmmoCount,
	ScrCmd_SetStowedWeapon,
	ScrCmd_ClearStowedWeapon,
	ScrCmd_GetStowedWeapon,
};
bgs_t level_bgs;
static char strings[64];
static const void *lookupAddress;
static ScriptContext active;
static Weapon weapon, clip;
static gentity_t ent;
struct State
{
	gclient_t player;
	int selected;
	int lookup;
	unsigned clip;
	unsigned counted;
	unsigned named;
	char text[32];
	int dirty[18];
	ScriptResult vm;
};
static State initial, state, expected;

gentity_t *GetEntity(scr_entref_t ref)
{
	state.selected = ref.entnum;
	return &ent;
}
gentity_t *GetPlayerEntity(scr_entref_t ref)
{
	state.selected = 100 + ref.entnum;
	ent.client = &state.player;
	return &ent;
}
Weapon G_GetWeaponForName_Internal(const char *) { return weapon; }
Weapon BG_GetWeaponForFullName(const char *name, Weapon (*lookup)(const char *))
{
	state.lookup += name == strings + 28 && lookup == G_GetWeaponForName_Internal ? 1 : 2;
	return weapon;
}
int BG_WeaponAmmo(const playerState_s *ps, Weapon value)
{
	state.counted = value.weaponData;
	return ps == &state.player.ps ? ps->ammoInClip[3].count : -99;
}
const Weapon BG_GetWeaponForAmmoClip(Weapon value)
{
	state.clip = value.weaponData;
	return clip;
}
char *BG_GetWeaponName(Weapon value, char *name, unsigned)
{
	state.named = value.weaponData;
	return strcpy(name, "rifle_mp");
}
static unsigned InternName(const char *value, unsigned user, unsigned size)
{
	if (user || strlen(value) + 1 != size)
		__builtin_trap();
	snprintf(state.text, sizeof(state.text), "%s", value);
	return 793;
}
void Scr_AddString(scriptInstance_t inst, const char *value)
{
	Scr_ClearOutParams(inst);
	auto &vm = active.vm[inst];
	++vm.inparamcount;
	++vm.top;
	vm.top->type = VAR_STRING;
	vm.top->u.stringValue = InternName(value, 0, strlen(value) + 1);
}

extern "C" MS gentity_t *Entity(scr_entref_t ref) { return GetEntity(ref); }
extern "C" MS gentity_t *Player(scr_entref_t ref) { return GetPlayerEntity(ref); }
extern "C" MS Weapon Resolve(const char *name, const void *lookup)
{
	if (lookup != lookupAddress)
		state.lookup += 8;
	return BG_GetWeaponForFullName(name, G_GetWeaponForName_Internal);
}
extern "C" MS int Count(const playerState_s *ps, Weapon value) { return BG_WeaponAmmo(ps, value); }
extern "C" MS Weapon Clip(Weapon value) { return BG_GetWeaponForAmmoClip(value); }
extern "C" MS char *Name(Weapon value, char *name) { return BG_GetWeaponName(value, name, 1024); }
extern "C" MS void Add(scriptInstance_t inst, const char *value) { Scr_AddString(inst, value); }
extern "C" MS unsigned Intern(const char *value, unsigned user, unsigned size) { return InternName(value, user, size); }

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	scrMemTreePub.mt_buffer = strings;
	*reinterpret_cast<scrMemTreePub_t *>(image + offsets[4]) = scrMemTreePub;
	lookupAddress = image + offsets[5];
	const scr_entref_t ref = {7, 0, 845};
	args.count = 1;
	args.strings[0] = 1;
	unsigned variants[] = {0, 0xF000, 1, 0x3786, 0x87FF};
	for (int seed = 0; seed < 480; ++seed)
	{
		ent.s.number = seed % 18;
		strcpy(strings + 28, seed % 7 ? "rifle_mp" : "");
		weapon.weaponData = variants[seed % 5];
		clip.weaponData = seed % 2 ? weapon.weaponData : 77;
		auto &ps = initial.player.ps;
		ps.eFlags2 = seed * 347;
		ps.stowedWeapon = weapon;
		for (int i = 0; i < 15; ++i)
		{
			ps.heldWeapons[i].weapon.weaponData = i == seed % 17 ? clip.weaponData : 44;
			ps.ammoInClip[i].count = (seed + i) % 3 ? seed - 10 : 0;
		}
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			for (int pass = 0; pass < 2; ++pass)
			{
				memcpy(&state, &initial, sizeof(state));
				active = pass ? source : binary;
				auto &game = pass ? level_bgs : *reinterpret_cast<bgs_t *>(image + offsets[6]);
				for (auto &info : game.clientinfo)
					info.dobjDirty = 0;
				ent.client = seed % 11 ? &state.player : nullptr;
				RunScript(active, methods[i], pass ? nullptr : image + rvas[i], ref);
				state.vm = result;
				for (int j = 0; j < 18; ++j)
					state.dirty[j] = game.clientinfo[j].dobjDirty;
				if (!pass)
					memcpy(&expected, &state, sizeof(state));
				else if (memcmp(&state, &expected, sizeof(state)))
					return (i + 1) * 1000 + seed;
			}
		}
	}
	return 0;
}
