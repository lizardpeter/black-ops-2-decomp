// bgame/bg_weapons.h, bg_weapons_ammo.h, bg_weapons_attachment.h, bg_weapons_load_obj.h: the weapon code's own
// declarations, Store x64 layout.
#pragma once
#include "bgame/bg_collision_store.h"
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
	WEAPON_RELOAD_START = 0xD,
	WEAPON_RELOAD_END = 0xF,
	WEAPONSTATE_OFFHAND_PREPARE = 0x17,
	WEAPONSTATE_OFFHAND_DETONATE = 0x19,
	WEAPONSTATE_OFFHAND_START = 0x18,    // as PM_Weapon_OffHandStart leaves it
	WEAPONSTATE_OFFHAND_HOLDUSE = 0x1B,  // as PM_Weapon_OffHand_HoldUse leaves it
	WEAPONSTATE_OFFHAND_END = 0x1D,      // as PM_Weapon_OffHandEnd leaves it
	WEAPONSTATE_RIOTSHIELD_PREPARE = 0x1E,
	WEAPONSTATE_SPRINT_IN = 0x24,
	WEAPONSTATE_SPRINT_OUT = 0x26,
	WEAPONSTATE_SPRINT_LAST = 0x26,      // 0x1E to 0x26: the riot shield, detonating and sprinting
	WEAPONSTATE_DTP_LOOP = 0x32,
	WEAPONSTATE_DTP_FIRST = 0x31,        // 0x31 to 0x33: diving to prone
	WEAPONSTATE_DTP_LAST = 0x33,
	WEAPONSTATE_CRAWL_IN = 0x3B,  // 0x3B to 0x3F: starting to crawl and crawling each way
	WEAPONSTATE_CRAWL_FORWARD = 0x3C,
	WEAPONSTATE_CRAWL_LEFT = 0x3F,
	WEAPONSTATE_CRAWL_OUT = 0x40,

	// playerState_s.weapAnim without its toggle bit (weapAnimNumber_t)
	WEAP_FORCE_IDLE = 0x1,
	WEAP_ATTACK = 0x2,
	WEAP_DROP = 0xE,
	WEAP_QUICK_RAISE = 0x1A,
	WEAP_EMPTY_RAISE = 0x1C,
	WEAP_ALTSWITCHTO = 0x18,
	WEAP_SPRINT_IN = 0x1D,
	WEAP_SPRINT_OUT = 0x1F,
	WEAP_SPRINT_EMPTY_IN = 0x20,
	WEAP_SPRINT_EMPTY_OUT = 0x22,
	WEAP_HOLD_FIRE = 0x29,
	WEAP_DETONATE = 0x2A,
	WEAP_DTP_LOOP = 0x30,
	WEAP_DTP_EMPTY_LOOP = 0x33,
	WEAP_CRAWL_IN = 0x38,
	WEAP_CRAWL_OUT = 0x3D,
	WEAP_CRAWL_EMPTY_IN = 0x3E,
	WEAP_CRAWL_EMPTY_OUT = 0x43,

	// playerState_s.weapFlags; the names are descriptive
	PWF_USING_OFFHAND = 0x2,
	PWF_IGNORE_TRIGGER_RELEASE = 0x40000,  // PM_Weapon_BurstFireWaitingForTriggerRelease waits for nothing while it is set
	PWF_OFFHAND_ENDED_UNARMED = 0x100000,
	PWF_CHARGING_SHOT = 0x4000000,

	// usercmd_s.button_bits; the names are descriptive
	FIRE_BUTTON = 0,
	OFFHAND_BUTTON_FIRST = 14,   // 14 and 15: throwing either kind of grenade
	OFFHAND_BUTTON_LAST = 15,
	FIRE_BUTTON_LEFT = 24,       // the other trigger
	SMOKE_COLOR_1_BUTTON = 30,
	SMOKE_COLOR_2_BUTTON = 31,
	SMOKE_COLOR_4_BUTTON = 32,
	SMOKE_COLOR_3_BUTTON = 33,
	OFFHAND_CANCEL_BUTTON = 49,

	SMOKE_COLOR_1 = 0x31,        // playerState_s.smokeColorIndex: the characters '1' to '4', '7' for none chosen
	SMOKE_COLOR_2 = 0x32,
	SMOKE_COLOR_3 = 0x33,
	SMOKE_COLOR_4 = 0x34,
	SMOKE_COLOR_NONE = 0x37,

	OFFHAND_CLASS_FRAG_GRENADE = 1,   // WeaponDef.offhandClass (OffhandClass)
	OFFHAND_CLASS_SMOKE_GRENADE = 2,
	OFFHAND_CLASS_FLASH_GRENADE = 3,
	OFFHAND_CLASS_GEAR = 4,
	OFFHAND_SLOT_EQUIPMENT = 3,
	PLAYER_OFFHAND_SECONDARY_SMOKE = 0,
	PLAYER_OFFHAND_SECONDARY_FLASH = 1,
	PERK_SCAVENGER = 0x35,
	PERK_SPRINTRECOVERY = 0x39,
	EV_NOAMMO = 0xD,
	EV_RESET_ADS = 0x11,
	EV_SCOPE_ZOOM = 0xDB,
	EV_RELOAD_ADDAMMO = 0x17,
	EV_PREP_OFFHAND = 0x2F,
	EV_PREP_RIOTSHIELD = 0x32,
	EV_DETONATE = 0x6C,
	EV_CANNOTPLANT = 0xD5,            // entity_event_t
	PMF_PRONE = 0x1,                  // playerState_s.pm_flags
	PMF_THROWING = 0x200,             // descriptive: PM_Weapon_OffHandEnd clears it

	WEAPON_FILE_BUFFER_SIZE = 0x5000,

	PM_TYPE_DEAD_FIRST = 10,  // playerState_s.pm_type: from here on the weapon's animations stand still (descriptive)
};

