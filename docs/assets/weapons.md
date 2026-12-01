# Weapons and movement

What the weapon fields mean and how the game combines them, from the code that uses them. The rules are read from
the PC server's code (`analysis/CoDMPServer_PC/pseudocode/bgame/bg_weapons*.cpp.c`, `bg_pmove.cpp.c`; its PDB names
every function and field), cited as `Function ADDRESS (file:line)`. The Store's own copies of these functions are not
all identified; the ones that are (below, "On the Store") do the same, checked by differential tests. The data itself is
the Store's: `tools/assets/view.py <exe> <zone> --type weapon` prints any weapon with these field names
(docs/assets/loader-translation.md), e.g. `common_patch_mp`'s `pdw57_mp`: clip 50, `iFireTime` 80 ms, damage
35/33/33/22/22/18.

## A weapon value

Gameplay code passes a `Weapon`, a 32-bit value, not a pointer (`BG_GetWeaponAttachments 00977E60`,
`BG_GetWeaponVariantDef 00973010`):

| bits | meaning |
|---|---|
| 0-7 | weapon index into `bg_weaponVariantDefs` (the `weapon` assets, `WeaponVariantDef`) |
| 8-13 | first attachment: index into the variant's `attachments` (0 = none) |
| 14-19 | second attachment |
| 20-25 | third attachment |

A variant (`WeaponVariantDef`, one per weapon name such as `pdw57_mp`) points at the shared `WeaponDef` (`weapDef`)
and lists its possible attachments (`attachments`, `WeaponAttachment`) and per-weapon attachment variants
(`attachmentUniques`, `WeaponAttachmentUnique`). Gameplay values come from three places: the variant (clip size,
reload times, ADS zoom and transitions, sway scales), the def (damage, fire time, spread, recoil, movement), and up to
three attachments.

## How attachments change a value

Every getter walks the weapon's attachments in order (first, second, third) and stops at the first empty slot. There
are four rules; which one a field uses is fixed by its getter.

**Multiply.** The result is the base value times each attachment's scale (each scale must be positive):

| value | base | attachment scale | getter |
|---|---|---|---|
| fire time | `WeaponDef.iFireTime` | `fFireTimeScale` | BG_GetFireTime 009796B0 (bg_weapons_util.cpp:1678) |
| reload | variant `iReloadTime` | `fReloadTimeScale` | BG_GetReloadTime 00979710 (:1698) |
| reload empty | variant `iReloadEmptyTime` | `fReloadEmptyTimeScale` | BG_GetReloadEmptyTime 00979770 (:1717) |
| reload add / quick / quick empty / quick add | the matching `iReload*Time` | the matching `fReload*TimeScale` | BG_GetReloadAddTime 009797D0 and the three after it (:1736-1793) |
| damage ranges | `WeaponDef.damageRange[]` | `fDamageRangeScale` | BG_GetDamageRangeScale 0097A070 (:2164) |
| ADS in / out time | variant `iAdsTransInTime` / `iAdsTransOutTime` | `fAdsTransInTimeScale` / `fAdsTransOutTimeScale` | BG_GetADSTransTimeScales 00979C10 (:1983) |
| hip spread min / max | the stance's spread (below) | `fHipSpreadMinScale` / `fHipSpreadMaxScale` | BG_GetHipSpreadScale 0097A3E0 (:2325) |
| ADS view-kick centring | variant `fAdsViewKickCenterSpeed` | `fAdsViewKickCenterSpeedScale` | BG_GetADSViewKickCenterSpeed 00979F30 (:2121) |
| ADS idle sway | `WeaponDef.fAdsIdleAmount` | `fAdsIdleAmountScale` | BG_GetADSIdleAmount 00979FD0 (:2141) |
| clip size | variant `iClipSize` | `clipSizeScale`, and the dvar `player_clipSizeMultiplier` | BG_GetClipSize 009714C0 (bg_weapons_ammo.cpp:932) |

Clip size rounds to nearest and is at least 1; a clip of 1 is never scaled. Times are truncated to whole
milliseconds.

**Override when not default.** An attachment replaces the value when its field differs from the default attachment's
(`bg_weaponAttachmentDefault`). Which attachment wins depends on the getter:
- the first one that differs: the zoom in / out fractions (BG_GetADSZoomInFrac 00979430, BG_GetADSZoomOutFrac
  009794A0), hip idle sway (BG_GetHipIdleAmount 0097A4C0) and the alternate scope's ADS times (00979B30, 00979BA0);
