// Read each table directly from the executable. Compare every returned string, entry and helper argument.
#include "game_mp_script_probe.h"
#include "bgame/bg_weapons_store.h"

void GScr_WeaponType();
void GScr_WeaponClass();
void GScr_WeaponInventoryType();
void GScr_GetWeaponSupportedAttachments();
void GScr_WeaponAltWeaponName();
void GScr_WeaponDualWieldWeaponName();
void GScr_GetWatcherWeapons();
void GScr_GetRetrievableWeapons();

static void (*const methods[])() = {
	GScr_WeaponType,
	GScr_WeaponClass,
	GScr_WeaponInventoryType,
	GScr_GetWeaponSupportedAttachments,
	GScr_WeaponAltWeaponName,
	GScr_WeaponDualWieldWeaponName,
	GScr_GetWatcherWeapons,
	GScr_GetRetrievableWeapons,
};
WeaponVariantDef *bg_weaponVariantDefs[256];
unsigned bg_lastParsedWeaponIndex;
const char *szWeapTypeNames[9];
const char *szWeapClassNames[14];
const char *szWeapInventoryTypeNames[6];
const char *s_attachmentNames[30];
scr_const_t scr_const;
static WeaponVariantDef variants[256];
static WeaponDef defs[256];
static WeaponAttachment attachment;
static WeaponAttachment *slots[64];
static WeaponAttachment *empty[64];
static char labels[256][24];
static char strings[48];
static const void *lookupAddress;
static unsigned seed;
static Weapon input;
static ScriptContext active;

struct Trace
{
	int lookup;
	int verified;
	int dual;
	int alt;
	int partner;
	unsigned constant;
	bool array;
	int entries;
	char strings[256][48];
};
static Trace trace;

Weapon G_GetWeaponForName_Internal(const char *) { return input; }
Weapon BG_GetWeaponForFullName(const char *name, Weapon (*lookup)(const char *))
{
	trace.lookup += name == strings + 28 && lookup == G_GetWeaponForName_Internal ? 1 : -1;
	return input;
}
void Scr_VerifyWeaponIndex(Weapon value, const char *name)
{
	trace.verified = value.weaponData == input.weaponData && name == strings + 28 ? 1 : -1;
}
bool BG_IsDualWield(Weapon weapon)
{
	trace.dual = weapon.weaponData == input.weaponData ? 1 : -1;
	return seed % 3;
}
Weapon BG_GetAltWeapon(Weapon weapon)
{
	trace.alt = weapon.weaponData == input.weaponData ? 1 : -1;
	Weapon result;
	result.weaponData = seed % 2 ? 23 : 0x100;
	return result;
}
Weapon BG_GetDualWieldWeapon(Weapon weapon)
{
	trace.partner = weapon.weaponData == input.weaponData ? 1 : -1;
	Weapon result;
	result.weaponData = seed % 2 ? 0 : 77;
	return result;
}
static unsigned InternName(const char *value, unsigned user, unsigned size)
{
	if (user || strlen(value) + 1 != size)
		__builtin_trap();
	snprintf(trace.strings[trace.entries], sizeof(trace.strings[0]), "%s", value);
	return 0x4352;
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
void Scr_AddConstString(scriptInstance_t inst, unsigned value) { trace.constant = value + inst; }

extern "C" MS char *Format(const char *format, int n) { return va(format, n); }
extern "C" MS Weapon Resolve(const char *name, const void *lookup)
{
	if (lookup != lookupAddress)
		trace.lookup -= 3;
	return BG_GetWeaponForFullName(name, G_GetWeaponForName_Internal);
}
extern "C" MS void Verify(Weapon weapon, const char *name) { Scr_VerifyWeaponIndex(weapon, name); }
extern "C" MS bool Dual(Weapon weapon) { return BG_IsDualWield(weapon); }
extern "C" MS Weapon Alt(Weapon weapon) { return BG_GetAltWeapon(weapon); }
extern "C" MS Weapon DualWeapon(Weapon weapon) { return BG_GetDualWieldWeapon(weapon); }
extern "C" MS void Start(scriptInstance_t inst) { Scr_MakeArray(inst); }
extern "C" MS void Append(scriptInstance_t inst) { Scr_AddArray(inst); }
extern "C" MS void Add(scriptInstance_t inst, const char *value) { Scr_AddString(inst, value); }
extern "C" MS void Constant(scriptInstance_t inst, unsigned value) { Scr_AddConstString(inst, value); }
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
		defs[i].weapType = static_cast<weapType_t>(i % 9);
		defs[i].weapClass = static_cast<weapClass_t>(i % 14);
		defs[i].inventoryType = static_cast<weapInventoryType_t>(i % 6);
		defs[i].bRetrievable = i % 3 == 1;
		defs[i].bDieOnRespawn = i % 5 == 0;
	}
	memcpy(image + offsets[4], bg_weaponVariantDefs, sizeof(bg_weaponVariantDefs));
	scrMemTreePub.mt_buffer = strings;
	strcpy(strings + 28, "weapon_mp");
	*reinterpret_cast<scrMemTreePub_t *>(image + offsets[6]) = scrMemTreePub;
	lookupAddress = image + offsets[7];
	scr_const.none = 367;
	*reinterpret_cast<scr_const_t *>(image + offsets[8]) = scr_const;
	memcpy(szWeapTypeNames, image + offsets[9], sizeof(szWeapTypeNames));
	memcpy(szWeapClassNames, image + offsets[10], sizeof(szWeapClassNames));
	memcpy(szWeapInventoryTypeNames, image + offsets[11], sizeof(szWeapInventoryTypeNames));
	memcpy(s_attachmentNames, image + offsets[12], sizeof(s_attachmentNames));
	args.count = 1;
	args.strings[0] = 1;
	for (seed = 0; seed < 256; ++seed)
	{
		*reinterpret_cast<unsigned *>(image + offsets[5]) = bg_lastParsedWeaponIndex = seed;
		input.weaponData = seed * 257;
		variants[seed].attachments = slots;
		for (unsigned i = 0; i < 30; ++i)
			slots[i] = (seed + i) % 3 ? &attachment : nullptr;
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			trace = {};
			active = binary;
			RunScript(binary, methods[i], image + rvas[i]);
			Trace expected = trace;
			ScriptResult vm = result;
			trace = {};
			active = source;
			RunScript(source, methods[i], nullptr);
			if (memcmp(&expected, &trace, sizeof(trace)) || memcmp(&vm, &result, sizeof(result)))
				return (i + 1) * 1000 + seed;
		}
		variants[seed].attachments = empty;
	}
	return 0;
}
