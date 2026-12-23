// bgame/bg_weapons.cpp (CoDMPServer_PC: bg_weapons.obj)
//
// The weapons: what a player's weapon does during a step of their movement, and the loading of the penetration table
// and of a weapon's file. Store builds.
#ifdef T6_STORE
#define T6_SOURCE "bgame/bg_weapons.cpp"

#include "bgame/bg_weapons_store.h"
#include "database/db_registry.h"
#include "t6_static.h"

#include <emmintrin.h>
#include <string.h>

extern const dvar_t *perk_weapReloadMultiplier;
extern const dvar_t *perk_weapRateMultiplier;
extern const dvar_t *perk_weapSwitchMultiplier;
extern const dvar_t *perk_weapTossMultiplier;
extern const dvar_t *perk_weapEquipmentUseMultiplier;
#ifndef T6_STORE_ZM
extern const dvar_t *perk_weapMeleeMultiplier;
#endif

extern float penetrationDepthTable[NUM_PENETRATE_TYPES][NUM_SURFACE_TYPES];
T6_STATIC bool penetrationDepthTableLoaded T6_AT("", "penetrationDepthTableLoaded");

static bool HasPerk(const unsigned int *perks, int perk)
{
	return (perks[perk >> 5] >> (perk & 31)) & 1;
}

// Inlined.
static bool PM_Weapon_TriggerPullPending(const playerState_s *ps)
{
	return ps->weapFlags & (ps->bRunLeftGun ? PWF_TRIGGER_PENDING_LEFT : PWF_TRIGGER_PENDING);
}

// Back to the idle animation, unless it plays already; inlined.
static void PM_ContinueIdleAnim(playerState_s *ps)
{
	int &anim = ps->bRunLeftGun ? ps->weapAnimLeft : ps->weapAnim;
	if (!(anim & ~WEAPANIM_TOGGLE) || ps->pm_type >= 10)
		return;
	anim = ~anim & WEAPANIM_TOGGLE;
}

// The step's time as a perk speeds it up: to the nearest millisecond a step (B0198). As the Store inlines floorf, a
// time no int holds stays what the conversion makes of it.
static int ScaledMsec(int msec, float multiplier)
{
	float t = (float)msec / multiplier + 0.5f;
	const int whole = _mm_cvttss_si32(_mm_set_ss(t));
	if (whole != (int)0x80000000 && (float)whole != t)
		return whole - (int)(_mm_movemask_ps(_mm_set1_ps(t)) & 1);
	return whole;
}

