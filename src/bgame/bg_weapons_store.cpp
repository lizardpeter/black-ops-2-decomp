// bgame/bg_weapons.cpp (CoDMPServer_PC: bg_weapons.obj)
//
// The weapons: what a player's weapon does during a step of their movement, and the loading of the penetration table
// and of a weapon's file. Store builds.
#ifdef T6_STORE
#define T6_SOURCE "bgame/bg_weapons.cpp"

#include "bgame/bg_weapons_store.h"
#include "bgame/bg_vehicle_store.h"
#include <math.h>
#include "database/db_registry.h"
#include "t6_static.h"

#include <emmintrin.h>
#include <string.h>

extern const dvar_t *perk_sprintRecoveryMultiplier;
extern const dvar_t *perk_weapReloadMultiplier;
extern const dvar_t *perk_weapRateMultiplier;
extern const dvar_t *perk_weapSwitchMultiplier;
extern const dvar_t *perk_weapTossMultiplier;
extern const dvar_t *perk_weapEquipmentUseMultiplier;
#ifndef T6_STORE_ZM
extern const dvar_t *perk_weapMeleeMultiplier;
#endif

extern const dvar_t *bg_chargeShotFireWhenQueueReachesMax;
extern const dvar_t *bg_chargeShotMaxBulletsInQueue;
extern const dvar_t *bg_chargeShotAutoFireDelay;
extern const dvar_t *bg_chargeShotQueueTime;
extern const dvar_t *tu12_zm_stop_firing_when_overheated;

extern const dvar_t *bg_weaponOffscreenReloadScale;
extern float penetrationDepthTable[NUM_PENETRATE_TYPES][NUM_SURFACE_TYPES];
enum
{
	ENTITYNUM_NONE = 0x3FF,
};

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

static PlayerHeldWeapon *BG_GetHeldWeapon(playerState_s *ps, Weapon weapon)
{
	return const_cast<PlayerHeldWeapon *>(BG_GetHeldWeaponConst(ps, weapon));
}

// 009631D0  bg_weapons.cpp:197 (1401250D0), folded with other string-copy callbacks.
// B0530: the callback takes no destination size.
void BG_StringCopy(unsigned char *member, const char *keyValue)
{
	do
	{
		*member++ = (unsigned char)*keyValue;
	} while (*keyValue++);
}

// 00963400  bg_weapons.cpp:248 (140644790)
bool BG_AdvanceTrace(BulletFireParams *bp, BulletTraceResults *br, float dist)
{
	// Trace_GetEntityHitId: dynamic models, brushes and glass all use the world entity.
	const trace_t &trace = br->trace;
	enum { WORLD = 0x3FE };
	if (trace.hitType >= 2 && trace.hitType <= 4)
		bp->ignoreEntIndex = WORLD;
	else
		bp->ignoreEntIndex = trace.hitType == 1 ? trace.hitId : ENTITYNUM_NONE;

	if (bp->ignoreEntIndex != WORLD || !(dist > 0.0f))
	{
		bp->start = br->hitPos;
		return true;
	}

	const float dot = bp->dir.y * trace.normal[1] + bp->dir.x * trace.normal[0] + bp->dir.z * trace.normal[2];
	const bool grazing = dot > -0.125f;
	const float advance = grazing ? dist * 8.0f : (-1.0f / dot) * dist;
	for (int i = 0; i < 3; ++i)
		bp->start[i] = bp->dir[i] * advance + br->hitPos[i];
	return !grazing;
}

// 00963170  bg_weapons.h:566 (140644470)
int BG_PlayerWeaponQuickReload(const playerState_s *ps, Weapon weapon)
{
	const PlayerHeldWeapon *held = BG_GetHeldWeaponConst(ps, weapon);
	return held && held->quickReload && BG_IsDualMag(weapon);
}

// 0096ECB0  bg_weapons.cpp:381 (140644930)
Weapon BG_GetFirstAvailableOffhand(const playerState_s *ps, int offhandSlot)
{
	enum { LETHAL = 1, TACTICAL = 2, EQUIPMENT = 3 };
#ifndef T6_STORE_ZM
	int skip = offhandSlot == TACTICAL ? 1 : 0;
#endif
	for (const PlayerHeldWeapon &held : ps->heldWeapons)
	{
		const Weapon weapon = held.weapon;
		if (!weapon.weaponIdx)
			continue;
		const WeaponDef *def = BG_GetWeaponDef(weapon);
		if (def->offhandSlot < LETHAL || def->offhandSlot > EQUIPMENT)
			continue;
#ifdef T6_STORE_ZM
		if (offhandSlot != def->offhandSlot)
			continue;
#else
		// B0531: MP selects by order, even if the slot numbers differ.
		if (skip)
		{
			--skip;
			continue;
		}
#endif
		if (BG_WeaponAmmo(ps, weapon) > 0 || def->hasDetonator || (offhandSlot == LETHAL && ps->throwBackGrenadeTimeLeft > 0))
			return weapon;
		break;
	}
	return Weapon{};
}

// 00963960  bg_weapons.cpp:635 (140644AC0)
void BG_TakeHeldWeapon(playerState_s *ps, Weapon weapon)
{
	// B0533: clear the first matching clip and pool but every duplicate weapon entry.
	const Weapon clip = BG_GetWeaponForAmmoClip(weapon);
	for (int i = 0; i < NUM_HELD_WEAPONS; ++i)
	{
		if (ps->heldWeapons[i].weapon.weaponData == clip.weaponData)
		{
			ps->ammoInClip[i].count = 0;
			break;
		}
	}
	const Weapon pool = BG_GetWeaponForAmmoPool(weapon);
	for (int i = 0; i < NUM_HELD_WEAPONS; ++i)
	{
		if (ps->heldWeapons[i].weapon.weaponData == pool.weaponData)
		{
			ps->ammoNotInClip[i].count = 0;
			break;
		}
	}
	for (PlayerHeldWeapon &held : ps->heldWeapons)
		if (held.weapon.weaponData == weapon.weaponData)
			held.weapon.weaponData = 0;
}

