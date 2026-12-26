// Resolve weapon names to controlled packed values. Check that every helper receives the whole weapon
// and that lookup and verification receive the same string originally passed by the VM.
#include "game_mp_script_probe.h"
#include "bgame/bg_weapons_store.h"

void GScr_WeaponClipSize();
void GScr_WeaponIsSemiAuto();
void GScr_WeaponIsBoltAction();
void GScr_WeaponIsGasWeapon();
void GScr_WeaponStartAmmo();
void GScr_WeaponMaxAmmo();
void GScr_WeaponAttachmentCount();
void GScr_WeaponIsDualWield();
void GScr_GetWeaponIndexFromName();
void GScr_GetWeaponFireSound();
void GScr_GetWeaponFireSoundPlayer();
void GScr_GetWeaponPickupSound();
void GScr_GetWeaponPickupSoundPlayer();
void GScr_WeaponFireTime();
void GScr_WeaponReloadTime();
void GScr_WeaponBlocksProne();
void GScr_IsWeaponClipOnly();
void GScr_IsWeaponDetonationTimed();
void GScr_GetWeaponMinDamageRange();
void GScr_GetWeaponMaxDamageRange();
void GScr_GetWeaponMinDamage();
void GScr_GetWeaponMaxDamage();
void GScr_GetWeaponFuseTime();
void GScr_GetWeaponExplosionRadius();
void GScr_IsWeaponDisallowedAtMatchStart();
void GScr_IsWeaponSpecificUse();
void GScr_IsWeaponEquipment();
void GScr_IsWeaponPrimary();
void GScr_IsWeaponScopeOverlay();

static void (*const methods[])() = {
	GScr_WeaponClipSize,
	GScr_WeaponIsSemiAuto,
	GScr_WeaponIsBoltAction,
	GScr_WeaponIsGasWeapon,
	GScr_WeaponStartAmmo,
	GScr_WeaponMaxAmmo,
	GScr_WeaponAttachmentCount,
	GScr_WeaponIsDualWield,
	GScr_GetWeaponIndexFromName,
	GScr_GetWeaponFireSound,
	GScr_GetWeaponFireSoundPlayer,
	GScr_GetWeaponPickupSound,
	GScr_GetWeaponPickupSoundPlayer,
	GScr_WeaponFireTime,
	GScr_WeaponReloadTime,
	GScr_WeaponBlocksProne,
	GScr_IsWeaponClipOnly,
	GScr_IsWeaponDetonationTimed,
	GScr_GetWeaponMinDamageRange,
	GScr_GetWeaponMaxDamageRange,
	GScr_GetWeaponMinDamage,
	GScr_GetWeaponMaxDamage,
	GScr_GetWeaponFuseTime,
	GScr_GetWeaponExplosionRadius,
	GScr_IsWeaponDisallowedAtMatchStart,
	GScr_IsWeaponSpecificUse,
	GScr_IsWeaponEquipment,
	GScr_IsWeaponPrimary,
	GScr_IsWeaponScopeOverlay,
};

WeaponVariantDef *bg_weaponVariantDefs[256];
static WeaponDef def;
static WeaponVariantDef variant;
static Weapon packed;
static char strings[48];
static const void *lookupAddress;
static int seed;

struct Calls
{
	bool wrongArgument;
	unsigned lookups;
	unsigned checks;
	unsigned helper;
	unsigned additions;
	char sound[40];
};
static Calls calls;

Weapon G_GetWeaponForName_Internal(const char *) { return packed; }
Weapon BG_GetWeaponForFullName(const char *name, Weapon (*lookup)(const char *))
{
	calls.wrongArgument |= lookup != G_GetWeaponForName_Internal || name != strings + 28;
	++calls.lookups;
	return packed;
}
void Scr_VerifyWeaponIndex(Weapon weapon, const char *name)
{
	calls.wrongArgument |= weapon.weaponData != packed.weaponData || name != strings + 28;
	++calls.checks;
	if (!weapon.weaponIdx)
		Scr_ErrorInternal(SCRIPTINSTANCE_SERVER);
}
void Scr_AddString(scriptInstance_t inst, const char *text)
{
	calls.additions += inst + 1;
	snprintf(calls.sound, sizeof(calls.sound), "%s", text ? text : "(null)");
}
static int Query(Weapon weapon, unsigned id)
{
	calls.helper = 10 * calls.helper + id;
	calls.wrongArgument |= weapon.weaponData != packed.weaponData;
	return seed;
}
int BG_GetClipSize(Weapon w) { return Query(w, 1) % 51; }
int BG_GetFireTime(Weapon w) { return Query(w, 2) * 7; }
int BG_GetReloadAddTime(Weapon w) { return Query(w, 3) * 3; }
bool BG_IsDualWield(Weapon w) { return Query(w, 4) & 2; }
weapFireType_t BG_GetFireType(Weapon w) { return static_cast<weapFireType_t>(Query(w, 5) % 10); }
weapOverlayReticle_t BG_GetOverlayReticle(Weapon w) { return static_cast<weapOverlayReticle_t>(Query(w, 6) % 3); }
float BG_GetDamageRangeScale(Weapon w) { return Query(w, 7) * 0.048f; }