// 0096A8A0  bg_weapons.cpp:3725
// Store: MP 14064A900, ZM 1406484A0
//
// Takes the step's time off the weapon's timers. Returns 1 when the delayed action (weaponDelay) is due in this step.
int PM_Weapon_WeaponTimeAdjust(pmove_t *pm, pml_t *pml)
{
	playerState_s *ps = pm->ps;
	const bool left = ps->bRunLeftGun;
	int &weaponstate = left ? ps->weaponstateLeft : ps->weaponstate;
	int &weaponTime = left ? ps->weaponTimeLeft : ps->weaponTime;
	int &weaponDelay = left ? ps->weaponDelayLeft : ps->weaponDelay;
	unsigned int &shotCount = left ? ps->weaponShotCountLeft : ps->weaponShotCount;
	const Weapon weapon = left ? BG_GetDualWieldWeapon(ps->weapon) : ps->weapon;
	const WeaponDef *weapDef = BG_GetWeaponDef(weapon);
	const WeaponDef *offHandWeapDef = BG_GetWeaponDef(ps->offHandWeapon);

	if (ps->weaponRestrictKickTime > 0)
	{
		ps->weaponRestrictKickTime -= pml->msec;
		if (ps->weaponRestrictKickTime < 0)
			ps->weaponRestrictKickTime = 0;
	}

	unsigned int perks[2] = {ps->perks[0], ps->perks[1]};
	BG_GetPerks(weapon, perks);
	int msec = pml->msec;
	const int state = weaponstate;
	const dvar_t *mayBeZero = nullptr;  // these two perks' multiplier may be 0: the wait ends in this step
	bool speedUp = false;
	const bool reloading = state >= WEAPONSTATE_RELOAD_FIRST && state <= WEAPONSTATE_RELOAD_LAST;
	const bool firing = (state >= WEAPONSTATE_FIRING && state <= WEAPONSTATE_RECHAMBERING) || state == WEAPONSTATE_CONTINUOUS_FIRE;
	if (reloading && HasPerk(perks, PERK_FAST_RELOAD))
		speedUp = true, mayBeZero = perk_weapReloadMultiplier;
	else if (firing && HasPerk(perks, PERK_RATE_OF_FIRE))
		speedUp = true, mayBeZero = perk_weapRateMultiplier;
	if (speedUp)
	{
		const float multiplier = Dvar_GetFloat(mayBeZero);
		if (multiplier == 0.0f)
			msec = weaponTime >= weaponDelay ? weaponTime : weaponDelay;
		else
			msec = ScaledMsec(msec, multiplier);
	}
	else if (HasPerk(perks, PERK_FAST_WEAPON_SWITCH) && state >= WEAPONSTATE_RAISING && state <= WEAPONSTATE_DROPPING_ALT &&
	         weapDef->offhandSlot != 4)
		msec = ScaledMsec(msec, Dvar_GetFloat(perk_weapSwitchMultiplier));
#ifndef T6_STORE_ZM  // compiled out of the Zombies build
	else if (state == WEAPONSTATE_MELEE_END)
	{
		if (HasPerk(perks, PERK_FAST_MELEE))
			msec = ScaledMsec(msec, Dvar_GetFloat(perk_weapMeleeMultiplier));
	}
#endif
	else if (state >= WEAPONSTATE_OFFHAND_FIRST && state <= WEAPONSTATE_OFFHAND_LAST && offHandWeapDef)
	{
		if (HasPerk(perks, PERK_FAST_TOSS) && offHandWeapDef->offhandSlot != 3)
			msec = ScaledMsec(msec, Dvar_GetFloat(perk_weapTossMultiplier));
		else if (HasPerk(perks, PERK_FAST_EQUIPMENT_USE) && offHandWeapDef->offhandSlot == 3)
			msec = ScaledMsec(msec, Dvar_GetFloat(perk_weapEquipmentUseMultiplier));
	}

	if (weaponTime != 0)
	{
		// what is left of the step when the delay runs out is dropped: B0189
		weaponTime -= msec;
		if (BG_GetFireType(ps->weapon) == WEAPON_FIRETYPE_STACKED && BurstFirePending(ps))
			weaponTime = 0;
		if (weaponTime <= 0)
		{
			if ((weaponstate == WEAPONSTATE_FIRING || weaponstate == WEAPONSTATE_CONTINUOUS_FIRE) && weapon.weaponIdx != 0)
			{
				const int fireType = BG_GetFireType(weapon);
				const bool burst = (fireType >= WEAPON_FIRETYPE_BURSTFIRE2 && fireType <= WEAPON_FIRETYPE_BURSTFIRE5) ||
				                   fireType == WEAPON_FIRETYPE_CHARGESHOT;
				if (burst && !BurstFirePending(ps))
				{
					weaponTime = weapDef->iBurstDelayTime != 0 ? weapDef->iBurstDelayTime : 1;
					PM_ContinueIdleAnim(ps);
					weaponstate = WEAPONSTATE_READY;
					return 0;
				}
			}
			if (PM_Weapon_BurstFireWaitingForTriggerRelease(pm, weapDef, weapon, weaponstate))
			{
				// the Store lets two of the switching states go on; the server holds every one
				weaponTime = weaponstate == WEAPONSTATE_RAISING_ALT || weaponstate == WEAPONSTATE_DROPPING_ALT ? 0 : 1;
				if (weaponstate >= WEAPONSTATE_RELOAD_FIRST && weaponstate <= WEAPONSTATE_RELOAD_LAST)
				{
					weaponTime = 0;
					shotCount = 0;
				}
				else if (weaponstate == WEAPONSTATE_RECHAMBERING)
				{
					PM_Weapon_FinishRechamber(ps);
				}
				else if (weaponstate == WEAPONSTATE_FIRING || weaponstate == WEAPONSTATE_FIRING_LAST ||
				         weaponstate == WEAPONSTATE_CONTINUOUS_FIRE ||
				         (weaponstate >= WEAPONSTATE_MELEE_INIT && weaponstate <= WEAPONSTATE_MELEE_END))
				{
					PM_ContinueIdleAnim(ps);
					weaponstate = WEAPONSTATE_READY;
				}
			}
			else
			{
				const int button = PM_GetWeaponFireButton(ps->weapon, pm, ps->bRunLeftGun);
				if ((!pm->cmd.button_bits.testBit(button) || PM_Weapon_TriggerPullPending(ps)) && !BurstFirePending(ps))
					shotCount = 0;
				weaponTime = 0;
			}
		}
	}

	if (ps->weaponstate >= WEAPONSTATE_DUAL_WIELD_FIRST && ps->weaponstate <= WEAPONSTATE_DUAL_WIELD_LAST)
	{
		const bool rightHeld = pm->cmd.button_bits.testBit(PM_GetWeaponFireButton(ps->weapon, pm, false));
		const bool leftHeld = pm->cmd.button_bits.testBit(PM_GetWeaponFireButton(ps->weapon, pm, true));
		if ((!rightHeld || PM_Weapon_TriggerPullPending(ps)) && !BurstFirePending(ps))
			ps->weaponShotCount = 0;
		ps->bRunLeftGun = !ps->bRunLeftGun;
		if ((!leftHeld || PM_Weapon_TriggerPullPending(ps)) && !BurstFirePending(ps))
			ps->weaponShotCountLeft = 0;
		ps->bRunLeftGun = !ps->bRunLeftGun;
	}

	if (weaponDelay != 0)
	{
		weaponDelay -= msec;
		if (weaponDelay <= 0)
		{
			weaponDelay = 0;
			return 1;
		}
	}
	return 0;
}