// 00963E80  bg_weapons.cpp:1695 (140646920)
int BG_UsingVariableZoomWeapon(const playerState_s *ps)
{
	const WeaponVariantDef *variant = BG_GetWeaponVariantDef(ps->weapon);
	if (!variant)
		return 0;
	float fov1 = variant->fAdsZoomFov1;
	float fov2 = variant->fAdsZoomFov2;
	float fov3 = variant->fAdsZoomFov3;
	WeaponAttachment *attachments[MAX_WEAPON_ATTACHMENTS];
	BG_GetWeaponAttachments(ps->weapon, attachments);
	for (int i = 0; i < MAX_WEAPON_ATTACHMENTS && attachments[i]; ++i)
	{
		const WeaponAttachment *attachment = attachments[i];
		if (attachment->fAdsZoomFov1 != bg_weaponAttachmentDefault->fAdsZoomFov1)
			fov1 = attachment->fAdsZoomFov1;
		if (attachment->fAdsZoomFov2 != bg_weaponAttachmentDefault->fAdsZoomFov2)
			fov2 = attachment->fAdsZoomFov2;
		if (attachment->fAdsZoomFov3 != bg_weaponAttachmentDefault->fAdsZoomFov3)
			fov3 = attachment->fAdsZoomFov3;
	}
	return fov1 != fov2 || fov2 != fov3;
}

// 00964360  bg_weapons.cpp:1911 (140646F40)
int PM_GetWeaponOnVehicleReloadTime(playerState_s *ps)
{
	const Weapon weapon = ps->bRunLeftGun ? BG_GetDualWieldWeapon(ps->weapon) : ps->weapon;
	const WeaponDef *def = BG_GetWeaponDef(weapon);
	const int reload = BG_GetReloadTime(weapon);
	const float scaled = (float)(reload - def->iRaiseTime - def->iDropTime) * Dvar_GetFloat(bg_weaponOffscreenReloadScale);
	int time = _mm_cvttss_si32(_mm_set_ss(scaled));
	if (time < 0)
		time = reload;
	if (time < 500)
		time = 500;
	if (BG_IsSegmentedReload(weapon) && time < 2000)
		time = 2000;
	return time;
}

// 00964510  bg_weapons.cpp:2238 (140647C10)
bool BG_IsQuickSwitch(Weapon oldWeapon, Weapon newWeapon, int weaponState)
{
	const WeaponDef *from = BG_GetWeaponDef(oldWeapon);
	const WeaponDef *to = BG_GetWeaponDef(newWeapon);
	if (weaponState == WEAPONSTATE_DROPPING_QUICK || (!oldWeapon.weaponIdx && to->weapType == WEAPTYPE_PROJECTILE))
		return true;
	if (from->bCanUseInVehicle || to->bCanUseInVehicle || from->offhandSlot || to->offhandSlot)
		return true;
	return newWeapon.weaponIdx && (to->weapClass == WEAPCLASS_PISTOL || to->weapClass == WEAPCLASS_PISTOL_SPREAD ||
	                               to->weapClass == WEAPCLASS_MELEE);
}

// 14064F2E0: the shared speed calculation from bg_weapons.cpp:7304 and :7319 (descriptive name).
float BG_GetWeaponIdleSpeed(const playerState_s *ps)
{
	const WeaponDef *def = BG_GetWeaponDef(BG_GetViewmodelWeaponIndex(ps));
	if (!def->aimDownSight)
		return def->hipIdleSpeed;
	return (def->adsIdleSpeed - def->hipIdleSpeed) * ps->fWeaponPosFrac + def->hipIdleSpeed;
}