extern "C" MS Weapon Resolve(const char *name, const void *lookup)
{
	calls.wrongArgument |= lookup != lookupAddress;
	return BG_GetWeaponForFullName(name, G_GetWeaponForName_Internal);
}
extern "C" MS void Verify(Weapon w, const char *name) { Scr_VerifyWeaponIndex(w, name); }
extern "C" MS char *Format(const char *fmt, const char *name) { return va(fmt, name); }
extern "C" MS void AddString(scriptInstance_t inst, const char *text) { Scr_AddString(inst, text); }
extern "C" MS int ClipSize(Weapon w) { return BG_GetClipSize(w); }
extern "C" MS int FireTime(Weapon w) { return BG_GetFireTime(w); }
extern "C" MS int ReloadAddTime(Weapon w) { return BG_GetReloadAddTime(w); }
extern "C" MS bool DualWield(Weapon w) { return BG_IsDualWield(w); }
extern "C" MS int FireType(Weapon w) { return BG_GetFireType(w); }
extern "C" MS int Overlay(Weapon w) { return BG_GetOverlayReticle(w); }
extern "C" MS float RangeScale(Weapon w) { return BG_GetDamageRangeScale(w); }

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	variant.weapDef = &def;
	lookupAddress = image + offsets[6];
	scrMemTreePub.mt_buffer = strings;
	*reinterpret_cast<scrMemTreePub_t *>(image + offsets[5]) = scrMemTreePub;
	def.fireSound = "fire";
	def.fireSoundPlayer = "fire player";
	def.pickupSound = "pickup";
	def.pickupSoundPlayer = "pickup player";
	unsigned random = 0xAE3344;
	auto next = [&]() { return random = random * 1664525u + 1013904223u; };
	for (seed = 0; seed < 192; ++seed)
	{
		packed.weaponData = next();
		if (seed % 8 == 0)
			packed.weaponData = 0;
		else if (seed % 8 == 1)
			packed.weaponIdx = 0;
		else if (seed % 8 == 2)
			packed.weaponIdx = 255;
		else if (seed % 8 == 3)
			packed.attachment1 = 0;
		else if (seed % 8 == 4)
			packed.attachment2 = 0;
		else if (seed % 8 == 5)
			packed.attachment3 = 0;
		bg_weaponVariantDefs[packed.weaponIdx] = &variant;
		memcpy(image + offsets[4], bg_weaponVariantDefs, sizeof(bg_weaponVariantDefs));
		def.damage[0] = next();
		def.damage[5] = next();
		def.damageRange[0] = seed * 33.0f;
		def.damageRange[5] = seed * 99.25f;
		def.iExplosionRadius = next();
		def.iStartAmmo = next() % 70;
		def.iMaxAmmo = next() % 200;
		def.fuseTime = next();
		def.offhandSlot = seed % 5;
		def.weapType = static_cast<weapType_t>(seed % 9);
		def.inventoryType = static_cast<weapInventoryType_t>(seed % 3);
		def.ammoCountClipRelative = seed & 4;
		def.bBoltAction = seed & 2;
		def.bClipOnly = seed & 16;
		def.timedDetonation = seed & 32;
		def.bDisallowAtMatchStart = seed & 64;
		def.blocksProne = seed & 8;
		args.count = 1;
		args.strings[0] = 1;
		args.integers[0] = packed.weaponData;
		strcpy(strings + 28, seed & 1 ? "test_mp" : "");
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			calls = {};
			RunScript(binary, methods[i], image + rvas[i]);
			ScriptResult expected = result;
			Calls saved = calls;
			calls = {};
			RunScript(source, methods[i], nullptr);
			if (calls.wrongArgument || memcmp(&calls, &saved, sizeof(calls)) || memcmp(&result, &expected, sizeof(result)))
				return 1000 * (i + 1) + seed;
		}
	}
	return 0;
}