// Inlined: what the player holds of that weapon, or null.
static PlayerHeldWeapon *BG_GetHeldWeapon(playerState_s *ps, Weapon weapon)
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

// Inlined: a grenade or a mine.
static bool BG_IsThrown(const WeaponDef *weapDef)
{
	return weapDef->weapType == WEAPTYPE_GRENADE || weapDef->weapType == WEAPTYPE_MINE;
}

// Inlined: starts an animation of both guns, unless the player is dead.
static void PM_StartWeaponAnimBothGuns(playerState_s *ps, int anim)
{
	if (ps->pm_type >= PM_TYPE_DEAD_FIRST)
		return;
	ps->weapAnim = (~ps->weapAnim & WEAPANIM_TOGGLE) | anim;
	ps->weapAnimLeft = (~ps->weapAnimLeft & WEAPANIM_TOGGLE) | anim;
}

// Inlined, from qcommon/com_loadutils.cpp: the text of an info file after its identifier. Com_LoadInfoString_FastFile,
// as the Store has no other way to load one, and the check that a quote or a semicolon doesn't break it.
static const char *Com_LoadInfoString(const char *fileName, const char *fileDesc, const char *ident)
{
	RawFile *rawfile = DB_FindXAssetHeader(ASSET_TYPE_RAWFILE, fileName, true, -1).rawfile;
	if (!rawfile)
		Com_Error(ERR_DROP, "\x15" "Could not load %s file [%s]\n", fileDesc, fileName);
	const char *buffer = rawfile->buffer;
	const size_t identLen = strlen(ident);
	if (strncmp(buffer, ident, identLen))
		Com_Error(ERR_DROP, "\x15" "File [%s] is not a %s file\n", fileName, fileDesc);
	buffer += identLen;
	if (strchr(buffer, '"') || strchr(buffer, ';'))
		Com_Error(ERR_DROP, "\x15" "File [%s] is not a valid %s\n", fileName, fileDesc);
	return buffer;
}

// 00963360  bg_weapons.cpp:228 (140644650)
void BG_LoadPenetrationDepthTable()
{
	if (penetrationDepthTableLoaded)
		return;
	const char *buffer = Com_LoadInfoString("info/bullet_penetration_mp", "bullet penetration table", "BULLET_PEN_TABLE");
	memset(penetrationDepthTable, 0, sizeof(penetrationDepthTable));
	BG_ParsePenetrationDepthTable("small", penetrationDepthTable[PENETRATE_TYPE_SMALL], buffer);
	BG_ParsePenetrationDepthTable("medium", penetrationDepthTable[PENETRATE_TYPE_MEDIUM], buffer);
	BG_ParsePenetrationDepthTable("large", penetrationDepthTable[PENETRATE_TYPE_LARGE], buffer);
	penetrationDepthTableLoaded = true;
}

