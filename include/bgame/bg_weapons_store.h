// bgame/bg_weapons.h, bg_weapons_ammo.h, bg_weapons_attachment.h, bg_weapons_load_obj.h: the weapon code's own
// declarations, Store x64 layout.
#pragma once
#include "bgame/bg_pmove_store.h"
#include "bgame/bg_public.h"
#include "qcommon/qcommon.h"
#include "universal/dvar.h"

#ifdef T6_STORE

enum
{
	NUM_HELD_WEAPONS = 15,  // playerState_s.heldWeapons, ammoNotInClip, ammoInClip
	MAX_WEAPON_ATTACHMENTS = 3,
	NUM_SURFACE_TYPES = 0x20,
	NUM_PENETRATE_TYPES = 4,

	// playerState_s.weaponstate, further states (see bg_pmove_store.h)
	WEAPONSTATE_CRAWL_IN = 0x3B,  // 0x3B to 0x3F: starting to crawl and crawling each way
	WEAPONSTATE_CRAWL_LEFT = 0x3F,
	WEAPONSTATE_CRAWL_OUT = 0x40,

	// playerState_s.weapAnim without its toggle bit (weapAnimNumber_t)
	WEAP_CRAWL_OUT = 0x3D,
	WEAP_CRAWL_EMPTY_OUT = 0x43,

	// playerState_s.weapFlags; the names are descriptive
	PWF_USING_OFFHAND = 0x2,
	PWF_IGNORE_TRIGGER_RELEASE = 0x40000,  // PM_Weapon_BurstFireWaitingForTriggerRelease waits for nothing while it is set
	PWF_CHARGING_SHOT = 0x4000000,

	FIRE_BUTTON = 0,        // usercmd_s.button_bits
	FIRE_BUTTON_LEFT = 24,  // the other trigger

	PM_TYPE_DEAD_FIRST = 10,  // playerState_s.pm_type: from here on the weapon's animations stand still (descriptive)
};

// A flame thrower's stream and effects. Only what the weapon loader looks at.
struct flameTable
{
	unsigned char unknown0[0x1B0];  // flameVar_* ..
	const char *name;
	unsigned char unknown1B8[0x218 - 0x1B8];
};
static_assert(__builtin_offsetof(flameTable, name) == 0x1B0, "flameTable.name (Store)");  // 14065764A
static_assert(sizeof(flameTable) == 0x218, "flameTable (Store)");                         // 1406572C0 allocates it

// Finds a weapon by its variant's name: sorted by hash, then searched.
struct WeaponVariantDefHash
{
	int hash;
	int index;
	void Set(int variantIndex);
};
static_assert(sizeof(WeaponVariantDefHash) == 8, "WeaponVariantDefHash");

extern const dvar_t *player_disableWeaponsOnVehicle;
extern const dvar_t *tu5_uav_ads_fix;
extern const dvar_t *tu12_zm_stack_fire_fix;
extern const dvar_t *bg_chargeShotCenterSpeedReductionPerBullet;
extern const dvar_t *bg_chargeShotMinCenterSpeed;
extern const dvar_t *player_clipSizeMultiplier;

// universal/com_memory.cpp
void *Hunk_AllocLowAlign(int size, int alignment);

// bg_weapons.cpp
int BG_WeaponUsedOnVehicle(int eFlags);
int BG_UsingVehicleWeapon(const playerState_s *ps);
Weapon BG_GetViewmodelWeaponIndex(const playerState_s *ps);
bool BG_IsUseAsMeleeWeapon(Weapon weapon);
float BG_GetChargeShotWeaponCenterSpeed(playerState_s *ps, Weapon weapon);  // const in the server
int BG_IsAltSwitch(const playerState_s *ps, Weapon lastWeapon, Weapon weapon);
bool ShotLimitReached(playerState_s *ps, Weapon weapon);
void BG_ParsePenetrationDepthTable(const char *penetrateType, float *table, const char *buffer);
void BG_LoadPenetrationDepthTable();
WeaponVariantDef *BG_LoadWeaponVariantDef_LoadObj(const char *name);
int PM_GetWeaponFireButton(Weapon weapon, pmove_t *pm, bool runLeftGun);
void PM_Weapon_FinishRechamber(playerState_s *ps);
bool BurstFirePending(playerState_s *ps);
bool PM_Weapon_BurstFireWaitingForTriggerRelease(pmove_t *pm, const WeaponDef *weapDef, Weapon weapon, int weaponstate);
bool PM_Weapon_IsHoldingGrenade(pmove_t *pm);
void Crawl_State_Out(playerState_s *ps, int tryingToFire);

// bg_weapons_ammo.cpp
const Weapon BG_GetWeaponForAmmoClip(Weapon weapon);
const Weapon BG_GetWeaponForAmmoPool(Weapon weapon);
int BG_GetClipSize(Weapon weapon);
int PM_WeaponAmmoAvailable(playerState_s *ps);
void BG_ClearWeaponDefAmmo();  // inlined in the Store
int BG_GetAmmoInClip(const playerState_s *ps, Weapon weapon);     // inlined
int BG_GetAmmoNotInClip(const playerState_s *ps, Weapon weapon);  // inlined
int PM_WeaponClipEmpty(playerState_s *ps);                        // inlined

// bg_weapons_util.cpp
bool BG_IsDualWield(Weapon weapon);
Weapon BG_GetDualWieldWeapon(Weapon weapon);
bool BG_IsAltWeaponDisableSwitching(Weapon weapon);
void BG_GetPerks(Weapon weapon, unsigned int *perks);

// bg_weapons_def.cpp, bg_attachments_load_obj.cpp, bg_animation.cpp
void BG_ClearWeaponDef();
WeaponAttachment *BG_LoadDefaultWeaponAttachment();
void BG_InitWeaponStrings();

// bg_weapons_load_obj.cpp
WeaponVariantDef *BG_LoadDefaultWeaponVariantDef();
WeaponVariantDef *BG_LoadWeaponVariantDefInternal(const char *folder, const char *name, const char *postfix);
void BG_LoadPlayerAnimTypes();
void SetConfigString(char **ppszConfigString, const char *pszKeyValue);
void BG_CheckWeaponDamageRanges(WeaponVariantDef *weapVariantDef);
flameTable *BG_GetFlameTable(const char *folder, const char *name);
flameTable *BG_LoadFlameTableInternal(const char *folder, const char *name);
void BG_ClearWeaponDefInternal();                // inlined
void BG_LoadWeaponMergeSupport(bool isMpMap);    // inlined

#endif