// 0096E1C0  bg_weapons.cpp:7319 (14064F340)
void BG_IncrementWeaponMovementIdleTime(const playerState_s *ps, float frametime, int *weaponIdleTime)
{
	const float speed = BG_GetWeaponIdleSpeed(ps);
	float scale = ps->holdBreathScale;
	if (scale > 1.0f)
		scale = (scale - 1.0f) * 0.5f + 1.0f;
	// B0532: fractions of a millisecond are lost on each call.
	*weaponIdleTime += _mm_cvttss_si32(_mm_set_ss(scale * frametime * 1000.0f * speed));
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

// Inlined: starts an animation of the right gun, unless the player is dead.
static void PM_StartWeaponAnim(playerState_s *ps, int anim)
{
	if (ps->pm_type < PM_TYPE_DEAD_FIRST)
		ps->weapAnim = (~ps->weapAnim & WEAPANIM_TOGGLE) | anim;
}

// Inlined, from bg_misc.cpp:2093: the last four events are kept, and the sequence number counts to 255.
static void BG_AddPredictableEventToPlayerstate(int newEvent, unsigned int eventParm, playerState_s *ps)
{
	const int slot = ps->predictableEventSequence & 3;
	ps->predictableEvents[slot] = newEvent;
	ps->predictableEventParms[slot] = eventParm;
	ps->predictableEventSequence = (ps->predictableEventSequence + 1) & 0xFF;
}

extern const dvar_t *cg_useWeaponBasedVariableZoom;

// 009639C0  bg_weapons.cpp:779 (140645230)
bool PM_IsAdsAllowed(pmove_t *pm, pml_t *pml)
{
	playerState_s *ps = pm->ps;
	switch (ps->pm_type)
	{
	case 1:
		if (ps->linkFlags & 4)
			return true;
		if (pml->almostGroundPlane)
			return false;
		break;
	case 5:
	case 6:
	case 10:
	case 11:
		if (ps->linkFlags & 4)
			return true;
		if (!(ps->eFlags & EF_VEHICLE_DRIVER) || !(ps->eFlags2 & 0x10000000))
			return false;
		break;
	}
	if (!(ps->otherFlags & 4))
		return false;
	const Weapon weapon = pmoveHandlers[pm->handler].getPlayerWeapon(ps, (LocalClientNum_t)pm->localClientNum);
	const WeaponDef *def = BG_GetWeaponDef(weapon);
	if (!def->aimDownSight || (ps->waterlevel >= 4 && ps->pm_type != 1))
		return false;
	const int state = ps->weaponstate;
	if ((state >= WEAPONSTATE_OFFHAND_FIRST && state <= 0x22) || state == WEAPONSTATE_RAISING ||
	    state == WEAPONSTATE_DROPPING || state == WEAPONSTATE_DROPPING_QUICK)
		return false;
	if ((state == WEAPONSTATE_RAISING_ALT || state == WEAPONSTATE_DROPPING_ALT) && !BG_IsAltWeaponAdsOnly(weapon))
		return false;
	if ((state >= WEAPONSTATE_DTP_FIRST && state <= WEAPONSTATE_DTP_LAST) || ps->pm_flags & 4 || ps->weapFlags & 0x20)
		return false;
	return !def->noAdsWhenMagEmpty || BG_GetAmmoInClip(ps, weapon);
}

// 009680F0  bg_weapons.cpp:872 (1406453C0)
void PM_UpdateAimDownSightFlag(pmove_t *pm, pml_t *pml)
{
	playerState_s *ps = pm->ps;
	ps->pm_flags &= ~0x10;
	bool allowed = PM_IsAdsAllowed(pm, pml);
	const auto &buttons = pm->cmd.button_bits;
	if (buttons.testBit(1) && !buttons.testBit(24) && (!BG_GetOverlayReticle(ps->weapon) || !buttons.testBit(13)))
	{
		BG_AddPredictableEventToPlayerstate(EV_RESET_ADS, 0, ps);
		ps->pm_flags &= ~0x10;
		allowed = false;
	}
	if (!buttons.testBit(11) || !allowed)
		return;
	if ((ps->pm_flags & PMF_PRONE) && !(BG_GetOverlayReticle(ps->weapon) && ps->fWeaponPosFrac >= 1.0f))
	{
		if (pm->oldcmd.button_bits.testBit(11) && (pm->cmd.forwardmove || pm->cmd.rightmove))
			return;
		ps->pm_flags |= PMF_THROWING;
	}
	ps->pm_flags |= 0x10;
}

// 00968240  bg_weapons.cpp:930 (1406454E0)
void PM_UpdateScopeZoom(pmove_t *pm, pml_t *pml)
{
	playerState_s *ps = pm->ps;
	const Weapon weapon = ps->weapon;
	const WeaponVariantDef *variant = BG_GetWeaponVariantDef(weapon);
	const bool builtIn = !variant->attachments[0] && (variant->iAttachments & (1u << ATTACHMENT_VZOOM));
	if (!builtIn && weapon.attachment1 != ATTACHMENT_VZOOM && weapon.attachment2 != ATTACHMENT_VZOOM &&
	    weapon.attachment3 != ATTACHMENT_VZOOM)
		return;
	const int time = pm->cmd.serverTime;
	if (time - ps->adsZoomLatchTime <= 40)
		return;
	if (pm->cmd.button_bits.testBit(2))
	{
		if (ps->adsZoomLatchState || ps->fWeaponPosFrac < 1.0f)
			return;
		PlayerHeldWeapon *held = BG_GetHeldWeapon(ps, weapon);
		// B0538: previous selection and time change even if the per-weapon update below fails.
		ps->adsPrevZoomSelect = held ? held->adsZoomSelect : 0;
		ps->adsPrevZoomSelectTime = time;
		if (Dvar_GetBool(cg_useWeaponBasedVariableZoom))
		{
			if (!held)
				return;
			held->adsZoomSelect = (held->adsZoomSelect + 1) % 2;
		}
		else
			++ps->adsZoomSelect;
		ps->adsZoomLatchState = true;
		ps->adsZoomLatchTime = time;
		BG_AddPredictableEventToPlayerstate(EV_SCOPE_ZOOM, 0, ps);
	}
	else if (BG_GetOverlayReticle(weapon) && !(ps->fWeaponPosFrac < 1.0f))
	{
		ps->adsZoomLatchState = false;
		ps->adsZoomLatchTime = time;
	}
}

// 00964C00  bg_weapons.cpp:2504 (140648400)
void BG_SwitchWeaponsIfEmpty(playerState_s *ps)
{
	const Weapon weapon = ps->weapon;
	const WeaponDef *def = BG_GetWeaponDef(weapon);
	if (def->unlimitedAmmo || ps->weapFlags & 0x200)
		return;
	if (BG_GetAmmoInClip(ps, weapon) || BG_GetAmmoNotInClip(ps, weapon))
		return;
	if (BG_GetAmmoInClip(ps, weapon) || BG_GetAmmoInClip(ps, BG_GetDualWieldWeapon(weapon)))
		return;
	if (!def->hasDetonator && def->guidedMissileType != 5 && def->guidedMissileType != 6)
		BG_AddPredictableEventToPlayerstate(EV_NOAMMO, 0, ps);
}

// 009697B0  bg_weapons.cpp:2858 (140648FC0)
int PM_Weapon_AllowReload(playerState_s *ps)
{
	const Weapon weapon = ps->bRunLeftGun ? BG_GetDualWieldWeapon(ps->weapon) : ps->weapon;
	const WeaponDef *def = BG_GetWeaponDef(weapon);
	const PlayerHeldWeapon *held = def->fuelTankWeapon ? BG_GetHeldWeaponConst(ps, weapon) : nullptr;
	const bool fuel = held && held->fuelTankTime > 0;
	const int clip = BG_GetAmmoInClip(ps, weapon);
	if (!BG_GetAmmoNotInClip(ps, weapon) || (clip >= BG_GetClipSize(weapon) && !fuel))
		return 0;
	if (!def->bNoPartialReload)
		return 1;
	const int add = BG_GetReloadAmmoAdd(weapon);
	if (add && add < BG_GetClipSize(weapon))
		return BG_GetClipSize(weapon) - clip >= add;
	return !clip;
}

// 00967810  bg_weapons.cpp:8213 (1406518A0)
void BG_CalcVehicleTurretWeaponPosOffset(float positionFrac, const WeaponDef *weapDef, vec3_t &outOffset)
{
	const float fraction = (sinf(positionFrac * 3.1415927f - 1.5707964f) + 1.0f) * 0.5f;
	const vec3_t offset = weapDef->vProneOfs;
	const vec3_t ads = weapDef->vDuckedOfs;
	outOffset.x = (ads.x - offset.x) * fraction + offset.x;
	outOffset.y = (ads.y - offset.y) * fraction + offset.y;
	const float height = ads.z - offset.z;
	outOffset.z = powf(fraction, height >= 0.0f ? 0.2f : 5.0f) * height + offset.z;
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

// 009688B0  bg_weapons.cpp:1170 (140645DC0)
bool ShouldFireChargeShotWeapon(playerState_s *ps, pmove_t *pm)
{
	const bool autoFire = Dvar_GetBool(bg_chargeShotFireWhenQueueReachesMax);
	const unsigned int limit = Dvar_GetInt(bg_chargeShotMaxBulletsInQueue);
	const unsigned int delay = Dvar_GetInt(bg_chargeShotAutoFireDelay);
	const bool released = !pm->cmd.button_bits.testBit(FIRE_BUTTON) && pm->oldcmd.button_bits.testBit(FIRE_BUTTON);
	const unsigned int interval = Dvar_GetInt(bg_chargeShotQueueTime);
	const unsigned int level = ps->chargeShotLevel;
	// B0527: the elapsed time comparison is unsigned, including when the queue interval changes.
	const bool timedOut = level > 1 && autoFire && limit <= level && delay < ps->chargeShotTimer - (level - 1) * interval;
	return (released || timedOut) && (ps->weapFlags & PWF_CHARGING_SHOT);
}

// B0528: MP and the server check the argument's definition but read heat on the currently equipped
// weapon. Zombies reads the specified weapon throughout.
static const PlayerHeldWeapon *OverheatWeapon(const playerState_s *ps, Weapon weapon)
{
	if (!BG_GetWeaponDef(weapon)->overheatWeapon)
		return nullptr;
#ifndef T6_STORE_ZM
	weapon = ps->weapon;
#endif
	return BG_GetHeldWeaponConst(ps, weapon);
}

// 00963F50  bg_weapons.cpp:1757 (140646A40)
bool BG_PlayerWeaponOverheating(const playerState_s *ps, Weapon weapon)
{
	const PlayerHeldWeapon *held = OverheatWeapon(ps, weapon);
	return held && (held->overHeating || !(held->heatPercent < 100.0f));
}

// 00963FA0  bg_weapons.cpp:1768 (140646AC0)
float BG_PlayerWeaponOverheatPercent(const playerState_s *ps, Weapon weapon)
{
	const PlayerHeldWeapon *held = OverheatWeapon(ps, weapon);
	return held ? held->heatPercent : 0.0f;
}

// 00963FE0  bg_weapons.cpp:1779 (140646B30)
void BG_PlayerWeaponOverheatUpdate(playerState_s *ps, Weapon weapon, float amount)
{
	PlayerHeldWeapon *held = BG_GetHeldWeapon(ps, weapon);
	// B0528: this path uses the specified weapon and assumes it is held.
	held->heatPercent += amount;
	if (held->heatPercent >= 100.0f)
	{
		held->heatPercent = 100.0f;
		held->overHeating = true;
	}
	else if (!(held->heatPercent >= 0.0f))
		held->heatPercent = 0.0f;
	const WeaponDef *def = BG_GetWeaponDef(weapon);
	if (!(held->heatPercent > def->overheatEndVal) || !def->overheatWeapon)
		held->overHeating = false;
}

// 0096B650  bg_weapons.cpp:4065 (14064B480)
int PM_Weapon_ShouldBeFiring(pmove_t *pm, int delayedAction, bool checkOnly, bool runLeftGun)
{
	playerState_s *ps = pm->ps;
	if ((ps->eFlags2 & 0x10000000) || ps->vehicleState.entity != ENTITYNUM_NONE)
		return 0;
	const Weapon weapon = ps->weapon;
	const WeaponDef *def = BG_GetWeaponDef(weapon);
	if (def->weapType == WEAPTYPE_RIOTSHIELD)
		return 0;

#ifdef T6_STORE_ZM
	// B0529: the Zombies inline copy always uses the other trigger for a throwable with a detonator.
	const int button = BG_IsThrown(def) && def->hasDetonator ? FIRE_BUTTON_LEFT : PM_GetWeaponFireButton(weapon, pm, runLeftGun);
#else
	const int button = PM_GetWeaponFireButton(weapon, pm, runLeftGun);
#endif
	bool trigger = pm->cmd.button_bits.testBit(button);
	if ((def->freezeMovementWhenFiring && ps->groundEntityNum == ENTITYNUM_NONE) || def->bCanUseInVehicle)
		trigger = false;
	bool mustContinue = delayedAction || BurstFirePending(ps);
	const weapFireType_t fireType = BG_GetFireType(weapon);
	if (fireType == WEAPON_FIRETYPE_MINIGUN)
		trigger = trigger && !(ps->weaponSpinLerp < 1.0f);
	else if (fireType == WEAPON_FIRETYPE_CHARGESHOT)
		trigger = ShouldFireChargeShotWeapon(ps, pm);
	if (def->bBoltAction && def->iShotsBeforeRechamber)
	{
		const PlayerHeldWeapon *held = BG_GetHeldWeaponConst(ps, weapon);
		if (held && held->needsRechamber)
			trigger = mustContinue = false;
	}
	if (!(Dvar_GetBool(tu12_zm_stop_firing_when_overheated) && BG_PlayerWeaponOverheating(ps, weapon))
	    && (trigger || mustContinue))
		return 1;

	if (!checkOnly)
	{
		const bool left = runLeftGun && def->bDualWield;
		int &state = left ? ps->weaponstateLeft : ps->weaponstate;
		if (state == WEAPONSTATE_FIRING && (left || !Mantle_IsWeaponEquipped(ps)))
		{
			const int current = ps->bRunLeftGun ? ps->weapAnimLeft : ps->weapAnim;
			if ((current & ~WEAPANIM_TOGGLE) && ps->pm_type < PM_TYPE_DEAD_FIRST)
			{
				int &anim = left ? ps->weapAnimLeft : ps->weapAnim;
				anim = ~anim & WEAPANIM_TOGGLE;
			}
		}
		state = WEAPONSTATE_READY;
	}
	return 0;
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

// 0096CF90  bg_weapons.cpp:5707 (14064DB70)
//
// From holding a grenade or a piece of equipment to using it. A thing that is thrown when the button is let go waits
// while it is held; a smoke grenade also goes when one of the four colours is chosen.
void PM_Weapon_OffHandStart(pmove_t *pm, pml_t *pml)
{
	playerState_s *ps = pm->ps;
	const WeaponDef *weapDef = BG_GetWeaponDef(ps->offHandWeapon);
	if (weapDef->weapType == WEAPTYPE_GRENADE && !PM_WeaponAllowPlant(pm, ps->offHandWeapon, false))
	{
		BG_AddPredictableEventToPlayerstate(EV_CANNOTPLANT, ps->offHandWeapon.weaponData, ps);
		PM_Weapon_OffHandEnd(ps);
		return;
	}

	const bitarray<64> &buttons = pm->cmd.button_bits;
	const bitarray<64> &oldButtons = pm->oldcmd.button_bits;
	if (!weapDef->holdButtonToThrow &&
	    (oldButtons.testBit(OFFHAND_BUTTON_FIRST) || oldButtons.testBit(OFFHAND_BUTTON_LAST)) &&
	    (buttons.testBit(OFFHAND_BUTTON_FIRST) || buttons.testBit(OFFHAND_BUTTON_LAST)))
	{
		if (weapDef->offhandHoldIsCancelable && buttons.testBit(OFFHAND_CANCEL_BUTTON))
		{
			PM_Weapon_OffHandEnd(ps);
			return;
		}
		const bool colorChosen = buttons.testBit(SMOKE_COLOR_1_BUTTON) || buttons.testBit(SMOKE_COLOR_2_BUTTON) ||
		                         buttons.testBit(SMOKE_COLOR_4_BUTTON) || buttons.testBit(SMOKE_COLOR_3_BUTTON);
		if (weapDef->offhandClass != OFFHAND_CLASS_SMOKE_GRENADE || !colorChosen)
		{
			ps->weaponDelay = 1;
			return;
		}
	}

	if (weapDef->isHoldUseGrenade)
	{
		PM_Weapon_OffHand_HoldUse(pm, pml);
		return;
	}

	ps->smokeColorIndex = SMOKE_COLOR_NONE;
	if (buttons.testBit(SMOKE_COLOR_1_BUTTON))
		ps->smokeColorIndex = SMOKE_COLOR_1;
	if (buttons.testBit(SMOKE_COLOR_2_BUTTON))
		ps->smokeColorIndex = SMOKE_COLOR_2;
	if (buttons.testBit(SMOKE_COLOR_4_BUTTON))
		ps->smokeColorIndex = SMOKE_COLOR_4;
	if (buttons.testBit(SMOKE_COLOR_3_BUTTON))
		ps->smokeColorIndex = SMOKE_COLOR_3;
	if (ps->smokeColorIndex != SMOKE_COLOR_NONE && weapDef->offhandClass == OFFHAND_CLASS_SMOKE_GRENADE)
		Cbuf_AddText((LocalClientNum_t)pm->localClientNum, "-smoke\n");

	ps->weaponstate = WEAPONSTATE_OFFHAND_START;
	ps->weaponTime = BG_GetFireTime(ps->offHandWeapon);
	ps->weapFlags |= PWF_USING_OFFHAND;
	ps->weaponDelay = weapDef->iFireDelay;
	PM_StartWeaponAnim(ps, WEAP_ATTACK);
	BG_AnimScriptEvent(pm, ANIM_ET_FIREWEAPON, 0, 1, &pml->holdrand);
}

// 00966250  bg_weapons.cpp:5575 (14064D920)
void PM_Weapon_OffHand_HoldUse(pmove_t *pm, pml_t *pml)
{
	playerState_s *ps = pm->ps;
	ps->weaponTime = BG_GetWeaponDef(ps->offHandWeapon)->quickDropTime;
	ps->weaponDelay = 0;
	PM_StartWeaponAnim(ps, WEAP_DROP);
	BG_AnimScriptEvent(pm, ANIM_ET_DROPWEAPON, 0, 1, &pml->holdrand);
	ps->weapFlags |= PWF_USING_OFFHAND;
	ps->weaponstate = WEAPONSTATE_OFFHAND_HOLDUSE;
}

// 00966400  bg_weapons.cpp:5833 (14064DD80)
//
// Back to the player's weapon. Of two guns only the right one's animation knows about an empty clip.
void PM_Weapon_OffHandEnd(playerState_s *ps)
{
	if (!ps->weapon.weaponIdx)
	{
		ps->weapFlags |= PWF_OFFHAND_ENDED_UNARMED;
		ps->weaponTime = 0;
		ps->weaponDelay = 1;
	}
	else
	{
		const WeaponDef *weapDef = BG_GetWeaponDef(ps->weapon);
		const bool clipEmpty = PM_WeaponClipEmpty(ps);
		ps->weaponTime = weapDef->quickRaiseTime;
		ps->weaponDelay = 0;
		PM_StartWeaponAnim(ps, clipEmpty ? WEAP_EMPTY_RAISE : WEAP_QUICK_RAISE);
		if (BG_IsDualWield(ps->weapon) && ps->pm_type < PM_TYPE_DEAD_FIRST)
			ps->weapAnimLeft = (~ps->weapAnimLeft & WEAPANIM_TOGGLE) | WEAP_QUICK_RAISE;
	}
	ps->weapFlags &= ~(long long)(PWF_USING_OFFHAND | PWF_IGNORE_TRIGGER_RELEASE);
	ps->pm_flags &= ~PMF_THROWING;
	ps->throwBackGrenadeTimeLeft = 0;
	ps->throwBackGrenadeOwner = ENTITYNUM_NONE;
	ps->weaponstate = WEAPONSTATE_OFFHAND_END;
}

// 00966970  bg_weapons.cpp:6459 (14064E7D0)
void Crawl_State_In(playerState_s *ps)
{
	ps->weaponstate = WEAPONSTATE_CRAWL_IN;
	ps->weaponTime = BG_GetWeaponDef(ps->weapon)->crawlInTime;
	ps->weaponDelay = 0;
	PM_StartWeaponAnimBothGuns(ps, PM_WeaponClipEmpty(ps) ? WEAP_CRAWL_EMPTY_IN : WEAP_CRAWL_IN);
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

// Inlined tests of a weapon's state in PM_Weapon_CheckForProne.
static bool IsShootingOrMelee(int weaponstate)
{
	return (weaponstate >= WEAPONSTATE_FIRING && weaponstate <= WEAPONSTATE_RECHAMBERING) ||
	       (weaponstate >= WEAPONSTATE_MELEE_INIT && weaponstate <= WEAPONSTATE_MELEE_END) ||
	       weaponstate == WEAPONSTATE_CONTINUOUS_FIRE;
}

// 009665B0 and 0096C3E0 both inline PM_Weapon_Idle.
static void PM_Weapon_Idle(playerState_s *ps)
{
	ps->weapFlags &= ~(long long)PWF_USING_OFFHAND;
	ps->pm_flags &= ~PMF_THROWING;
	ps->weaponTime = ps->weaponDelay = ps->weaponTimeLeft = ps->weaponDelayLeft = 0;
	ps->weaponstate = ps->weaponstateLeft = WEAPONSTATE_READY;
	PM_StartWeaponAnimBothGuns(ps, 0);
}

// 0096C3E0  bg_weapons.cpp:4975 (14064CCA0)
void PM_Weapon_MeleeEnd(playerState_s *ps, int leftGun)
{
	const WeaponDef *def = BG_GetWeaponDef(ps->weapon);
	if (!BG_IsUseAsMeleeWeapon(ps->weapon) && def != BG_GetWeaponDef(ps->meleeWeapon))
	{
		(leftGun ? ps->weaponstateLeft : ps->weaponstate) = WEAPONSTATE_MELEE_END;
		(leftGun ? ps->weaponTimeLeft : ps->weaponTime) = def->quickRaiseTime;
		(leftGun ? ps->weaponDelayLeft : ps->weaponDelay) = 0;
		if (ps->waterlevel < 4)
			PM_StartWeaponAnim(ps, WEAP_QUICK_RAISE);
		if (ps->pm_flags & PMF_PRONE)
			ps->pm_flags |= PMF_THROWING;
	}
	else if (BG_IsDualWield(ps->weapon))
	{
		(leftGun ? ps->weaponstateLeft : ps->weaponstate) = WEAPONSTATE_READY;
		(leftGun ? ps->weaponTimeLeft : ps->weaponTime) = 0;
		(leftGun ? ps->weaponDelayLeft : ps->weaponDelay) = 0;
		int &anim = leftGun ? ps->weapAnimLeft : ps->weapAnim;
		if (ps->pm_type < PM_TYPE_DEAD_FIRST)
			anim = ~anim & WEAPANIM_TOGGLE;
	}
	else
		PM_Weapon_Idle(ps);
}

// 0096CB90  bg_weapons.cpp:5517 (14064D740), including PM_Weapon_RiotshieldPrepare 00966000.
void PM_Weapon_CheckForDeployRiotshield(pmove_t *pm, pml_t *pml)
{
	playerState_s *ps = pm->ps;
	if (BG_GetWeaponDef(ps->weapon)->weapType != WEAPTYPE_RIOTSHIELD || ps->waterlevel >= 4 ||
	    ps->eFlags & 0x300 || ps->weapFlags & 0x180 || BG_UsingVehicleWeapon(ps) ||
	    ps->eFlags & EF_VEHICLE_DRIVER || ps->pm_flags & 0x8000 || PM_Weapon_IsHoldingGrenade(pm))
		return;
	const int state = ps->weaponstate;
	if ((state >= WEAPONSTATE_DROPPING && state <= WEAPONSTATE_DROPPING_ALT) ||
	    (state >= WEAPONSTATE_OFFHAND_FIRST && state < 0x22) ||
	    (state >= WEAPONSTATE_DTP_FIRST && state <= WEAPONSTATE_DTP_LAST) || (state >= 0x38 && state <= 0x3A))
		return;
	if (ps->eFlags2 & 0x10000000 || ps->weapFlags & 0x200000 ||
	    !pm->cmd.button_bits.testBit(FIRE_BUTTON) || pm->oldcmd.button_bits.testBit(FIRE_BUTTON))
		return;
	ps->weaponstate = WEAPONSTATE_RIOTSHIELD_PREPARE;
	ps->weaponTime = BG_GetWeaponDef(ps->weapon)->iHoldFireTime;
	ps->weaponDelay = 0;
	BG_AddPredictableEventToPlayerstate(EV_PREP_RIOTSHIELD, ps->weapon.weaponData, ps);
	PM_StartWeaponAnimBothGuns(ps, WEAP_HOLD_FIRE);
	if (ps->pm_flags & PMF_PRONE)
		ps->pm_flags |= PMF_THROWING;
}

// 0096CCE0  bg_weapons.cpp:5622 (14064D9A0)
void PM_Weapon_OffHandPrepare(pmove_t *pm, pml_t *pml)
{
	playerState_s *ps = pm->ps;
	if (ps->waterlevel >= 4 || ps->weapon.weaponIdx)
		return;
	const WeaponDef *def = BG_GetWeaponDef(ps->offHandWeapon);
	ps->weaponstate = WEAPONSTATE_OFFHAND_PREPARE;
	ps->weaponTime = def->iHoldFireTime;
	ps->weaponDelay = 0;
	ps->weapFlags = (ps->weapFlags & ~(long long)PWF_IGNORE_TRIGGER_RELEASE) | PWF_USING_OFFHAND;
	if (ps->throwBackGrenadeOwner != ENTITYNUM_NONE)
		PM_StartWeaponAnim(ps, WEAP_ALTSWITCHTO);
	else if (def->hasDetonator && !BG_WeaponAmmo(ps, ps->offHandWeapon))
	{
		ps->weaponstate = WEAPONSTATE_OFFHAND_DETONATE;
		ps->weaponTime = def->iDetonateTime;
		ps->weaponDelay = def->iDetonateDelay;
		PM_StartWeaponAnim(ps, WEAP_DETONATE);
	}
	else
	{
		BG_AddPredictableEventToPlayerstate(EV_PREP_OFFHAND, ps->offHandWeapon.weaponData, ps);
		PM_StartWeaponAnimBothGuns(ps, WEAP_HOLD_FIRE);
		if (!ps->weapon.weaponIdx)
		{
			const auto event = def->offhandClass == OFFHAND_CLASS_GEAR ? ANIM_ET_RAISEWEAPON : ANIM_ET_PRIME_GRENADE;
			BG_AnimScriptEvent(pm, event, 1, 1, &pml->holdrand);
		}
	}
	if (ps->pm_flags & PMF_PRONE)
		ps->pm_flags |= PMF_THROWING;
}

// 0096D6E0  bg_weapons.cpp:6170 (14064E330)
void PM_Weapon_CheckForGrenadeThrowCancel(pmove_t *pm)
{
	playerState_s *ps = pm->ps;
	const auto &buttons = pm->cmd.button_bits;
	const bool cancel = buttons.testBit(OFFHAND_CANCEL_BUTTON);
	if (ps->weaponstate == WEAPONSTATE_OFFHAND_PREPARE)
	{
		const WeaponDef *def = BG_GetWeaponDef(ps->offHandWeapon);
		if (def->holdButtonToThrow)
		{
			if (buttons.testBit(OFFHAND_BUTTON_FIRST) || buttons.testBit(OFFHAND_BUTTON_LAST))
				return;
		}
		else if (!def->offhandHoldIsCancelable || !cancel)
			return;
		PM_Weapon_OffHandEnd(ps);
	}
	else if (ps->weaponstate == WEAPONSTATE_OFFHAND_FIRST && BG_GetWeaponDef(ps->offHandWeapon)->offhandHoldIsCancelable)
	{
		if (cancel)
			PM_Weapon_OffHandEnd(ps);
		return;
	}
	const bool offhand = ps->weaponstate >= WEAPONSTATE_OFFHAND_FIRST && ps->weaponstate <= WEAPONSTATE_OFFHAND_LAST;
	const WeaponDef *def = BG_GetWeaponDef(offhand ? ps->offHandWeapon : ps->weapon);
	if (!BG_IsThrown(def) || buttons.testBit(FIRE_BUTTON) || def->offhandSlot == OFFHAND_SLOT_EQUIPMENT)
		return;
	if (def->offhandHoldIsCancelable ? !cancel :
	    !(ps->weapon.weaponIdx && IsShootingOrMelee(ps->weaponstate) && def->holdButtonToThrow))
		return;
	PM_Weapon_Idle(ps);
	PM_StartWeaponAnim(ps, WEAP_FORCE_IDLE);
}

// 009665B0  bg_weapons.cpp:6250 (14064E4E0)
void PM_Detonate(playerState_s *ps, int delayedAction)
{
	if (!delayedAction)
		PM_Weapon_Idle(ps);
	else if ((ps->weapFlags & PWF_USING_OFFHAND ? ps->offHandWeapon : ps->weapon).weaponIdx)
		BG_AddPredictableEventToPlayerstate(EV_DETONATE, 0, ps);
}

// 009667E0  bg_weapons.cpp:6382 (14064E590)
void Sprint_State_Raise(playerState_s *ps)
{
	ps->weaponstate = WEAPONSTATE_SPRINT_IN;
	ps->weaponTime = BG_GetWeaponDef(ps->weapon)->sprintInTime;
	ps->weaponDelay = 0;
	PM_StartWeaponAnimBothGuns(ps, PM_WeaponClipEmpty(ps) ? WEAP_SPRINT_EMPTY_IN : WEAP_SPRINT_IN);
}

// 0096FB90  bg_weapons.cpp:6426 (14064E6A0)
void Sprint_State_Drop(playerState_s *ps)
{
	const WeaponDef *def = BG_GetWeaponDef(ps->weapon);
	ps->weaponstate = WEAPONSTATE_SPRINT_OUT;
	ps->weaponTime = def->sprintOutTime;
	if (HasPerk(ps->perks, PERK_SPRINTRECOVERY) || BG_WeaponHasPerk(BG_GetViewmodelWeaponIndex(ps), PERK_SPRINTRECOVERY))
		ps->weaponTime = _mm_cvttss_si32(_mm_set_ss((float)def->sprintOutTime * Dvar_GetFloat(perk_sprintRecoveryMultiplier)));
	ps->weaponDelay = 0;
	PM_StartWeaponAnimBothGuns(ps, PM_WeaponClipEmpty(ps) ? WEAP_SPRINT_EMPTY_OUT : WEAP_SPRINT_OUT);
}

// 0096D9B0  bg_weapons.cpp:6516 (14064EA10)
bool Crawl_Set_Direction(pmove_t *pm, int delayedAction)
{
	playerState_s *ps = pm->ps;
	if (PM_Weapon_ShouldBeFiring(pm, delayedAction, true, ps->bRunLeftGun) && !ShotLimitReached(ps, ps->weapon))
	{
		Crawl_State_Out(ps, true);
		return true;
	}
	const bool empty = PM_WeaponClipEmpty(ps);
	const int forward = pm->cmd.forwardmove;
	const int right = pm->cmd.rightmove;
	int direction;
	if (right * right < 4 * forward * forward)
		direction = forward > 0 ? 0 : 1;
	else
		direction = right > 0 ? 2 : 3;
	if (ps->weaponstate != WEAPONSTATE_CRAWL_FORWARD + direction)
	{
		ps->weaponstate = WEAPONSTATE_CRAWL_FORWARD + direction;
		ps->weaponTime = ps->weaponDelay = 0;
		PM_StartWeaponAnimBothGuns(ps, (empty ? WEAP_CRAWL_EMPTY_IN : WEAP_CRAWL_IN) + 1 + direction);
	}
	return false;
}

// 00966FA0  bg_weapons.cpp:6738 (14064EED0)
void Dtp_State_Loop(playerState_s *ps)
{
	ps->weaponstate = ps->weaponstateLeft = WEAPONSTATE_DTP_LOOP;
	ps->weaponTime = ps->weaponDelay = 0;
	const int anim = PM_WeaponClipEmpty(ps) ? WEAP_DTP_EMPTY_LOOP : WEAP_DTP_LOOP;
	// B0534: each hand rechecks the running hand's animation, even after the first write.
	for (int hand = 0; hand < 2; ++hand)
	{
		const int current = ps->bRunLeftGun ? ps->weapAnimLeft : ps->weapAnim;
		if ((current & ~WEAPANIM_TOGGLE) != anim && ps->pm_type < PM_TYPE_DEAD_FIRST)
		{
			int &target = hand ? ps->weapAnimLeft : ps->weapAnim;
			target = (~target & WEAPANIM_TOGGLE) | anim;
		}
	}
}

static bool IsCrawling(int weaponstate)
{
	return weaponstate >= WEAPONSTATE_CRAWL_IN && weaponstate <= WEAPONSTATE_CRAWL_OUT;
}

// 0096DD20  bg_weapons.cpp:6961 (14064F090)
//
// Takes the gun out of the way for a player who starts to crawl, and back for one who stops or wants to shoot.
void PM_Weapon_CheckForProne(pmove_t *pm)
{
	playerState_s *ps = pm->ps;
	if (ps->bRunLeftGun)
		return;
	const bool moving = pm->cmd.forwardmove || pm->cmd.rightmove;
	if (ps->waterlevel > 3 || !pm->cmd.weapon.weaponIdx)
		return;
	const int state = ps->weaponstate;
	if (IsShootingOrMelee(state) || IsShootingOrMelee(ps->weaponstateLeft))
		return;
	if ((state >= WEAPONSTATE_RAISING && state <= WEAPONSTATE_DROPPING_ALT) ||
	    (state >= WEAPONSTATE_RELOAD_FIRST && state <= WEAPONSTATE_RELOAD_LAST) ||
	    (state >= WEAPONSTATE_OFFHAND_FIRST && state <= WEAPONSTATE_SPRINT_LAST) ||
	    (state >= WEAPONSTATE_DTP_FIRST && state <= WEAPONSTATE_DTP_LAST))
		return;
	if (ps->pm_flags & PMF_DTP)
		return;

	const bool limitReached = ShotLimitReached(ps, ps->weapon);
	const bool shouldFire = PM_Weapon_ShouldBeFiring(pm, 0, true, ps->bRunLeftGun) != 0;
	bool leftLimitReached = false;
	bool leftShouldFire = false;
	if (BG_IsDualWield(ps->weapon))
	{
		ps->bRunLeftGun = !ps->bRunLeftGun;
		leftShouldFire = PM_Weapon_ShouldBeFiring(pm, 0, true, ps->bRunLeftGun) != 0;
		leftLimitReached = ShotLimitReached(ps, ps->weapon);
		ps->bRunLeftGun = !ps->bRunLeftGun;
	}

	if (((shouldFire && !limitReached) || (leftShouldFire && !leftLimitReached)) && IsCrawling(ps->weaponstate) &&
	    ps->weaponstate != WEAPONSTATE_CRAWL_OUT)
	{
		Crawl_State_Out(ps, true);
		return;
	}
	const bool prone = ps->pm_flags & PMF_PRONE;
	if (!prone && ps->weaponstate >= WEAPONSTATE_CRAWL_FORWARD && ps->weaponstate <= WEAPONSTATE_CRAWL_LEFT)
	{
		Crawl_State_Out(ps, false);
		return;
	}
	if (shouldFire && (!limitReached || IsCrawling(ps->weaponstate)))
		return;
	if (BG_IsDualWield(ps->weapon) && leftShouldFire && (!leftLimitReached || IsCrawling(ps->weaponstate)))
		return;
	if (prone && moving && !IsCrawling(ps->weaponstate))
	{
		Crawl_State_In(ps);
		return;
	}
	if ((moving || !Dtp_CanMove(pm)) && (ps->pm_flags & PMF_PRONE))
		return;
	if (IsCrawling(ps->weaponstate) && ps->weaponstate != WEAPONSTATE_CRAWL_OUT)
		Crawl_State_Out(ps, false);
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

struct surfaceTypeInfo_t  // names made up: the material tools' parameters, of which the first are the surfaces
{
	const char *name;
	unsigned long long surfaceFlags;
	unsigned long long unknown10;
};
extern const surfaceTypeInfo_t surfaceTypes[NUM_SURFACE_TYPES - 1];
const char *Info_ValueForKey(const char *s, const char *key);

// universal/surfaceflags.cpp (inlined)
static inline const char *Com_SurfaceTypeToName(int iTypeIndex)
{
	return (unsigned int)(iTypeIndex - 1) < NUM_SURFACE_TYPES - 1 ? surfaceTypes[iTypeIndex - 1].name : "default";
}

// 009631F0  bg_weapons.cpp:203 (1406444E0): <type>_<surface>'s number for each kind of surface
void BG_ParsePenetrationDepthTable(const char *penetrateType, float *table, const char *buffer)
{
	enum { CSPFT_FLOAT = 8 };
	char paramNames[NUM_SURFACE_TYPES][256];
	cspField_t paramFields[NUM_SURFACE_TYPES];
	for (int i = 0; i < NUM_SURFACE_TYPES; ++i)
	{
		if (Com_sprintf(paramNames[i], sizeof(paramNames[i]), "%s_%s", penetrateType, Com_SurfaceTypeToName(i)) < 0)
			Com_Error(ERR_DROP, "\x15" "Bullet penetration table param name [%s_%s] is to long.\n", penetrateType,
			          Com_SurfaceTypeToName(i));
		paramFields[i].szName = paramNames[i];
		paramFields[i].iOffset = i * sizeof(float);
		paramFields[i].iFieldType = CSPFT_FLOAT;
	}
	bool failed = false;  // ParseConfigStringToStruct, inlined
	for (const cspField_t &field : paramFields)
	{
		const char *value = Info_ValueForKey(buffer, field.szName);
		if (*value && !KeyValueToField(reinterpret_cast<unsigned char *>(table), &field, value, 0, nullptr, BG_StringCopy))
			failed = true;
	}
	if (failed)
		Com_Error(ERR_DROP, "\x15" "Error parsing bullet penetration table [%s].\n", penetrateType);
}
#endif