// 00967EB0  bg_weapons.cpp:351 (1406448B0)
//
// The weapon the hands show. The server falls back to the player's weapon when the offhand one is none; the Store
// returns none.
Weapon BG_GetViewmodelWeaponIndex(const playerState_s *ps)
{
	if ((ps->weapFlags & PWF_USING_OFFHAND) && ps->weaponstate >= WEAPONSTATE_OFFHAND_FIRST &&
	    ps->weaponstate <= WEAPONSTATE_OFFHAND_LAST)
		return ps->offHandWeapon;
	if (ps->weaponstate >= WEAPONSTATE_MELEE_INIT && ps->weaponstate <= WEAPONSTATE_MELEE_END &&
	    !BG_IsUseAsMeleeWeapon(ps->weapon) && ps->weaponstate != WEAPONSTATE_MELEE_END)
		return ps->meleeWeapon;
	return ps->weapon;
}

// 00963900  bg_weapons.cpp:613 (1406449F0)
bool BG_IsUseAsMeleeWeapon(Weapon weapon)
{
	const WeaponDef *weapDef = BG_GetWeaponDef(weapon);
	bool useAsMelee = weapDef->bHasBayonet || weapDef->bUseAsMelee;
	WeaponAttachment *attachments[MAX_WEAPON_ATTACHMENTS];
	BG_GetWeaponAttachments(weapon, attachments);
	for (int i = 0; i < MAX_WEAPON_ATTACHMENTS && attachments[i]; ++i)
		useAsMelee |= attachments[i]->bUseAsMelee;
	return useAsMelee;
}

// 00963BE0  bg_weapons.cpp:1201 (140645F80)
//
// How fast the view settles from the kick of a shot that was charged: slower for every bullet in it.
float BG_GetChargeShotWeaponCenterSpeed(playerState_s *ps, Weapon weapon)
{
	const float centerSpeed = BG_GetADSViewKickCenterSpeed(weapon);
	const float reduction = Dvar_GetFloat(bg_chargeShotCenterSpeedReductionPerBullet);
	const float reduced = centerSpeed - (float)ps->chargeShotLevel * centerSpeed * reduction;
	float chargedSpeed = Dvar_GetFloat(bg_chargeShotMinCenterSpeed);
	if (!(chargedSpeed - reduced >= 0.0f))
		chargedSpeed = reduced;
	return ps->chargeShotLevel > 1 ? chargedSpeed : centerSpeed;
}

// 00968AB0  bg_weapons.cpp:1634 (1406468B0)
int BG_UsingVehicleWeapon(const playerState_s *ps)
{
	return ps && (ps->eFlags & EF_VEHICLE_DRIVER) && Dvar_GetBool(player_disableWeaponsOnVehicle) && ps->vehiclePos < 5;
}

// 009640B0  bg_weapons.cpp:1823 (140646BF0)
void PM_Weapon_FinishRechamber(playerState_s *ps)
{
	const WeaponDef *weapDef = BG_GetWeaponDef(ps->weapon);
	// the idle animation again, unless it plays already. It looks at the gun that is running but always sets the right one's
	const bool idle = !((ps->bRunLeftGun ? ps->weapAnimLeft : ps->weapAnim) & ~WEAPANIM_TOGGLE);
	if (!idle && ps->pm_type < PM_TYPE_DEAD_FIRST)
		ps->weapAnim = ~ps->weapAnim & WEAPANIM_TOGGLE;

	if (PlayerHeldWeapon *held = BG_GetHeldWeapon(ps, ps->weapon))
		held->needsRechamber = false;
	ps->weaponstate = WEAPONSTATE_READY;
	if (weapDef->bBoltAction && weapDef->iShotsBeforeRechamber)
		ps->shotsFiredFromChamber = 0;
	if (BG_GetFireType(ps->weapon) == WEAPON_FIRETYPE_CHARGESHOT)
	{
		ps->weapFlags &= ~(long long)PWF_CHARGING_SHOT;
		ps->chargeShotTimer = 0;
		ps->chargeShotLevel = 0;
	}
}