- the last one that differs: the ADS zoom FOVs `fAdsZoomFov1-3` (BG_GetADSZoomFOV 00979370), ADS recoil reduction
  rate and limit (BG_GetADSRecoilReduction 00979CE0), the ADS move speed `adsMoveSpeedScale` (0097A0F0; starting from
  the def's value when positive, else 1), and the gun's standing move and strafe rotation offsets (0097A530,
  0097A610; strafe rotation replaces only the roll).

**First attachment that has one.** The first attachment that sets the field decides it: fire type, only from a
stacked-fire attachment (BG_GetFireType 00979D70; the clip size then also comes from that attachment), penetration
type (BG_GetPenetrateType 00979E80), the whole sway set when the attachment's `swayOverride` is set
(BG_GetSwaySettings 00979510: max angle, lerp speed, pitch, yaw, horizontal and vertical scales), and flags such as
silenced (BG_IsSilenced 009787F0: the variant's own `bSilenced`, else any attachment's; none when the variant has
`bIgnoreAttachments`).

**Attachment uniques.** Values tied to a weapon-and-attachment pair come from `WeaponAttachmentUnique`, overriding
when they differ from the variant's first unique. Each attachment slot's unique is the attachment's own, or the
variant's first unique when it has none, except the third slot, which stays empty then
(BG_GetWeaponAttachmentUniques 00977ED0). They decide: hit-location damage multipliers (BG_GetWeaponHitLocationMultiplier
0097A8A0), first raise, alt raise / drop, reload ammo add and start add, the overlay materials and reticle, tracers
(BG_TracerType 00977F90, the enemy tracer when not friendly) and sounds (BG_GetOverriddenSound 00978C70, by a bit
mask of which sounds the unique overrides).

## Damage

`BG_GetWeaponDamageForRange 0097AD30 (bg_weapons_util.cpp:450)`: six ranges `damageRange[0..5]` (scaled by the
attachments' damage range scale) and six damages `damage[0..5]`. At or inside range 0 the damage is `damage[0]`;
beyond range 5 it is `damage[5]`; between two set ranges it is linear in distance between their damages. Ranges
under 0.001 are skipped, so a weapon can use fewer than six. The result is truncated to an integer. Hit locations then
scale it (`locationDamageMultipliers[hitLocation]`, 21 locations, through the attachment uniques as above).

The Store's `pdw57_mp` (`common_patch_mp`) shows how the data uses it: ranges 425, 426, 1000, 1001, 1350, 1351 with
damages 35, 33, 33, 22, 22, 18, so pairs one unit apart make steps rather than slopes: 35 to 425 units, 33 to 1,000,
22 to 1,350, then 18. Its multipliers are 1.0 except 1.1 for the head (`HITLOC_HEAD`, 2) and 0 for the gun and shield
(19, 20).

## Spread

Read from the Store's own code (SSE, so its constants survive; the server's x87 pseudocode loses some).

**The cone** (BG_GetSpreadForWeapon; Store 140644E50, server 0096ED80 bg_weapons.cpp:710) gives the hip spread
cone's minimum and maximum:
- By view height: between prone (11) and crouched (40), `(h - 11) / 29` of the way from the
  `fHipSpreadProneMin/Max` values to the `fHipSpreadDuckedMin/Max` values; above 40, `(h - 40) /
  (player_standingViewHeight - 40)` of the way from crouched to `fHipSpreadStandMin` / `hipSpreadStandMax`
  (60 standing). A spread override from script replaces both (state 2) or the maximum (state 1).
- A stacked-fire weapon (fire type 6, clip over 1) scales both by `decay ^ (clip size - 1)`, the decay being
  BG_GetStackFireAccuracyDecay's. With the Store's `tu12_zm_stack_fire_fix` set (default off) the exponent is
  `WeaponDef.stackFire - 1` instead.
- Then each attachment's `fHipSpreadMinScale` / `fHipSpreadMaxScale` multiply the minimum and the maximum, and the
  spread perk multiplies both by `perk_weapSpreadMultiplier` (0.65).

**Where in the cone** (`playerState.aimSpreadScale`, 0-255, at +0x588) moves every frame (PM_AdjustAimSpreadScale;
Store 140649F70, server 0096A120). With `frametime` in seconds:
- Growth per second: turning adds `(|dyaw| + |dpitch|) in degrees x 0.01 x fHipSpreadTurnAdd / frametime`;
  moving with movement input faster than `bg_aimSpreadMoveSpeedThreshold` (11 units/s) adds
  `horizontal speed x fHipSpreadMoveAdd / g_speed` (on a vehicle, its speed over the vehicle's own); being in the
  air adds 2.56. Not while fully aimed down the sights (except quick-scope handling).
- If anything grew it this frame, `aimSpreadScale += growth x frametime x 255` and it does not decay that frame.
  Otherwise it decays by `fHipSpreadDecayRate x frametime x 255`, the rate halved in the air and multiplied by
  `fHipSpreadDuckedDecay` or `fHipSpreadProneDecay` when crouched or prone.
- Each shot adds `fHipSpreadFireAdd x 255` (PM_Weapon_AddFiringAimSpreadScale, server 00965AD0), not when fully
  aimed down the sights.
- It is clamped to 0-255.

So a player moving above 11 units/s never recovers from hip spread until they slow down.

## Recoil (view kick)

BG_WeaponFireRecoil (Store 140650B40, server 0096E370 bg_weapons.cpp:7916), once per shot. Random numbers come from
the player's `holdrand` (the C runtime's LCG, `x * 214013 + 2531011`, its bits 17-31 over 32768), so client and
server agree.

- **Aimed down the sights** (the weapon fully raised to the sights): pitch kick is uniform between
  `fAdsViewKickPitchMin` and `fAdsViewKickPitchMax`, yaw between `fAdsViewKickYawMin` and `fAdsViewKickYawMax`.
  ADS recoil reduction (rate `fAdsRecoilReductionRate`, limit `fAdsRecoilReductionLimit`; an attachment whose value
  differs from the default attachment's replaces each) builds while firing: each consecutive shot adds the rate,
  otherwise it falls by `fAdsRecoilReturnRate` per second since the last shot, kept between 0 and the limit. The
  pitch and yaw ranges are scaled by `1 - reduction` before the roll. The minimum kick magnitude is
  `fAdsViewKickMinMagnitude x (1 - rate)`.
- **From the hip** the `fHipViewKick*` fields play the same part with no reduction; a dual-wielded pair (either hand
  firing, weapon states 6 or 0x28) uses the sum of both guns' ranges.
- If the kick's length is below the minimum magnitude, both components are scaled up to it.
- Pitch always kicks up: the result is `-|pitch| x percent`, where `percent` is 1, or
  `adsGunKickReducedKickPercent` / `hipGunKickReducedKickPercent` / 100 while the player's kick is restricted
  (`weaponRestrictKickTime` > 0).
- Charge-shot weapons (fire type 8) add `bg_chargeShotViewKickIncreasePerBullet` x pitch per charge level, capped at
  `bg_chargeShotMaxViewKick` once the level is over 1.
- The gun model itself kicks separately: `fAdsGunKickPitch/YawMin..Max` or `fHipGunKickPitch/YawMin..Max`, by the
  same random generator.

## Movement

The ground speed limit, from the Store's PM_GetMaxSpeed (14062A100; server 009481A0, bg_pmove.cpp:4441, whose
pseudocode loses the floats), starts from `g_speed` (190, `playerState.speed`) and multiplies:

| condition | factor |
|---|---|
| strafing only | `(player_strafeSpeedScale - 1) x 0.75 + 1` (0.85) |
| backward only | `player_backSpeedScale` (0.7) |
| forward or backward and strafing | `(player_strafeSpeedScale - 1) x 0.375 + 1` (0.925), and backward `player_backSpeedScale x 0.5 + 0.5` (0.85) |
| walking (the caller's flag) | 0.4 |
| sprinting | 1.5 (a constant here; the input scale uses `player_sprintSpeedScale`, also 1.5) |
| the weapon | `WeaponDef.moveSpeedScale`; the ADS move speed (BG_GetADSMoveSpeedScale) when the weapon has none or the player is aiming (pm_flags 0x40); in Zombies, with perk 0x25 while sprinting, at least 1.1 (PM_GetMoveSpeedScale, Store 1406240F0) |
| the stance | PM_CmdScaleForStance (Store 1406246E0): standing 1.0, crouched 0.65, prone 0.15 |
| script | `playerState.moveSpeedScaleMultiplier` |

The stance factor blends during stance changes: going prone blends from 0.65 to 0.15 over 600 ms, and other
changes between prone and crouched blend linearly by the view height's progress (140627EB0). The input scale
(PM_CmdScale_Walk, Store 140625970) applies the same backward and strafe scales to the movement keys and the same
weapon and stance factors.

Defaults of the movement and weapon dvars (`player_*`, `jump_*`, `bg_*`, `perk_*`): `tools/assets/dvars.py` compares
the server's registrations in `bg_misc.cpp`, `bg_jump.cpp` and `bg_perks.cpp` with the Store's, floats, bools and
integers. 254 have the same default and limits in both, among them:

| dvar | default | | dvar | default |
|---|---|---|---|---|
| `player_sprintSpeedScale` | 1.5 | | `friction` | 5.5 |
| `player_sprintTime` | 4.0 s | | `stopspeed` | 100 |
| `player_sprintMinTime` | 1.0 s | | `jump_height` | 39 |
| `player_sprintStrafeSpeedScale` | 0.667 | | `jump_stepSize` | 18 |
| `player_sprintThreshhold` | 185 | | `jump_spreadAdd` | 64 |
| `player_runThreshhold` | 110 | | `player_breath_hold_time` | 4.5 s |
| `player_strafeSpeedScale` | 0.8 | | `player_meleeRange` | 55 |
| `player_backSpeedScale` | 0.7 | | `perk_weapSpreadMultiplier` | 0.65 |
| `player_sliding_friction` | 1.5 | | `perk_weapRateMultiplier` | 0.75 |
| `player_sliding_wishspeed` | 4000 | | `perk_weapReloadMultiplier` | 0.5 |
| `player_sliding_velocity_cap` | 500 | | `perk_sprintMultiplier` | 2.0 |
| `player_standingViewHeight` | 60 | | `g_speed` (g_main_mp.cpp) | 190 |

Differences: the charge-shot queue (`bg_chargeShotMaxBulletsInQueue` 5 on the server, 3 in the Store;
`bg_chargeShotQueueTime` 128 ms and 500 ms; `bg_chargeShotFireWhenQueueReachesMax` and
`bg_chargeShotUseOneAmmoForMultipleBullets` true and false). `jump_slowdownEnable`, `disableLookAtEntityLogic` and
the two `tu7_clampMeleeCharge*` dvars depend on the session mode on the server and are true in the multiplayer Store
exe. The Store adds `tu12_zm_stack_fire_fix` (spread, above). The debug dvars, `player_view_pitch_*_ads` and a few
perk integers are not registered where the Store registers the rest.

## On the Store

Read in t6mp_msstore's pseudocode, by the fields they read at the Store's x64 offsets (`tools/assets/layout.py`):
the Store keeps the getters in the server's source order at 14065A440-14065CD90, each with BG_GetWeaponAttachments
inlined (the attachment slots from bits 8-13, 14-19 and 20-25 of the weapon value, indexes into the variant's
`attachments` at +0x30). `bg_weaponVariantDefs` is 14265D3B0 and `bg_weaponAttachmentDefault` 14265DBB0.

| server | Store | same rule |
|---|---|---|
| BG_IsSilenced, BG_IsDualMag | 14065A440, 14065A520 | variant flag, else any attachment's, unless `bIgnoreAttachments` |
| BG_GetADSZoomInFrac, ...OutFrac | 14065B060, 14065B120 | the first attachment that differs from the default |
| BG_GetFireTime | 14065B1E0 | `iFireTime` (def +0x634) x each `fFireTimeScale` (+0xC4), truncated |
| BG_GetReloadTime, ...EmptyTime, ...AddTime, ...QuickTime, ...QuickEmptyTime | 14065B2B0, 14065B380, 14065B450, 14065B520, 14065B5F0 | time x each scale (`fReloadTimeScale` +0xC8, ...) |
| BG_GetAltWeapon | 14065B6C0 | an alt-mode weapon switches back to its own alternate; otherwise the first attachment unique with an alternate weapon decides; the attachment bits are kept |
| BG_GetFireType, BG_GetStackFireAccuracyDecay, BG_GetPenetrateType | 14065BB40, 14065BC00, 14065BCC0 | first attachment that sets it |
| BG_GetADSViewKickCenterSpeed, BG_GetADSIdleAmount, BG_GetDamageRangeScale | 14065BE50, 14065BF10, 14065BFD0 | multiply |
| BG_GetADSMoveSpeedScale | 14065C080 | the def's +0x75C when positive, else 1; the last attachment's +0xA4 that differs from the default's |
| BG_GetAltRaiseTime, BG_GetHipIdleAmount, BG_GetDpadIcon | 14065C260, 14065C530, 14065C7E0 | uniques / first differing / uniques |

BG_GetWeaponDamageForRange is inlined into the Store's bullet-hit function 140256A60: the same six ranges (def
+0x5AC) and damages (+0x594), ranges under 0.001 skipped, linear between set ranges, scaled by 14065BFD0; the
caller then multiplies by its own damage scale.

Every getter in the table is reconstructed, with BG_GetWeaponAttachmentUniques and BG_GetAttachmentUnique (`src/bgame/bg_weapons_util.cpp`, `bg_weapons_def.cpp`,
with the layouts in `include/bgame/bg_public.h`) and match both the server and the Store on every input of
`tests/differential/test_bg_weapons_util.py`: a generated weapon table exercising each rule, including the server's
asserts on non-positive scales. records/names.tsv and functions.tsv carry them.

## Next

- The getters not yet found in the Store's block (zoom FOV, sway, ADS transition scales, recoil reduction, hip
  spread scale, clip size; some are inlined into their callers), then spread, recoil and movement on the Store (its SSE code keeps the constants the
  server's x87 pseudocode loses).
- Fire timing beyond `iFireTime`: burst, fire delay, rechamber, charge shot (PM_Weapon_FireWeapon and its callers).
- Melee, lunge and penetration (BG_GetSurfacePenetrationDepth and the penetration table).