// Inlined: what the player holds of that weapon, or null.
inline const PlayerHeldWeapon *BG_GetHeldWeaponConst(const playerState_s *ps, Weapon weapon)
{
	if (!weapon.weaponData || !weapon.weaponIdx)
		return nullptr;
	for (int i = 0; i < NUM_HELD_WEAPONS; ++i)
	{
		if (ps->heldWeapons[i].weapon.weaponData == weapon.weaponData)
			return &ps->heldWeapons[i];
	}
	return nullptr;
}

enum scriptAnimEventTypes_t : int
{
	ANIM_ET_FIREWEAPON = 2,
	ANIM_ET_DROPWEAPON = 5,
	ANIM_ET_RAISEWEAPON = 6,
	ANIM_ET_PRIME_GRENADE = 0x24,
};

// A flame thrower's stream and effects. Only what the weapon loader looks at.
struct Material;
struct flameTable
{
	unsigned char unknown0[0x1B0];  // flameVar_* ..
	const char *name;
	Material *fire;
	Material *smoke;
	Material *heat;
	Material *drips;
	Material *streamFuel;
	Material *streamFuel2;
	Material *streamFlame;
	Material *streamFlame2;
	const char *flameOffLoopSound;
	const char *flameIgniteSound;
	const char *flameOnLoopSound;
	const char *flameCooldownSound;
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

// bg_mantle.cpp
bool Mantle_IsWeaponEquipped(const playerState_s *ps);

// bg_weapons.cpp
struct BulletFireParams
{
	int weaponEntIndex;
	int ignoreEntIndex;
	float damageMultiplier;
	int methodOfDeath;
	vec3_t origStart;
	vec3_t start;
	vec3_t end;
	vec3_t dir;
};
static_assert(sizeof(BulletFireParams) == 0x40, "BulletFireParams");
static_assert(__builtin_offsetof(BulletFireParams, ignoreEntIndex) == 4, "BulletFireParams.ignoreEntIndex");
static_assert(__builtin_offsetof(BulletFireParams, start) == 0x1C, "BulletFireParams.start");
static_assert(__builtin_offsetof(BulletFireParams, dir) == 0x34, "BulletFireParams.dir");

struct BulletTraceResults
{
	trace_t trace;
	struct gentity_t *hitEnt;
	vec3_t hitPos;
	bool ignoreHitEnt;
	int depthSurfaceType;
};
static_assert(sizeof(BulletTraceResults) == 0x60, "BulletTraceResults");
static_assert(__builtin_offsetof(BulletTraceResults, hitPos) == 0x48, "BulletTraceResults.hitPos");

void BG_StringCopy(unsigned char *member, const char *keyValue);
bool BG_AdvanceTrace(BulletFireParams *bp, BulletTraceResults *br, float dist);
int BG_PlayerWeaponQuickReload(const playerState_s *ps, Weapon weapon);
Weapon BG_GetFirstAvailableOffhand(const playerState_s *ps, int offhandSlot);
void BG_TakeHeldWeapon(playerState_s *ps, Weapon weapon);
int BG_UsingVariableZoomWeapon(const playerState_s *ps);
int PM_GetWeaponOnVehicleReloadTime(playerState_s *ps);
bool BG_IsQuickSwitch(Weapon oldWeapon, Weapon newWeapon, int weaponState);
float BG_GetWeaponIdleSpeed(const playerState_s *ps);
void BG_IncrementWeaponMovementIdleTime(const playerState_s *ps, float frametime, int *weaponIdleTime);

bool ShouldFireChargeShotWeapon(playerState_s *ps, pmove_t *pm);
bool BG_PlayerWeaponOverheating(const playerState_s *ps, Weapon weapon);
float BG_PlayerWeaponOverheatPercent(const playerState_s *ps, Weapon weapon);
void BG_PlayerWeaponOverheatUpdate(playerState_s *ps, Weapon weapon, float amount);
int BG_WeaponUsedOnVehicle(int eFlags);
int BG_UsingVehicleWeapon(const playerState_s *ps);
const char *BG_GetWeaponTypeName(weapType_t type);
const char *BG_GetWeaponClassName(weapClass_t weaponClass);
const char *BG_GetWeaponInventoryTypeName(weapInventoryType_t type);
char *BG_GetWeaponName(Weapon weapon, char *name, unsigned size);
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
bool PM_WeaponAllowPlant(pmove_t *pm, Weapon weapon, bool predict);
bool PM_IsAdsAllowed(pmove_t *pm, pml_t *pml);
void PM_UpdateAimDownSightFlag(pmove_t *pm, pml_t *pml);
void PM_UpdateScopeZoom(pmove_t *pm, pml_t *pml);
void BG_SwitchWeaponsIfEmpty(playerState_s *ps);
int PM_Weapon_AllowReload(playerState_s *ps);
void BG_CalcVehicleTurretWeaponPosOffset(float positionFrac, const WeaponDef *weapDef, vec3_t &outOffset);
void PM_Weapon_MeleeEnd(playerState_s *ps, int leftGun);
void PM_Weapon_CheckForDeployRiotshield(pmove_t *pm, pml_t *pml);
void PM_Weapon_OffHandPrepare(pmove_t *pm, pml_t *pml);
void PM_Weapon_CheckForGrenadeThrowCancel(pmove_t *pm);
void PM_Detonate(playerState_s *ps, int delayedAction);
void Sprint_State_Raise(playerState_s *ps);
void Sprint_State_Drop(playerState_s *ps);
void Dtp_State_Loop(playerState_s *ps);
bool Crawl_Set_Direction(pmove_t *pm, int delayedAction);
void PM_Weapon_OffHandStart(pmove_t *pm, pml_t *pml);
void PM_Weapon_OffHandEnd(playerState_s *ps);
void PM_Weapon_OffHand_HoldUse(pmove_t *pm, pml_t *pml);
int PM_Weapon_ShouldBeFiring(pmove_t *pm, int delayedAction, bool checkOnly, bool runLeftGun);
void PM_Weapon_CheckForProne(pmove_t *pm);
void Crawl_State_In(playerState_s *ps);
void Crawl_State_Out(playerState_s *ps, int tryingToFire);

// bg_animation.cpp, bg_dtp.cpp
int BG_AnimScriptEvent(pmove_t *pm, scriptAnimEventTypes_t event, int isContinue, int force, unsigned int *holdrand);
int Dtp_CanMove(pmove_t *pm);

// bg_weapons_ammo.cpp
void BG_SetupWeaponAttachmentsAmmoIndexes(Weapon weapon, WeaponDef *weapDef, WeaponVariantDef *weapVarDef);
void BG_SetupWeaponAttachmentsClipIndexes(Weapon weapon, WeaponDef *weapDef, WeaponVariantDef *weapVarDef);
const Weapon BG_GetWeaponForAmmoClip(Weapon weapon);
const Weapon BG_GetWeaponForAmmoPool(Weapon weapon);
int BG_GetAmmoPlayerMax(const playerState_s *ps, Weapon weapon, Weapon weaponToSkip);
int BG_GetMaxPickupableAmmo(const playerState_s *ps, Weapon weapon);
int BG_GetTotalAmmoReserve(const playerState_s *ps, Weapon weapon);
int BG_WeaponAmmo(const playerState_s *ps, Weapon weapon);
void PM_ReloadClip(playerState_s *ps);
int PM_WeaponUseAmmo(playerState_s *ps, Weapon weapon, int amount);
int BG_GetClipSize(Weapon weapon);
int PM_WeaponAmmoAvailable(playerState_s *ps);
void BG_ClearWeaponDefAmmo();  // inlined in the Store
int BG_GetAmmoInClip(const playerState_s *ps, Weapon weapon);     // inlined
int BG_GetAmmoNotInClip(const playerState_s *ps, Weapon weapon);  // inlined
int PM_WeaponClipEmpty(playerState_s *ps);                        // inlined

// bg_weapons_util.cpp
enum eAttachmentOverrideEffects
{
	ATTACHMENT_OVERRIDE_EFFECT_VIEW_FLASH,
	ATTACHMENT_OVERRIDE_EFFECT_WORLD_FLASH,
	NUM_ATTACHMENT_OVERRIDE_EFFECTS
};

enum eAttachmentOverrideSounds
{
	ATTACHMENT_OVERRIDE_SOUND_FIRE,
	ATTACHMENT_OVERRIDE_SOUND_FIRE_PLAYER,
	ATTACHMENT_OVERRIDE_SOUND_FIRE_LOOP,
	ATTACHMENT_OVERRIDE_SOUND_FIRE_LOOP_PLAYER,
	ATTACHMENT_OVERRIDE_SOUND_FIRE_LOOP_END,
	ATTACHMENT_OVERRIDE_SOUND_FIRE_LOOP_END_PLAYER,
	ATTACHMENT_OVERRIDE_SOUND_FIRE_START,
	ATTACHMENT_OVERRIDE_SOUND_FIRE_STOP,
	ATTACHMENT_OVERRIDE_SOUND_FIRE_START_PLAYER,
	ATTACHMENT_OVERRIDE_SOUND_FIRE_STOP_PLAYER,
	ATTACHMENT_OVERRIDE_SOUND_FIRE_LAST,
	ATTACHMENT_OVERRIDE_SOUND_FIRE_LAST_PLAYER,
	NUM_ATTACHMENT_OVERRIDE_SOUNDS
};

TracerDef *BG_TracerType(Weapon weapon, bool friendly);
void BG_GetAttachmentAnimationOverrideMask(Weapon weapon, int (*overrideMask)[3]);
void BG_GetADSDofStartEnd(Weapon weapon, float *start, float *end);
unsigned int BG_GetOverriddenSound(Weapon weapon, const WeaponVariantDef *variant, eAttachmentOverrideSounds sound,
                                   const char *defaultSound);
const FxEffectDef *BG_GetOverriddenEffect(Weapon weapon, const WeaponVariantDef *variant, eAttachmentOverrideEffects effect,
                                          const FxEffectDef *defaultEffect);
void BG_GetLeftHandIK(Weapon weapon, const float **offset, const float **rotation);
void BG_GetLeftHandProneIK(Weapon weapon, const float **offset, const float **rotation);
bool BG_IsSharedAmmo(Weapon weapon);
bool BG_IsSegmentedReload(Weapon weapon);
float BG_GetMMSMaxDist(Weapon weapon);
bool BG_IsAltWeaponAdsOnly(Weapon weapon);
void BG_GetADSTransTimeScales(Weapon weapon, float &inScale, float &outScale);
int BG_GetFirstRaiseTime(Weapon weapon);
int BG_GetAltDropTime(Weapon weapon);
int BG_GetReloadAmmoAdd(Weapon weapon);
int BG_GetReloadStartAdd(Weapon weapon);
Material *BG_GetOverlayMaterial(Weapon weapon);
bool BG_IsBaseWeaponAttachmentDisabled(Weapon weapon);
bool BG_IsBaseWeaponClipAttachmentDisabled(Weapon weapon);
XModel *BG_GetClipWorldModel(Weapon weapon);
eAttachment BG_IsOverridingBaseWeaponAttachmentOffsets(Weapon weapon);
enum weapOverlayReticle_t : int;
weapOverlayReticle_t BG_GetOverlayReticle(Weapon weapon);
bool BG_IsLaserSight(Weapon weapon);
enum { PERK_COUNT = 63 };
unsigned int BG_GetPerkIndexForName(const char *perkName);
const char *BG_GetPerkNameForIndex(unsigned int perkIndex);
bool BG_WeaponHasPerk(Weapon weapon, unsigned int perkIndex);  // bg_perks.cpp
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
bool BG_LoadWeaponFile(const char *szFileName, char *szBuffer);
void BG_ClearWeaponDefInternal();                // inlined
void BG_LoadWeaponMergeSupport(bool isMpMap);    // inlined

#endif
