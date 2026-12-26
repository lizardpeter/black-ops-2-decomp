// Compare names in order, alternate and dual-wield lookups, the returned spin value and VM errors.
#include "game_mp_script_probe.h"
#include "bgame/bg_weapons_store.h"

void PlayerCmd_getCurrentWeapon(scr_entref_t);
void PlayerCmd_getCurrentWeaponAltWeapon(scr_entref_t);
void PlayerCmd_getCurrentWeaponSpinLerp(scr_entref_t);
void PlayerCmd_getCurrentOffhand(scr_entref_t);
void PlayerCmd_GetInventoryWeapon(scr_entref_t);
void PlayerCmd_GetWeaponsList(scr_entref_t);
void PlayerCmd_GetWeaponsListPrimaries(scr_entref_t);

static void (*const methods[])(scr_entref_t) = {
	PlayerCmd_getCurrentWeapon,
	PlayerCmd_getCurrentWeaponAltWeapon,
	PlayerCmd_getCurrentWeaponSpinLerp,
	PlayerCmd_getCurrentOffhand,
	PlayerCmd_GetInventoryWeapon,
	PlayerCmd_GetWeaponsList,
	PlayerCmd_GetWeaponsListPrimaries,
};
WeaponVariantDef *bg_weaponVariantDefs[256];
static WeaponVariantDef variants[256];
static WeaponDef defs[256];
static WeaponAttachment *empty[1];
static char labels[256][20];
static gclient_t player;

struct Trace
{
	bool array;
	int entries;
	int checks;
	Weapon dual[15];
	Weapon alt;
	char strings[15][20];
};
static Trace trace;
static ScriptContext active;
static unsigned seed;

bool BG_IsDualWield(Weapon weapon)
{
	trace.dual[trace.checks++] = weapon;
	return (weapon.weaponData >> 9) & 1;
}
Weapon BG_GetAltWeapon(Weapon weapon)
{
	trace.alt = weapon;
	Weapon alt;
	alt.weaponData = seed % 4 ? weapon.weaponData ^ 0x81 : 0;
	return alt;
}
static unsigned InternName(const char *value, unsigned user, unsigned size)
{
	if (user || strlen(value) + 1 != size)
		__builtin_trap();
	snprintf(trace.strings[trace.entries], sizeof(trace.strings[0]), "%s", value);
	return 0x2915;
}
void Scr_AddString(scriptInstance_t inst, const char *value)
{
	if (!trace.array)
	{
		Scr_ClearOutParams(inst);
		auto &vm = active.vm[inst];
		++vm.inparamcount;
		++vm.top;
		vm.top->type = VAR_STRING;
		vm.top->u.stringValue = InternName(value, 0, strlen(value) + 1);
	}
	else
		InternName(value, 0, strlen(value) + 1);
}
void Scr_MakeArray(scriptInstance_t inst) { trace.array = inst == SCRIPTINSTANCE_SERVER; }
void Scr_AddArray(scriptInstance_t inst) { trace.entries += 1 + inst; }

extern "C" MS char *Format(const char *format, int n) { return va(format, n); }
extern "C" MS bool Dual(Weapon weapon) { return BG_IsDualWield(weapon); }
extern "C" MS Weapon Alt(Weapon weapon) { return BG_GetAltWeapon(weapon); }
extern "C" MS void Start(scriptInstance_t inst) { Scr_MakeArray(inst); }
extern "C" MS void Append(scriptInstance_t inst) { Scr_AddArray(inst); }
extern "C" MS void Add(scriptInstance_t inst, const char *value) { Scr_AddString(inst, value); }
extern "C" MS unsigned Intern(const char *value, unsigned user, unsigned size)
{
	return InternName(value, user, size);
}

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	for (unsigned i = 0; i < 256; ++i)
	{
		snprintf(labels[i], sizeof(labels[i]), "weapon_%u", i);
		variants[i].szInternalName = labels[i];
		variants[i].attachments = empty;
		variants[i].weapDef = &defs[i];
		bg_weaponVariantDefs[i] = &variants[i];
		defs[i].inventoryType = static_cast<weapInventoryType_t>(i % 6);
		defs[i].bIsCarriedKillstreakWeapon = (i / 6) % 2;
		defs[i].playerAnimType = (i / 12) % 3;
	}
	memcpy(image + offsets[4], bg_weaponVariantDefs, sizeof(bg_weaponVariantDefs));
	const unsigned choices[] = {0, 255, 0x3100, 0x5121, 0xFF, 0xA7, 0x17B, 0x91};
	for (seed = 0; seed < 258; ++seed)
	{
		scr_entref_t ref = {4, static_cast<unsigned short>(seed == 256), 0};
		binary.entities[4].client = g_entities[4].client = seed == 257 ? nullptr : &player;
		player.ps.weapon.weaponData = choices[seed % 8];
		player.cmd.weapon.weaponData = choices[(seed / 8) % 8];
		player.ps.offHandWeapon.weaponData = choices[(seed + 1) % 8];
		player.ps.inventoryWeapon.weaponData = seed;
		player.ps.weaponSpinLerp = seed * 0.127f;
		player.sessionState = (seed / 32) % 3;
		for (unsigned i = 0; i < 15; ++i)
			player.ps.heldWeapons[i].weapon.weaponData = (seed * 13 + i) % 1024;
		args.count = seed % 3 != 0;
		args.integers[0] = seed % 2;
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			trace = {};
			active = binary;
			RunScript(binary, methods[i], image + rvas[i], ref);
			Trace expected = trace;
			ScriptResult vm = result;
			trace = {};
			active = source;
			RunScript(source, methods[i], nullptr, ref);
			if (memcmp(&expected, &trace, sizeof(trace)) || memcmp(&vm, &result, sizeof(result)))
				return (i + 1) * 1000 + seed;
		}
	}
	return 0;
}