// 00964480  bg_weapons.cpp:2203 (140647B90)
//
// Whether going from the one weapon to the other only switches between its modes.
int BG_IsAltSwitch(const playerState_s *ps, Weapon lastWeapon, Weapon weapon)
{
	if (!lastWeapon.weaponData || !lastWeapon.weaponIdx || !weapon.weaponData || !weapon.weaponIdx)
		return 0;
	if (weapon.weaponData == BG_GetAltWeapon(lastWeapon).weaponData)
		return 1;
	return BG_GetWeaponDef(lastWeapon)->inventoryType == WEAPINVENTORY_ALTMODE &&
	       ps->lastWeaponAltModeSwitch.weaponData == weapon.weaponData;
}

// 00964D00  bg_weapons.cpp:2571 (1406485A0)
//
// The button that fires that gun. With a gamepad the left trigger fires the left of two guns; with a mouse its left
// button does.
int PM_GetWeaponFireButton(Weapon weapon, pmove_t *pm, bool runLeftGun)
{
	const WeaponDef *weapDef = BG_GetWeaponDef(weapon);
	if (!Dvar_GetBool(tu5_uav_ads_fix) && BG_IsThrown(weapDef) && weapDef->hasDetonator)
		return FIRE_BUTTON_LEFT;
	const bool gamepad = pm->cmd.lastInput == LAST_INPUT_GAMEPAD;
	if (!BG_IsDualWield(weapon))
		return FIRE_BUTTON;
	if (runLeftGun)
		return gamepad ? FIRE_BUTTON_LEFT : FIRE_BUTTON;
	return gamepad ? FIRE_BUTTON : FIRE_BUTTON_LEFT;
}

// 0097AF50's file, bg_weapons_util.cpp:586: inlined. Whether that many shots are all a pull of the trigger gives.
static bool BG_ShotLimitReached(Weapon weapon, int weaponShotCount)
{
	switch (BG_GetFireType(weapon))
	{
	case WEAPON_FIRETYPE_SINGLESHOT:
	case WEAPON_FIRETYPE_CHARGESHOT:
		return weaponShotCount >= 1;
	case WEAPON_FIRETYPE_BURSTFIRE2:
		return weaponShotCount >= 2;
	case WEAPON_FIRETYPE_BURSTFIRE3:
		return weaponShotCount >= 3;
	case WEAPON_FIRETYPE_BURSTFIRE4:
		return weaponShotCount >= 4;
	case WEAPON_FIRETYPE_BURSTFIRE5:
		return weaponShotCount >= 5;
	default:
		return false;
	}
}

// 00965300  bg_weapons.cpp:3534 (14064A560)
//
// The dvar and the weapon's own count of stacked rounds are not in the server, which compares a charged shot's count
// with chargeShotLevel here instead.
bool ShotLimitReached(playerState_s *ps, Weapon weapon)
{
	const unsigned int &shotCount = ps->bRunLeftGun ? ps->weaponShotCountLeft : ps->weaponShotCount;
	if (BG_GetFireType(ps->weapon) == WEAPON_FIRETYPE_STACKED)
	{
		const unsigned int limit = Dvar_GetBool(tu12_zm_stack_fire_fix) ? BG_GetWeaponDef(weapon)->stackFire
		                                                                : (unsigned int)BG_GetClipSize(ps->weapon);
		return shotCount >= limit;
	}
	return BG_ShotLimitReached(weapon, shotCount);
}

// 009653A0  bg_weapons.cpp:3568 (14064A6D0)
//
// Whether shots of a started burst are still to come: some fired, not all, and rounds left.
bool BurstFirePending(playerState_s *ps)
{
	const Weapon weapon = ps->bRunLeftGun ? BG_GetDualWieldWeapon(ps->weapon) : ps->weapon;
	if (!weapon.weaponIdx)
		return false;
	const weapFireType_t fireType = BG_GetFireType(weapon);
	if (fireType == WEAPON_FIRETYPE_FULLAUTO || fireType == WEAPON_FIRETYPE_MINIGUN || fireType == WEAPON_FIRETYPE_JETGUN)
		return false;
	if (!(ps->bRunLeftGun ? ps->weaponShotCountLeft : ps->weaponShotCount))
		return false;
	if (!BG_GetAmmoNotInClip(ps, weapon) && !BG_GetAmmoInClip(ps, weapon))
		return false;
	return !ShotLimitReached(ps, weapon);
}

// 0096A750  bg_weapons.cpp:3674 (14064A7D0)
bool PM_Weapon_BurstFireWaitingForTriggerRelease(pmove_t *pm, const WeaponDef *weapDef, Weapon weapon, int weaponstate)
{
	playerState_s *ps = pm->ps;
	if (weaponstate >= WEAPONSTATE_OFFHAND_FIRST && weaponstate <= WEAPONSTATE_OFFHAND_LAST)
		return false;
	if (weaponstate >= WEAPONSTATE_CRAWL_IN && weaponstate <= WEAPONSTATE_CRAWL_LEFT)
		return false;
	if (ps->weapFlags & PWF_IGNORE_TRIGGER_RELEASE)
		return false;
	const bool allShotsFired = !PM_Weapon_TriggerPullPending(ps) && ShotLimitReached(ps, weapon);
	const bool heldThrow = BG_IsThrown(weapDef) && weapDef->holdButtonToThrow;
	if (!allShotsFired && !heldThrow)
		return false;
	if (!pm->cmd.button_bits.testBit(PM_GetWeaponFireButton(ps->weapon, pm, ps->bRunLeftGun)))
		return false;
	if (ps->weapon.weaponData != pm->cmd.weapon.weaponData &&
	    (!BG_IsAltSwitch(ps, ps->weapon, pm->cmd.weapon) || !BG_IsAltWeaponDisableSwitching(ps->weapon)))
		return false;
	return PM_WeaponAmmoAvailable(ps) || weapDef->unlimitedAmmo;
}

// 0096B9B0  bg_weapons.cpp:4546 (14064BEC0)
bool PM_Weapon_IsHoldingGrenade(pmove_t *pm)
{
	const playerState_s *ps = pm->ps;
	if (!ps->weapon.weaponIdx)
		return false;
	const WeaponDef *weapDef = BG_GetWeaponDef(ps->weapon);
	if (!BG_IsThrown(weapDef) || weapDef->holdButtonToThrow)
		return false;
	return pm->cmd.button_bits.testBit(PM_GetWeaponFireButton(ps->weapon, pm, false));
}

// 00966A40  bg_weapons.cpp:6483 (14064E8E0)
void Crawl_State_Out(playerState_s *ps, int tryingToFire)
{
	const WeaponDef *weapDef = BG_GetWeaponDef(ps->weapon);
	ps->weaponstate = WEAPONSTATE_CRAWL_OUT;
	ps->weaponTime = tryingToFire ? weapDef->crawlOutFireTime : weapDef->crawlOutTime;
	ps->weaponDelay = 0;
	PM_StartWeaponAnimBothGuns(ps, PM_WeaponClipEmpty(ps) ? WEAP_CRAWL_EMPTY_OUT : WEAP_CRAWL_OUT);
}

// 009679F0  bg_weapons.cpp:8259 (140651980)
//
// A weapon from its file; the default weapon under that name when it has none.
WeaponVariantDef *BG_LoadWeaponVariantDef_LoadObj(const char *name)
{
	if (!*name)
		return nullptr;
	WeaponVariantDef *weapVariantDef = BG_LoadWeaponVariantDefInternal("mp", name, "_mp");
	if (weapVariantDef)
		return weapVariantDef;
	weapVariantDef = BG_LoadWeaponVariantDefInternal("mp", "defaultweapon_mp", "_mp");
	if (!weapVariantDef)
		Com_Error(ERR_DROP, "\x15" "BG_LoadWeaponVariantDef: Could not find default weapon");
	SetConfigString((char **)&weapVariantDef->szInternalName, name);
	return weapVariantDef;
}

// 00967E80  bg_weapons.cpp:8571 (140651C70)
int BG_WeaponUsedOnVehicle(int eFlags)
{
	return (eFlags & EF_VEHICLE_DRIVER) && !Dvar_GetBool(player_disableWeaponsOnVehicle);
}
#endif
