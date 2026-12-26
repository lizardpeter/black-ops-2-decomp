// bgame/: the shared game state the client reads. Structures list their fields up to the last one reconstructed
// code uses, at the server PDB's offsets (static_asserts), then pad to the full size.
#pragma once

#include "universal/q_shared.h"

enum pmtype_t
{
	PM_NORMAL = 0,
	PM_NORMAL_LINKED = 1,
	PM_NOCLIP = 2,
	PM_UFO = 3,
	PM_MPVIEWER = 4,
	PM_SPECTATOR = 5,
	PM_INTERMISSION = 6,
};

union hudelem_color_t
{
	struct
	{
		unsigned char r;
		unsigned char g;
		unsigned char b;
		unsigned char a;
	};
	int rgba;
};

// A HUD element as the snapshot carries it (0x7C bytes, no pointers: the same in every build).
struct hudelem_s
{
	float x;
	float y;
	float z;
	float fontScale;
	float fromFontScale;
	int fontScaleStartTime;
	hudelem_color_t color;
	hudelem_color_t fromColor;     // what a fade starts from
	int fadeStartTime;
	int scaleStartTime;
	float fromX;
	float fromY;
	int moveStartTime;
	int time;
	int duration;
	float value;
	float sort;
	hudelem_color_t glowColor;
	int fxBirthTime;
	unsigned int flags;
	short targetEntNum;
	short fontScaleTime;
	short fadeTime;                // milliseconds
	short label;
	short width;
	short height;
	short fromWidth;
	short fromHeight;
	short scaleTime;
	short moveTime;
	short text;
	unsigned short fxLetterTime;
	unsigned short fxDecayStartTime;
	unsigned short fxDecayDuration;
	unsigned short fxRedactDecayStartTime;
	unsigned short fxRedactDecayDuration;
	unsigned char type;            // 0: not in use (MSG_ReadDeltaHudElems clears the elements after the last in use)
	unsigned char font;
	unsigned char alignOrg;
	unsigned char alignScreen;
	unsigned char materialIndex;
	unsigned char offscreenMaterialIdx;
	unsigned char fromAlignOrg;
	unsigned char fromAlignScreen;
	unsigned char soundID;
	char ui3dWindow;
};
static_assert(sizeof(hudelem_s) == 0x7C, "hudelem_s");
static_assert(__builtin_offsetof(hudelem_s, fontScaleStartTime) == 0x14, "hudelem_s.fontScaleStartTime");
static_assert(__builtin_offsetof(hudelem_s, fadeStartTime) == 0x20, "hudelem_s.fadeStartTime");
static_assert(__builtin_offsetof(hudelem_s, scaleStartTime) == 0x24, "hudelem_s.scaleStartTime");
static_assert(__builtin_offsetof(hudelem_s, moveStartTime) == 0x30, "hudelem_s.moveStartTime");
static_assert(__builtin_offsetof(hudelem_s, time) == 0x34, "hudelem_s.time");
static_assert(__builtin_offsetof(hudelem_s, fxBirthTime) == 0x48, "hudelem_s.fxBirthTime");
static_assert(__builtin_offsetof(hudelem_s, flags) == 0x4C, "hudelem_s.flags");
static_assert(__builtin_offsetof(hudelem_s, fontScaleTime) == 0x52, "hudelem_s.fontScaleTime");
static_assert(__builtin_offsetof(hudelem_s, scaleTime) == 0x60, "hudelem_s.scaleTime");
static_assert(__builtin_offsetof(hudelem_s, moveTime) == 0x62, "hudelem_s.moveTime");
static_assert(__builtin_offsetof(hudelem_s, fxDecayStartTime) == 0x68, "hudelem_s.fxDecayStartTime");
static_assert(__builtin_offsetof(hudelem_s, fxDecayDuration) == 0x6A, "hudelem_s.fxDecayDuration");
static_assert(__builtin_offsetof(hudelem_s, type) == 0x70, "hudelem_s.type");
static_assert(__builtin_offsetof(hudelem_s, fadeTime) == 0x54, "hudelem_s.fadeTime");

struct PlayerVehicleState
{
	vec3_t origin;
	vec3_t angles;
	vec3_t velocity;
	vec3_t angVelocity;
	float tilt[2];
	float tiltVelocity[2];
	float targetHeightDelta;
	float lastGroundHeight;
	int entity;
	int flags;
	bool fullPhysics;
};
static_assert(sizeof(PlayerVehicleState) == 0x54, "PlayerVehicleState");
static_assert(__builtin_offsetof(PlayerVehicleState, entity) == 0x48, "PlayerVehicleState.entity");

struct PlayerHeldWeapon
{
	Weapon weapon;
	unsigned int options;  // renderOptions_s
	float heatPercent;
	int fuelTankTime;
	int adsZoomSelect;
	bool overHeating;
	bool needsRechamber;
	bool heldBefore;
	bool quickReload;
	bool blockWeaponPickup;
	unsigned char model;
};
static_assert(sizeof(PlayerHeldWeapon) == 0x1C, "PlayerHeldWeapon");
static_assert(__builtin_offsetof(PlayerHeldWeapon, model) == 0x19, "PlayerHeldWeapon.model");

struct AmmoPool
{
	int count;
};

struct AmmoClip
{
	int count;
};

struct objective_t
{
	int state;  // objectiveState_t
	vec3_t origin;
	short entNum;
	vec2_t size;
	int icon;
	short ownerNum;
	unsigned short name;
	short teamMask;
	unsigned char progress;
	int clientUseMask[1];
	unsigned char gamemodeFlags;
	unsigned char flags;
	unsigned char teamNum;
};
static_assert(sizeof(objective_t) == 0x30, "objective_t");
static_assert(__builtin_offsetof(objective_t, size) == 0x14, "objective_t.size");
static_assert(__builtin_offsetof(objective_t, icon) == 0x1C, "objective_t.icon");
static_assert(__builtin_offsetof(objective_t, name) == 0x22, "objective_t.name");
static_assert(__builtin_offsetof(objective_t, teamMask) == 0x24, "objective_t.teamMask");
static_assert(__builtin_offsetof(objective_t, progress) == 0x26, "objective_t.progress");
static_assert(__builtin_offsetof(objective_t, clientUseMask) == 0x28, "objective_t.clientUseMask");
static_assert(__builtin_offsetof(objective_t, gamemodeFlags) == 0x2C, "objective_t.gamemodeFlags");
static_assert(__builtin_offsetof(objective_t, teamNum) == 0x2E, "objective_t.teamNum");

struct playerState_s
{
	int commandTime;
	int pm_type;
	int bobCycle;
	int pm_flags;
	long long weapFlags;
	int otherFlags;
	unsigned char unknown1C[0x28 - 0x1C];
	vec3_t origin;
	vec3_t velocity;
	unsigned char unknown40[0x4C - 0x40];
	int weaponTime;       // milliseconds until the weapon's state ends
	int weaponDelay;      // milliseconds until its action happens (a shot, a grenade's release)
	int weaponTimeLeft;   // the same two for a dual-wielded left gun
	int weaponDelayLeft;
	int weaponIdleTime;
	unsigned char unknown60[0x64 - 0x60];
	int throwBackGrenadeOwner;
	int throwBackGrenadeTimeLeft;
	int weaponRestrictKickTime;
	bool mountAvailable;
	bool bRunLeftGun;     // PM_Weapon is running for the left gun
	unsigned char unknown72[0x84 - 0x72];
	bool bThirdPerson;
	unsigned char unknown85[0x90 - 0x85];
	float leanf;
	int speed;
	vec3_t delta_angles;
	int groundEntityNum;
	int moverEntityNum;
	int moverTimestamp;
	unsigned char unknownB0[0xC0 - 0xB0];  // groundType, vLadderVec
	int jumpTime;
	unsigned char unknownC4[0xD8 - 0xC4];
	short legsAnim;
	short torsoAnim;
	unsigned char unknownDC[0xF8 - 0xDC];
	int movementDir;
	int eFlags;
	int eFlags2;
	PlayerVehicleState vehicleState;
	short predictableEventSequence;
	unsigned char unknown15A[0x15C - 0x15A];
	int predictableEvents[4];
	unsigned int predictableEventParms[4];
	short unpredictableEventSequence;
	short unpredictableEventSequenceOld;
	int unpredictableEvents[4];
	unsigned int unpredictableEventParms[4];
	int clientNum;  // ClientNum_t; Demo_ReadPacketClients 1405EC8E0 compares it with the client's number
	Weapon offHandWeapon;
	int offhandSecondary;
	int offhandPrimary;
	unsigned int renderOptions;  // renderOptions_s.s
	unsigned char unknown1B4[4];
	Weapon weapon;
	Weapon lastStandPrevWeapon;
	Weapon lastWeaponAltModeSwitch;
	Weapon stowedWeapon;
	unsigned char unknown1C8[4];
	Weapon meleeWeapon;
	int weaponstate;
	int weaponstateLeft;
	unsigned int weaponShotCount;
	unsigned int weaponShotCountLeft;
	float fWeaponPosFrac;  // 0 at the hip, 1 aimed down the sights
	unsigned char unknown1E4[0x1E8 - 0x1E4];
	int spreadOverride;
	int spreadOverrideState;
	float weaponSpinLerp;
	int viewmodelIndex;
	vec3_t viewangles;
	int viewHeightTarget;
	float viewHeightCurrent;
	int viewHeightLerpTime;    // when it started to change
	int viewHeightLerpTarget;
	int viewHeightLerpDown;
	vec2_t viewAngleClampBase;
	vec2_t viewAngleClampRange;
	unsigned char unknown228[0x238 - 0x228];
	int stats[4];
	PlayerHeldWeapon heldWeapons[15];
	AmmoPool ammoNotInClip[15];
	AmmoClip ammoInClip[15];
	unsigned char unknown464[0x474 - 0x464];
	short viewlocked_entNum;
	unsigned char unknown476[0x478 - 0x476];
	int vehiclePos;
	unsigned char unknown47C[0x484 - 0x47C];
	int linkFlags;
	vec3_t linkAngles;
	int cursorHint;
	int cursorHintString;
	int cursorHintEntIndex;
	unsigned char unknown4A0[0x4B0 - 0x4A0];
	int locationSelectionInfo;
	int locationSelectionType;  // locSel_t
	int sprintButtonUpRequired;  // sprintState, to lastSprintEnd
	unsigned char unknown4BC[0x4C0 - 0x4BC];
	int lastSprintStart;
	int lastSprintEnd;
	unsigned char unknown4C8[0x4CC - 0x4C8];
	int sprintDuration;  // sprintState: what the setsprintduration and setsprintcooldown commands set, milliseconds
	int sprintCooldown;
	int lastDtpEnd;  // when the last dive to prone ended
	unsigned char unknown4D8[0x4E0 - 0x4D8];
	float holdBreathScale;
	unsigned char unknown4E4[4];
	int chargeShotTimer;
	unsigned int chargeShotLevel;
	unsigned int shotsFiredFromChamber;
	unsigned char unknown4F4[0x50C - 0x4F4];
	float moveSpeedScaleMultiplier;
	float mantleYaw;
	int mantleTimer;
	int mantleTransIndex;
	int mantleFlags;                          // mantleState.flags
	unsigned char unknown520[0x530 - 0x520];
	int meleeChargeEnt;
	int meleeChargeDist;
	int meleeChargeTime;
	int weapLockFlags;
	int weapLockedEntnum;
	unsigned char unknown544[4];
	unsigned int perks[2];
	int actionSlotType[4];  // ActionSlotType: 1 a weapon (actionSlotParam), 2 the weapon's other mode, 3 night vision
	int actionSlotParam[4];  // ActionSlotParam: a Weapon
	Weapon inventoryWeapon;
	unsigned char unknown574[0x580 - 0x574];
	int weapAnim;
	int weapAnimLeft;
	float aimSpreadScale;
	int shellshockIndex;
	int shellshockTime;
	int shellshockDuration;
	unsigned char unknown598[0x5B0 - 0x598];
	float dofViewmodelStart;
	float dofViewmodelEnd;
	int waterlevel;
	int smokeColorIndex;
	int hudElemLastAssignedSoundID;
	int adsZoomSelect;
	int adsZoomLatchTime;
	bool adsZoomLatchState;
	int adsPrevZoomSelect;
	int adsPrevZoomSelectTime;
	unsigned char unknown5D8[4];
	float visionSetLerpRatio;
	int poisoned;
	int binoculars;
	unsigned char unknown5E8[4];
	objective_t objective[32];
	int deltaTime;
	unsigned char unknownBF0[0xBFC - 0xBF0];  // killCamEntity, killCamTargetEntity, introShotsFired
	struct
	{
		hudelem_s current[31];
		hudelem_s archival[31];
	} hud;
	unsigned char unknown2A04[0x2A08 - 0x2A04];
};
static_assert(__builtin_offsetof(playerState_s, legsAnim) == 0xD8, "playerState_s.legsAnim");
static_assert(__builtin_offsetof(playerState_s, torsoAnim) == 0xDA, "playerState_s.torsoAnim");
static_assert(sizeof(playerState_s) == 0x2A08, "playerState_s");
static_assert(__builtin_offsetof(playerState_s, eFlags) == 0xFC, "playerState_s.eFlags");
static_assert(__builtin_offsetof(playerState_s, otherFlags) == 0x18, "playerState_s.otherFlags");
static_assert(__builtin_offsetof(playerState_s, weaponTime) == 0x4C, "playerState_s.weaponTime");
static_assert(__builtin_offsetof(playerState_s, weaponRestrictKickTime) == 0x6C, "playerState_s.weaponRestrictKickTime");
static_assert(__builtin_offsetof(playerState_s, bRunLeftGun) == 0x71, "playerState_s.bRunLeftGun");
static_assert(__builtin_offsetof(playerState_s, moverTimestamp) == 0xAC, "playerState_s.moverTimestamp");
static_assert(__builtin_offsetof(playerState_s, offHandWeapon) == 0x1A4, "playerState_s.offHandWeapon");
static_assert(__builtin_offsetof(playerState_s, weaponShotCountLeft) == 0x1DC, "playerState_s.weaponShotCountLeft");
static_assert(__builtin_offsetof(playerState_s, fWeaponPosFrac) == 0x1E0, "playerState_s.fWeaponPosFrac");
static_assert(__builtin_offsetof(playerState_s, perks) == 0x548, "playerState_s.perks");
static_assert(__builtin_offsetof(playerState_s, weapAnim) == 0x580, "playerState_s.weapAnim");
static_assert(__builtin_offsetof(playerState_s, shellshockIndex) == 0x58C, "playerState_s.shellshockIndex");
static_assert(__builtin_offsetof(playerState_s, visionSetLerpRatio) == 0x5DC, "playerState_s.visionSetLerpRatio");
static_assert(__builtin_offsetof(playerState_s, poisoned) == 0x5E0, "playerState_s.poisoned");
static_assert(__builtin_offsetof(playerState_s, binoculars) == 0x5E4, "playerState_s.binoculars");
static_assert(__builtin_offsetof(playerState_s, shellshockTime) == 0x590, "playerState_s.shellshockTime");
static_assert(__builtin_offsetof(playerState_s, shellshockDuration) == 0x594, "playerState_s.shellshockDuration");
static_assert(__builtin_offsetof(playerState_s, deltaTime) == 0xBEC, "playerState_s.deltaTime");
static_assert(__builtin_offsetof(playerState_s, jumpTime) == 0xC0, "playerState_s.jumpTime");
static_assert(__builtin_offsetof(playerState_s, lastDtpEnd) == 0x4D4, "playerState_s.lastDtpEnd");
static_assert(__builtin_offsetof(playerState_s, moveSpeedScaleMultiplier) == 0x50C, "playerState_s.moveSpeedScaleMultiplier");
static_assert(__builtin_offsetof(playerState_s, mantleTimer) == 0x514, "playerState_s.mantleTimer");
static_assert(__builtin_offsetof(playerState_s, mantleFlags) == 0x51C, "playerState_s.mantleFlags");
static_assert(__builtin_offsetof(playerState_s, meleeChargeEnt) == 0x530, "playerState_s.meleeChargeEnt");
static_assert(__builtin_offsetof(playerState_s, waterlevel) == 0x5B8, "playerState_s.waterlevel");
static_assert(__builtin_offsetof(playerState_s, delta_angles) == 0x98, "playerState_s.delta_angles");
static_assert(__builtin_offsetof(playerState_s, viewangles) == 0x1F8, "playerState_s.viewangles");
static_assert(__builtin_offsetof(playerState_s, vehiclePos) == 0x478, "playerState_s.vehiclePos");
static_assert(__builtin_offsetof(playerState_s, cursorHint) == 0x494, "playerState_s.cursorHint");
static_assert(__builtin_offsetof(playerState_s, weapon) == 0x1B8, "playerState_s.weapon");
static_assert(__builtin_offsetof(playerState_s, stowedWeapon) == 0x1C4, "playerState_s.stowedWeapon");
static_assert(__builtin_offsetof(playerState_s, clientNum) == 0x1A0, "playerState_s.clientNum");
static_assert(__builtin_offsetof(playerState_s, viewHeightCurrent) == 0x208, "playerState_s.viewHeightCurrent");
static_assert(__builtin_offsetof(playerState_s, inventoryWeapon) == 0x570, "playerState_s.inventoryWeapon");
static_assert(__builtin_offsetof(playerState_s, renderOptions) == 0x1B0, "playerState_s.renderOptions");
static_assert(__builtin_offsetof(playerState_s, locationSelectionInfo) == 0x4B0, "playerState_s.locationSelectionInfo");
static_assert(__builtin_offsetof(playerState_s, locationSelectionType) == 0x4B4, "playerState_s.locationSelectionType");
static_assert(__builtin_offsetof(playerState_s, sprintButtonUpRequired) == 0x4B8, "playerState_s.sprintButtonUpRequired");
static_assert(__builtin_offsetof(playerState_s, weapLockFlags) == 0x53C, "playerState_s.weapLockFlags");
static_assert(__builtin_offsetof(playerState_s, weapLockedEntnum) == 0x540, "playerState_s.weapLockedEntnum");
static_assert(__builtin_offsetof(playerState_s, aimSpreadScale) == 0x588, "playerState_s.aimSpreadScale");
static_assert(__builtin_offsetof(playerState_s, weaponSpinLerp) == 0x1F0, "playerState_s.weaponSpinLerp");
static_assert(__builtin_offsetof(playerState_s, lastStandPrevWeapon) == 0x1BC, "playerState_s.lastStandPrevWeapon");
static_assert(__builtin_offsetof(playerState_s, weaponstate) == 0x1D0, "playerState_s.weaponstate");
static_assert(__builtin_offsetof(playerState_s, linkFlags) == 0x484, "playerState_s.linkFlags");
static_assert(__builtin_offsetof(playerState_s, origin) == 0x28, "playerState_s.origin");
static_assert(__builtin_offsetof(playerState_s, movementDir) == 0xF8, "playerState_s.movementDir");
static_assert(__builtin_offsetof(playerState_s, vehicleState) == 0x104, "playerState_s.vehicleState");
static_assert(__builtin_offsetof(playerState_s, stats) == 0x238, "playerState_s.stats");
static_assert(__builtin_offsetof(playerState_s, heldWeapons) == 0x248, "playerState_s.heldWeapons");
static_assert(__builtin_offsetof(playerState_s, ammoNotInClip) == 0x3EC, "playerState_s.ammoNotInClip");
static_assert(__builtin_offsetof(playerState_s, ammoInClip) == 0x428, "playerState_s.ammoInClip");
static_assert(__builtin_offsetof(playerState_s, adsZoomSelect) == 0x5C4, "playerState_s.adsZoomSelect");
static_assert(__builtin_offsetof(playerState_s, adsZoomLatchState) == 0x5CC, "playerState_s.adsZoomLatchState");
static_assert(__builtin_offsetof(playerState_s, adsPrevZoomSelectTime) == 0x5D4, "playerState_s.adsPrevZoomSelectTime");
static_assert(__builtin_offsetof(playerState_s, objective) == 0x5EC, "playerState_s.objective");
static_assert(__builtin_offsetof(playerState_s, hud) == 0xBFC, "playerState_s.hud");
static_assert(__builtin_offsetof(playerState_s, hud.archival) == 0x1B00, "playerState_s.hud.archival");
static_assert(__builtin_offsetof(playerState_s, predictableEventSequence) == 0x158, "playerState_s.predictableEventSequence");
static_assert(__builtin_offsetof(playerState_s, predictableEvents) == 0x15C, "playerState_s.predictableEvents");
static_assert(__builtin_offsetof(playerState_s, predictableEventParms) == 0x16C, "playerState_s.predictableEventParms");
static_assert(__builtin_offsetof(playerState_s, meleeWeapon) == 0x1CC, "playerState_s.meleeWeapon");
static_assert(__builtin_offsetof(playerState_s, holdBreathScale) == 0x4E0, "playerState_s.holdBreathScale");
static_assert(__builtin_offsetof(playerState_s, chargeShotTimer) == 0x4E8, "playerState_s.chargeShotTimer");
static_assert(__builtin_offsetof(playerState_s, chargeShotLevel) == 0x4EC, "playerState_s.chargeShotLevel");
static_assert(__builtin_offsetof(playerState_s, shotsFiredFromChamber) == 0x4F0, "playerState_s.shotsFiredFromChamber");
static_assert(__builtin_offsetof(playerState_s, waterlevel) == 0x5B8, "playerState_s.waterlevel");
static_assert(__builtin_offsetof(playerState_s, lastWeaponAltModeSwitch) == 0x1C0, "playerState_s.lastWeaponAltModeSwitch");
static_assert(__builtin_offsetof(playerState_s, throwBackGrenadeOwner) == 0x64, "playerState_s.throwBackGrenadeOwner");
static_assert(__builtin_offsetof(playerState_s, throwBackGrenadeTimeLeft) == 0x68, "playerState_s.throwBackGrenadeTimeLeft");
static_assert(__builtin_offsetof(playerState_s, smokeColorIndex) == 0x5BC, "playerState_s.smokeColorIndex");

enum
{
	WEAPON_DEPLOYED = 0x2C,   // playerState_s.weaponstate (weaponstate_t)
	POF_NO_MOVE_INPUT = 0x400,   // playerState_s.otherFlags: the mouse may not move the player (descriptive)
	EF2_VIEW_LOCKED = 0x40000,   // playerState_s.eFlags2: the mouse may not turn the view (descriptive)
	PMF_FROZEN = 0x800,       // playerState_s.pm_flags: no view control (CoD4's name; CL_AdjustAngles tests it)
	PMF_SPRINTING = 0x8000,   // playerState_s.pm_flags (as cl_input.cpp tests it)
	EF_VEHICLE_DRIVER = 0x4000,  // playerState_s.eFlags: the stance key works the vehicle (as cl_input.cpp tests it)
};

enum weapFireType_t
{
	WEAPON_FIRETYPE_FULLAUTO = 0,
	WEAPON_FIRETYPE_SINGLESHOT = 1,
	WEAPON_FIRETYPE_BURSTFIRE2 = 2,
	WEAPON_FIRETYPE_BURSTFIRE3 = 3,
	WEAPON_FIRETYPE_BURSTFIRE4 = 4,
	WEAPON_FIRETYPE_BURSTFIRE5 = 5,
	WEAPON_FIRETYPE_STACKED = 6,
	WEAPON_FIRETYPE_MINIGUN = 7,
	WEAPON_FIRETYPE_CHARGESHOT = 8,
	WEAPON_FIRETYPE_JETGUN = 9,
};

enum weapClass_t
{
	WEAPCLASS_PISTOL = 4,
	WEAPCLASS_GRENADE = 5,
	WEAPCLASS_MELEE = 11,
	WEAPCLASS_KILLSTREAK_ALT_STORED_WEAPON = 12,
	WEAPCLASS_PISTOL_SPREAD = 13,
};

enum weapType_t
{
	WEAPTYPE_BULLET = 0,
	WEAPTYPE_GRENADE = 1,
	WEAPTYPE_PROJECTILE = 2,
	WEAPTYPE_BINOCULARS = 3,
	WEAPTYPE_GAS = 4,
	WEAPTYPE_BOMB = 5,
	WEAPTYPE_MINE = 6,
	WEAPTYPE_MELEE = 7,
	WEAPTYPE_RIOTSHIELD = 8,
};

enum PenetrateType
{
	PENETRATE_TYPE_NONE = 0,
	PENETRATE_TYPE_SMALL = 1,
	PENETRATE_TYPE_MEDIUM = 2,
	PENETRATE_TYPE_LARGE = 3,
};

enum weapInventoryType_t
{
	WEAPINVENTORY_PRIMARY = 0,
	WEAPINVENTORY_OFFHAND = 1,
	WEAPINVENTORY_ITEM = 2,
	WEAPINVENTORY_ALTMODE = 3,
	WEAPINVENTORY_MELEE = 4,
	WEAPINVENTORY_DWLEFTHAND = 5,
};

enum weaponIconRatioType_t
{
	WEAPON_ICON_RATIO_1TO1 = 0,
	WEAPON_ICON_RATIO_2TO1 = 1,
	WEAPON_ICON_RATIO_4TO1 = 2,
};

struct Material;

enum eAttachment
{
	ATTACHMENT_SILENCER = 0x17,
	ATTACHMENT_STACKFIRE = 0x18,
	ATTACHMENT_VZOOM = 0x1D,
};

// The weapon structures differ between the x86 builds and the Store's x64 build only by pointer size: the offsets
// are the server PDB's (x86) and the x64 layout predicted from it (analysis/CoDMPServer_PC/pdb/layout_x64), which the
// Store's own getters read at the same places (docs/assets/weapons.md, "On the Store"). T6_OFF picks one.
// By pointer size, not by target OS: the native replay tests (tests/replay) compile the Store's layouts for a 64-bit
// Linux host.
#if defined(_WIN64) || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 8)
#define T6_OFF(x86, x64) (x64)
#else
#define T6_OFF(x86, x64) (x86)
#endif

struct WeaponDef
{
	const char *szOverlayName;
	struct XModel **gunXModel;  // one a model variant
	unsigned char unknown8[T6_OFF(0x10, 0x20)];
	int playerAnimType;
	weapType_t weapType;
	weapClass_t weapClass;
	PenetrateType penetrateType;
	unsigned char unknown28[T6_OFF(0x4, 0x4)];
	weapInventoryType_t inventoryType;
	weapFireType_t fireType;
	unsigned char unknown34[T6_OFF(0x10, 0x14)];
	int iJamFireTime;
	int overheatWeapon;
	float overheatRate;
	float cooldownRate;
	float overheatEndVal;
	bool coolWhileFiring;
	bool fuelTankWeapon;
	unsigned char unknown5A[T6_OFF(0x6, 0x6)];
	int offhandClass;  // OFFHAND_CLASS_NONE (0) for a weapon that isn't an offhand
	int offhandSlot;   // OffhandSlot: 3 equipment, 4 a specific use
	unsigned char unknown68[T6_OFF(0x2C, 0x3C)];
	const char *pickupSound;
	const char *pickupSoundPlayer;
	unsigned char unknown9C[T6_OFF(0x14, 0x28)];
	const char *fireSound;
	const char *fireSoundPlayer;
	unsigned char unknownB8[T6_OFF(0x38, 0x70)];
	const char *crackSound;
	const char *whizbySound;
	unsigned char unknownF8[T6_OFF(0x130, 0x218)];
	vec3_t vStandMove;
	vec3_t vStandRot;
	vec3_t vDuckedOfs;
	vec3_t vDuckedMove;
	unsigned char unknown258[T6_OFF(0x20, 0x20)];
	float fDuckedSprintCycleScale;
	vec3_t vSprintOfs;
	vec3_t vSprintRot;
	vec2_t vSprintBob;
	float fSprintCycleScale;
	unsigned char unknown2A0[T6_OFF(0x18, 0x18)];
	vec3_t vRideOfs;
	vec3_t vRideRot;
	vec3_t vDtpOfs;
	vec3_t vDtpRot;
	vec2_t vDtpBob;
	float fDtpCycleScale;
	vec3_t vMantleOfs;
	vec3_t vMantleRot;
	vec3_t vSlideOfs;
	vec3_t vSlideRot;
	vec3_t vDuckedRot;
	vec3_t vProneOfs;
	vec3_t vProneMove;
	vec3_t vProneRot;
	vec3_t vStrafeMove;
	vec3_t vStrafeRot;
	float fPosMoveRate;
	float fPosProneMoveRate;
	float fStandMoveMinSpeed;
	float fDuckedMoveMinSpeed;
	float fProneMoveMinSpeed;
	float fPosRotRate;
	float fPosProneRotRate;
	unsigned char unknown388[T6_OFF(0xC, 0x10)];
	XModel **worldModel;
	unsigned char unknown398[T6_OFF(0x30, 0x58)];
	int iStartAmmo;
	int iMaxAmmo;
	int shotCount;
	const char *szSharedAmmoCapName;
	int iSharedAmmoCapIndex;
	int iSharedAmmoCap;
	bool unlimitedAmmo;
	bool ammoCountClipRelative;
	int damage[6];
	float damageRange[6];
	unsigned char unknown414[T6_OFF(0x1C, 0x1C)];
	int iFireDelay;
	unsigned char unknown434[T6_OFF(0x8, 0x8)];
	int iDetonateDelay;
	unsigned char unknown440[T6_OFF(0x28, 0x44)];
	int iFireTime;
	unsigned char unknown46C[T6_OFF(0xC, 0xC)];
	int iHoldFireTime;
	int iDetonateTime;
	unsigned char unknown480[T6_OFF(0x4, 0x4)];
	int iBurstDelayTime;
	unsigned char unknown488[T6_OFF(0x14, 0x14)];
	int iReloadAddTime;
	unsigned char unknown4A0[T6_OFF(0x18, 0x18)];
	int iDropTime;
	int iRaiseTime;
	int iAltDropTime;
	int quickDropTime;
	int quickRaiseTime;
	int iFirstRaiseTime;
	unsigned char unknown4D0[T6_OFF(0x8, 0x8)];
	int sprintInTime;
	unsigned char unknown4DC[T6_OFF(0x4, 0x4)];
	int sprintOutTime;
	unsigned char unknown4E4[T6_OFF(0x18, 0x18)];
	int dtpInTime;
	unsigned char unknown500[T6_OFF(0x4, 0x4)];
	int dtpOutTime;
	int crawlInTime;
	unsigned char unknown50C[T6_OFF(0x10, 0x10)];
	int crawlOutFireTime;
	int crawlOutTime;
	int slideInTime;
	unsigned char unknown528[T6_OFF(0x24, 0x24)];
	int fuseTime;
	int aiFuseTime;
	int lockOnRadius;
	int lockOnSpeed;
	unsigned char unknown55C;
	bool noAdsWhenMagEmpty;
	unsigned char unknown55E[T6_OFF(0x2, 0x2)];
	unsigned int stackFire;
	unsigned char unknown564[T6_OFF(0x4, 0x4)];
	float stackFireAccuracyDecay;
	unsigned char unknown56C[T6_OFF(0x1C, 0x20)];
	float moveSpeedScale;
	float adsMoveSpeedScale;
	float sprintDurationScale;
	int overlayReticle;  // weapOverlayReticle_t
	unsigned char unknown598[T6_OFF(0xC, 0xC)];
	float fAdsBobFactor;
	unsigned char unknown5A8[T6_OFF(0x3C, 0x3C)];
	float fAdsIdleAmount;
	float fHipIdleAmount;
	float adsIdleSpeed;
	float hipIdleSpeed;
	float fIdleCrouchFactor;
	float fIdleProneFactor;
	float fGunMaxPitch;
	float fGunMaxYaw;
	float swayMaxAngle;
	float swayLerpSpeed;
	float swayPitchScale;
	float swayYawScale;
	float swayHorizScale;
	float swayVertScale;
	float swayShellShockScale;
	float adsSwayMaxAngle;
	float adsSwayLerpSpeed;
	float adsSwayPitchScale;
	float adsSwayYawScale;
	bool sharedAmmo;
	unsigned char unknown631[T6_OFF(0x3, 0x3)];
	bool bBoltAction;
	unsigned char unknown635[T6_OFF(0x2, 0x2)];
	bool bIsCarriedKillstreakWeapon;
	bool aimDownSight;
	unsigned char unknown639[T6_OFF(0xC, 0xC)];
	bool bClipOnly;
	bool bCanUseInVehicle;
	unsigned char unknown647[T6_OFF(0x4, 0x4)];
	bool laserSight;
	unsigned char unknown64C[T6_OFF(0x2, 0x2)];
	bool bHasBayonet;
	bool bDualWield;
	unsigned char unknown650[T6_OFF(0x1, 0x1)];
	bool bThrowBack;
	bool bRetrievable;
	bool bDieOnRespawn;
	unsigned char unknown654[T6_OFF(0x8, 0x8)];
	bool bAltWeaponAdsOnly;
	bool bAltWeaponDisableSwitching;
	unsigned char unknown65E[T6_OFF(0xB, 0xF)];
	bool bNoPartialReload;
	bool bSegmentedReload;
	unsigned char unknown66B[T6_OFF(0x1, 0x1)];
	int iReloadAmmoAdd;
	int iReloadStartAdd;
	unsigned char unknown674[T6_OFF(0x8, 0x10)];
	unsigned int dualWieldWeaponIndex;
	unsigned char unknown680[T6_OFF(0x10, 0x10)];
	int iShotsBeforeRechamber;
	bool blocksProne;
	unsigned char unknown695[T6_OFF(0x17, 0x17)];
	int iExplosionRadius;
	unsigned char unknown6B0[T6_OFF(0x3C, 0x44)];
	int projExplosion;  // weapProjExposion_t
	unsigned char unknown6F0[T6_OFF(0x49, 0x89)];
	bool hasDetonator;
	bool timedDetonation;
	unsigned char unknown73B[T6_OFF(0x3, 0x3)];
	bool holdButtonToThrow;
	bool offhandHoldIsCancelable;
	bool freezeMovementWhenFiring;
	unsigned char unknown741[T6_OFF(0x7, 0x7)];
	bool bDisallowAtMatchStart;
	unsigned char unknown749[T6_OFF(0x7, 0x7)];
	bool bUseAsMelee;
	unsigned char unknown751[T6_OFF(0x3, 0x3)];
	bool isHoldUseGrenade;
	unsigned char unknown755[T6_OFF(0x17, 0x2B)];
	int guidedMissileType;  // guidedMissileType_t
	unsigned char unknown770[T6_OFF(0x14, 0x18)];
	float fAdsAimPitch;
	unsigned char unknown788[T6_OFF(0x20, 0x20)];
	float fAdsGunKickAccel;
	float fAdsGunKickSpeedMax;
	float fAdsGunKickSpeedDecay;
	float fAdsGunKickStaticDecay;
	unsigned char unknown7B8[T6_OFF(0x44, 0x44)];
	float fHipGunKickAccel;
	float fHipGunKickSpeedMax;
	float fHipGunKickSpeedDecay;
	float fHipGunKickStaticDecay;
	unsigned char unknown80C[T6_OFF(0x1C, 0x1C)];
	float fAdsViewKickCenterDuckedScale;
	float fAdsViewKickCenterProneScale;
	unsigned char unknown830[T6_OFF(0x48, 0x60)];
	float leftArc;
	float rightArc;
	float topArc;
	float bottomArc;
	unsigned char unknown888[T6_OFF(0x88, 0xAC)];
	struct TracerDef *tracerType;
	TracerDef *enemyTracerType;
	float adsDofStart;
	float adsDofEnd;
	unsigned char unknown920[T6_OFF(0x70, 0xA0)];
};
static_assert(__builtin_offsetof(WeaponDef, swayMaxAngle) == T6_OFF(0x604, 0x7D4), "WeaponDef.swayMaxAngle");
static_assert(__builtin_offsetof(WeaponDef, swayLerpSpeed) == T6_OFF(0x608, 0x7D8), "WeaponDef.swayLerpSpeed");
static_assert(__builtin_offsetof(WeaponDef, swayPitchScale) == T6_OFF(0x60C, 0x7DC), "WeaponDef.swayPitchScale");
static_assert(__builtin_offsetof(WeaponDef, swayYawScale) == T6_OFF(0x610, 0x7E0), "WeaponDef.swayYawScale");
static_assert(__builtin_offsetof(WeaponDef, swayHorizScale) == T6_OFF(0x614, 0x7E4), "WeaponDef.swayHorizScale");
static_assert(__builtin_offsetof(WeaponDef, swayVertScale) == T6_OFF(0x618, 0x7E8), "WeaponDef.swayVertScale");
static_assert(__builtin_offsetof(WeaponDef, swayShellShockScale) == T6_OFF(0x61C, 0x7EC), "WeaponDef.swayShellShockScale");
static_assert(__builtin_offsetof(WeaponDef, adsSwayMaxAngle) == T6_OFF(0x620, 0x7F0), "WeaponDef.adsSwayMaxAngle");
static_assert(__builtin_offsetof(WeaponDef, adsSwayLerpSpeed) == T6_OFF(0x624, 0x7F4), "WeaponDef.adsSwayLerpSpeed");
static_assert(__builtin_offsetof(WeaponDef, adsSwayPitchScale) == T6_OFF(0x628, 0x7F8), "WeaponDef.adsSwayPitchScale");
static_assert(__builtin_offsetof(WeaponDef, adsSwayYawScale) == T6_OFF(0x62C, 0x7FC), "WeaponDef.adsSwayYawScale");
static_assert(__builtin_offsetof(WeaponDef, fAdsAimPitch) == T6_OFF(0x784, 0x9C0), "WeaponDef.fAdsAimPitch");
static_assert(__builtin_offsetof(WeaponDef, slideInTime) == T6_OFF(0x524, 0x6F0), "WeaponDef.slideInTime");
static_assert(__builtin_offsetof(WeaponDef, dtpInTime) == T6_OFF(0x4FC, 0x6C8), "WeaponDef.dtpInTime");
static_assert(__builtin_offsetof(WeaponDef, dtpOutTime) == T6_OFF(0x504, 0x6D0), "WeaponDef.dtpOutTime");
static_assert(__builtin_offsetof(WeaponDef, vProneMove) == T6_OFF(0x33C, 0x4B4), "WeaponDef.vProneMove");
static_assert(__builtin_offsetof(WeaponDef, vProneRot) == T6_OFF(0x348, 0x4C0), "WeaponDef.vProneRot");
static_assert(__builtin_offsetof(WeaponDef, vStrafeMove) == T6_OFF(0x354, 0x4CC), "WeaponDef.vStrafeMove");
static_assert(__builtin_offsetof(WeaponDef, vStrafeRot) == T6_OFF(0x360, 0x4D8), "WeaponDef.vStrafeRot");
static_assert(__builtin_offsetof(WeaponDef, fPosMoveRate) == T6_OFF(0x36C, 0x4E4), "WeaponDef.fPosMoveRate");
static_assert(__builtin_offsetof(WeaponDef, fPosProneMoveRate) == T6_OFF(0x370, 0x4E8), "WeaponDef.fPosProneMoveRate");
static_assert(__builtin_offsetof(WeaponDef, fStandMoveMinSpeed) == T6_OFF(0x374, 0x4EC), "WeaponDef.fStandMoveMinSpeed");
static_assert(__builtin_offsetof(WeaponDef, fDuckedMoveMinSpeed) == T6_OFF(0x378, 0x4F0), "WeaponDef.fDuckedMoveMinSpeed");
static_assert(__builtin_offsetof(WeaponDef, fProneMoveMinSpeed) == T6_OFF(0x37C, 0x4F4), "WeaponDef.fProneMoveMinSpeed");
static_assert(__builtin_offsetof(WeaponDef, fPosRotRate) == T6_OFF(0x380, 0x4F8), "WeaponDef.fPosRotRate");
static_assert(__builtin_offsetof(WeaponDef, fPosProneRotRate) == T6_OFF(0x384, 0x4FC), "WeaponDef.fPosProneRotRate");
static_assert(__builtin_offsetof(WeaponDef, vMantleOfs) == T6_OFF(0x2F4, 0x46C), "WeaponDef.vMantleOfs");
static_assert(__builtin_offsetof(WeaponDef, vMantleRot) == T6_OFF(0x300, 0x478), "WeaponDef.vMantleRot");
static_assert(__builtin_offsetof(WeaponDef, vSlideOfs) == T6_OFF(0x30C, 0x484), "WeaponDef.vSlideOfs");
static_assert(__builtin_offsetof(WeaponDef, vSlideRot) == T6_OFF(0x318, 0x490), "WeaponDef.vSlideRot");
static_assert(__builtin_offsetof(WeaponDef, vDuckedRot) == T6_OFF(0x324, 0x49C), "WeaponDef.vDuckedRot");
static_assert(__builtin_offsetof(WeaponDef, vRideOfs) == T6_OFF(0x2B8, 0x430), "WeaponDef.vRideOfs");
static_assert(__builtin_offsetof(WeaponDef, vRideRot) == T6_OFF(0x2C4, 0x43C), "WeaponDef.vRideRot");
static_assert(__builtin_offsetof(WeaponDef, vDtpOfs) == T6_OFF(0x2D0, 0x448), "WeaponDef.vDtpOfs");
static_assert(__builtin_offsetof(WeaponDef, vDtpRot) == T6_OFF(0x2DC, 0x454), "WeaponDef.vDtpRot");
static_assert(__builtin_offsetof(WeaponDef, vSprintOfs) == T6_OFF(0x27C, 0x3F4), "WeaponDef.vSprintOfs");
static_assert(__builtin_offsetof(WeaponDef, vSprintRot) == T6_OFF(0x288, 0x400), "WeaponDef.vSprintRot");
static_assert(__builtin_offsetof(WeaponDef, vDuckedMove) == T6_OFF(0x24C, 0x3C4), "WeaponDef.vDuckedMove");
static_assert(__builtin_offsetof(WeaponDef, vStandMove) == T6_OFF(0x228, 0x3A0), "WeaponDef.vStandMove");
static_assert(__builtin_offsetof(WeaponDef, vStandRot) == T6_OFF(0x234, 0x3AC), "WeaponDef.vStandRot");
static_assert(__builtin_offsetof(WeaponDef, bNoPartialReload) == T6_OFF(0x669, 0x83D), "WeaponDef.bNoPartialReload");
static_assert(__builtin_offsetof(WeaponDef, noAdsWhenMagEmpty) == T6_OFF(0x55D, 0x729), "WeaponDef.noAdsWhenMagEmpty");
static_assert(__builtin_offsetof(WeaponDef, vProneOfs) == T6_OFF(0x330, 0x4A8), "WeaponDef.vProneOfs");
static_assert(__builtin_offsetof(WeaponDef, vDuckedOfs) == T6_OFF(0x240, 0x3B8), "WeaponDef.vDuckedOfs");
static_assert(__builtin_offsetof(WeaponDef, sprintDurationScale) == T6_OFF(0x590, 0x760), "WeaponDef.sprintDurationScale");
static_assert(__builtin_offsetof(WeaponDef, sprintInTime) == T6_OFF(0x4D8, 0x6A4), "WeaponDef.sprintInTime");
static_assert(__builtin_offsetof(WeaponDef, sprintOutTime) == T6_OFF(0x4E0, 0x6AC), "WeaponDef.sprintOutTime");
static_assert(__builtin_offsetof(WeaponDef, iHoldFireTime) == T6_OFF(0x478, 0x644), "WeaponDef.iHoldFireTime");
static_assert(__builtin_offsetof(WeaponDef, iDetonateTime) == T6_OFF(0x47C, 0x648), "WeaponDef.iDetonateTime");
static_assert(__builtin_offsetof(WeaponDef, iDetonateDelay) == T6_OFF(0x43C, 0x5EC), "WeaponDef.iDetonateDelay");
static_assert(__builtin_offsetof(WeaponDef, bThrowBack) == T6_OFF(0x651, 0x821), "WeaponDef.bThrowBack");
static_assert(__builtin_offsetof(WeaponDef, adsIdleSpeed) == T6_OFF(0x5EC, 0x7BC), "WeaponDef.adsIdleSpeed");
static_assert(__builtin_offsetof(WeaponDef, hipIdleSpeed) == T6_OFF(0x5F0, 0x7C0), "WeaponDef.hipIdleSpeed");
static_assert(__builtin_offsetof(WeaponDef, iDropTime) == T6_OFF(0x4B8, 0x684), "WeaponDef.iDropTime");
static_assert(__builtin_offsetof(WeaponDef, iRaiseTime) == T6_OFF(0x4BC, 0x688), "WeaponDef.iRaiseTime");
static_assert(__builtin_offsetof(WeaponDef, weapClass) == T6_OFF(0x20, 0x38), "WeaponDef.weapClass");
static_assert(__builtin_offsetof(WeaponDef, tracerType) == T6_OFF(0x910, 0xB88), "WeaponDef.tracerType");
static_assert(__builtin_offsetof(WeaponDef, enemyTracerType) == T6_OFF(0x914, 0xB90), "WeaponDef.enemyTracerType");
static_assert(__builtin_offsetof(WeaponDef, adsDofStart) == T6_OFF(0x918, 0xB98), "WeaponDef.adsDofStart");
static_assert(__builtin_offsetof(WeaponDef, adsDofEnd) == T6_OFF(0x91C, 0xB9C), "WeaponDef.adsDofEnd");
static_assert(__builtin_offsetof(WeaponDef, freezeMovementWhenFiring) == T6_OFF(0x740, 0x964), "WeaponDef.freezeMovementWhenFiring");
static_assert(__builtin_offsetof(WeaponDef, bCanUseInVehicle) == T6_OFF(0x646, 0x816), "WeaponDef.bCanUseInVehicle");
static_assert(__builtin_offsetof(WeaponDef, overheatWeapon) == T6_OFF(0x48, 0x64), "WeaponDef.overheatWeapon");
static_assert(__builtin_offsetof(WeaponDef, overheatRate) == T6_OFF(0x4C, 0x68), "WeaponDef.overheatRate");
static_assert(__builtin_offsetof(WeaponDef, cooldownRate) == T6_OFF(0x50, 0x6C), "WeaponDef.cooldownRate");
static_assert(__builtin_offsetof(WeaponDef, overheatEndVal) == T6_OFF(0x54, 0x70), "WeaponDef.overheatEndVal");
static_assert(__builtin_offsetof(WeaponDef, coolWhileFiring) == T6_OFF(0x58, 0x74), "WeaponDef.coolWhileFiring");
static_assert(__builtin_offsetof(WeaponDef, fuelTankWeapon) == T6_OFF(0x59, 0x75), "WeaponDef.fuelTankWeapon");
static_assert(__builtin_offsetof(WeaponDef, bSegmentedReload) == T6_OFF(0x66A, 0x83E), "WeaponDef.bSegmentedReload");
static_assert(__builtin_offsetof(WeaponDef, iReloadAmmoAdd) == T6_OFF(0x66C, 0x840), "WeaponDef.iReloadAmmoAdd");
static_assert(__builtin_offsetof(WeaponDef, iReloadStartAdd) == T6_OFF(0x670, 0x844), "WeaponDef.iReloadStartAdd");
static_assert(__builtin_offsetof(WeaponDef, bAltWeaponAdsOnly) == T6_OFF(0x65C, 0x82C), "WeaponDef.bAltWeaponAdsOnly");
static_assert(__builtin_offsetof(WeaponDef, sharedAmmo) == T6_OFF(0x630, 0x800), "WeaponDef.sharedAmmo");
static_assert(__builtin_offsetof(WeaponDef, iFirstRaiseTime) == T6_OFF(0x4CC, 0x698), "WeaponDef.iFirstRaiseTime");
static_assert(__builtin_offsetof(WeaponDef, iAltDropTime) == T6_OFF(0x4C0, 0x68C), "WeaponDef.iAltDropTime");
static_assert(sizeof(WeaponDef) == T6_OFF(0x990, 0xC40), "WeaponDef");
static_assert(__builtin_offsetof(WeaponDef, penetrateType) == T6_OFF(0x24, 0x3C), "WeaponDef.penetrateType");
static_assert(__builtin_offsetof(WeaponDef, inventoryType) == T6_OFF(0x2C, 0x44), "WeaponDef.inventoryType");
static_assert(__builtin_offsetof(WeaponDef, bRetrievable) == T6_OFF(0x652, 0x822), "WeaponDef.bRetrievable");
static_assert(__builtin_offsetof(WeaponDef, bDieOnRespawn) == T6_OFF(0x653, 0x823), "WeaponDef.bDieOnRespawn");
static_assert(__builtin_offsetof(WeaponDef, bIsCarriedKillstreakWeapon) == T6_OFF(0x637, 0x807), "WeaponDef.bIsCarriedKillstreakWeapon");
static_assert(__builtin_offsetof(WeaponDef, fireType) == T6_OFF(0x30, 0x48), "WeaponDef.fireType");
static_assert(__builtin_offsetof(WeaponDef, iJamFireTime) == T6_OFF(0x44, 0x60), "WeaponDef.iJamFireTime");
static_assert(__builtin_offsetof(WeaponDef, offhandClass) == T6_OFF(0x60, 0x7C), "WeaponDef.offhandClass");
static_assert(__builtin_offsetof(WeaponDef, crackSound) == T6_OFF(0xF0, 0x178), "WeaponDef.crackSound");
static_assert(__builtin_offsetof(WeaponDef, whizbySound) == T6_OFF(0xF4, 0x180), "WeaponDef.whizbySound");
static_assert(__builtin_offsetof(WeaponDef, fDuckedSprintCycleScale) == T6_OFF(0x278, 0x3F0), "WeaponDef.fDuckedSprintCycleScale");
static_assert(__builtin_offsetof(WeaponDef, fSprintCycleScale) == T6_OFF(0x29C, 0x414), "WeaponDef.fSprintCycleScale");
static_assert(__builtin_offsetof(WeaponDef, fDtpCycleScale) == T6_OFF(0x2F0, 0x468), "WeaponDef.fDtpCycleScale");
static_assert(__builtin_offsetof(WeaponDef, moveSpeedScale) == T6_OFF(0x588, 0x758), "WeaponDef.moveSpeedScale");
static_assert(__builtin_offsetof(WeaponDef, fAdsBobFactor) == T6_OFF(0x5A4, 0x774), "WeaponDef.fAdsBobFactor");
static_assert(__builtin_offsetof(WeaponDef, iFireTime) == T6_OFF(0x468, 0x634), "WeaponDef.iFireTime");
static_assert(__builtin_offsetof(WeaponDef, offhandSlot) == T6_OFF(0x64, 0x80), "WeaponDef.offhandSlot");
static_assert(__builtin_offsetof(WeaponDef, iBurstDelayTime) == T6_OFF(0x484, 0x650), "WeaponDef.iBurstDelayTime");
static_assert(__builtin_offsetof(WeaponDef, iReloadAddTime) == T6_OFF(0x49C, 0x668), "WeaponDef.iReloadAddTime");
static_assert(__builtin_offsetof(WeaponDef, stackFireAccuracyDecay) == T6_OFF(0x568, 0x734), "WeaponDef.stackFireAccuracyDecay");
static_assert(__builtin_offsetof(WeaponDef, adsMoveSpeedScale) == T6_OFF(0x58C, 0x75C), "WeaponDef.adsMoveSpeedScale");
static_assert(__builtin_offsetof(WeaponDef, fAdsIdleAmount) == T6_OFF(0x5E4, 0x7B4), "WeaponDef.fAdsIdleAmount");
static_assert(__builtin_offsetof(WeaponDef, fHipIdleAmount) == T6_OFF(0x5E8, 0x7B8), "WeaponDef.fHipIdleAmount");
static_assert(__builtin_offsetof(WeaponDef, fGunMaxPitch) == T6_OFF(0x5FC, 0x7CC), "WeaponDef.fGunMaxPitch");
static_assert(__builtin_offsetof(WeaponDef, projExplosion) == T6_OFF(0x6EC, 0x8D0), "WeaponDef.projExplosion");
static_assert(__builtin_offsetof(WeaponDef, leftArc) == T6_OFF(0x878, 0xACC), "WeaponDef.leftArc");
static_assert(__builtin_offsetof(WeaponDef, aimDownSight) == T6_OFF(0x638, 0x808), "WeaponDef.aimDownSight");
static_assert(__builtin_offsetof(WeaponDef, fAdsGunKickAccel) == T6_OFF(0x7A8, 0x9E4), "WeaponDef.fAdsGunKickAccel");
static_assert(__builtin_offsetof(WeaponDef, fHipGunKickAccel) == T6_OFF(0x7FC, 0xA38), "WeaponDef.fHipGunKickAccel");
static_assert(__builtin_offsetof(WeaponDef, fAdsViewKickCenterDuckedScale) == T6_OFF(0x828, 0xA64), "WeaponDef.fAdsViewKickCenterDuckedScale");
static_assert(__builtin_offsetof(WeaponDef, playerAnimType) == T6_OFF(0x18, 0x30), "WeaponDef.playerAnimType");
static_assert(__builtin_offsetof(WeaponDef, guidedMissileType) == T6_OFF(0x76C, 0x9A4), "WeaponDef.guidedMissileType");
static_assert(__builtin_offsetof(WeaponDef, lockOnRadius) == T6_OFF(0x554, 0x720), "WeaponDef.lockOnRadius");
static_assert(__builtin_offsetof(WeaponDef, lockOnSpeed) == T6_OFF(0x558, 0x724), "WeaponDef.lockOnSpeed");
static_assert(__builtin_offsetof(WeaponDef, aiFuseTime) == T6_OFF(0x550, 0x71C), "WeaponDef.aiFuseTime");
static_assert(__builtin_offsetof(WeaponDef, fuseTime) == T6_OFF(0x54C, 0x718), "WeaponDef.fuseTime");
static_assert(__builtin_offsetof(WeaponDef, weapType) == T6_OFF(0x1C, 0x34), "WeaponDef.weapType");
static_assert(__builtin_offsetof(WeaponDef, iMaxAmmo) == T6_OFF(0x3CC, 0x574), "WeaponDef.iMaxAmmo");
static_assert(__builtin_offsetof(WeaponDef, pickupSound) == T6_OFF(0x94, 0xC0), "WeaponDef.pickupSound");
static_assert(__builtin_offsetof(WeaponDef, pickupSoundPlayer) == T6_OFF(0x98, 0xC8), "WeaponDef.pickupSoundPlayer");
static_assert(__builtin_offsetof(WeaponDef, fireSound) == T6_OFF(0xB0, 0xF8), "WeaponDef.fireSound");
static_assert(__builtin_offsetof(WeaponDef, fireSoundPlayer) == T6_OFF(0xB4, 0x100), "WeaponDef.fireSoundPlayer");
static_assert(__builtin_offsetof(WeaponDef, worldModel) == T6_OFF(0x394, 0x510), "WeaponDef.worldModel");
static_assert(__builtin_offsetof(WeaponDef, iStartAmmo) == T6_OFF(0x3C8, 0x570), "WeaponDef.iStartAmmo");
static_assert(__builtin_offsetof(WeaponDef, damage) == T6_OFF(0x3E4, 0x594), "WeaponDef.damage");
static_assert(__builtin_offsetof(WeaponDef, blocksProne) == T6_OFF(0x694, 0x870), "WeaponDef.blocksProne");
static_assert(__builtin_offsetof(WeaponDef, iExplosionRadius) == T6_OFF(0x6AC, 0x888), "WeaponDef.iExplosionRadius");
static_assert(__builtin_offsetof(WeaponDef, timedDetonation) == T6_OFF(0x73A, 0x95E), "WeaponDef.timedDetonation");
static_assert(__builtin_offsetof(WeaponDef, bDisallowAtMatchStart) == T6_OFF(0x748, 0x96C), "WeaponDef.bDisallowAtMatchStart");
static_assert(__builtin_offsetof(WeaponDef, iSharedAmmoCapIndex) == T6_OFF(0x3D8, 0x588), "WeaponDef.iSharedAmmoCapIndex");
static_assert(__builtin_offsetof(WeaponDef, iSharedAmmoCap) == T6_OFF(0x3DC, 0x58C), "WeaponDef.iSharedAmmoCap");
static_assert(__builtin_offsetof(WeaponDef, ammoCountClipRelative) == T6_OFF(0x3E1, 0x591), "WeaponDef.ammoCountClipRelative");
static_assert(__builtin_offsetof(WeaponDef, bClipOnly) == T6_OFF(0x645, 0x815), "WeaponDef.bClipOnly");
static_assert(__builtin_offsetof(WeaponDef, unlimitedAmmo) == T6_OFF(0x3E0, 0x590), "WeaponDef.unlimitedAmmo");
static_assert(__builtin_offsetof(WeaponDef, damageRange) == T6_OFF(0x3FC, 0x5AC), "WeaponDef.damageRange");
static_assert(__builtin_offsetof(WeaponDef, quickDropTime) == T6_OFF(0x4C4, 0x690), "WeaponDef.quickDropTime");
static_assert(__builtin_offsetof(WeaponDef, quickRaiseTime) == T6_OFF(0x4C8, 0x694), "WeaponDef.quickRaiseTime");
static_assert(__builtin_offsetof(WeaponDef, crawlOutFireTime) == T6_OFF(0x51C, 0x6E8), "WeaponDef.crawlOutFireTime");
static_assert(__builtin_offsetof(WeaponDef, crawlOutTime) == T6_OFF(0x520, 0x6EC), "WeaponDef.crawlOutTime");
static_assert(__builtin_offsetof(WeaponDef, stackFire) == T6_OFF(0x560, 0x72C), "WeaponDef.stackFire");
static_assert(__builtin_offsetof(WeaponDef, bBoltAction) == T6_OFF(0x634, 0x804), "WeaponDef.bBoltAction");
static_assert(__builtin_offsetof(WeaponDef, bHasBayonet) == T6_OFF(0x64E, 0x81E), "WeaponDef.bHasBayonet");
static_assert(__builtin_offsetof(WeaponDef, bDualWield) == T6_OFF(0x64F, 0x81F), "WeaponDef.bDualWield");
static_assert(__builtin_offsetof(WeaponDef, bAltWeaponDisableSwitching) == T6_OFF(0x65D, 0x82D), "WeaponDef.bAltWeaponDisableSwitching");
static_assert(__builtin_offsetof(WeaponDef, dualWieldWeaponIndex) == T6_OFF(0x67C, 0x858), "WeaponDef.dualWieldWeaponIndex");
static_assert(__builtin_offsetof(WeaponDef, iShotsBeforeRechamber) == T6_OFF(0x690, 0x86C), "WeaponDef.iShotsBeforeRechamber");
static_assert(__builtin_offsetof(WeaponDef, projExplosion) == T6_OFF(0x6EC, 0x8D0), "WeaponDef.projExplosion");
static_assert(__builtin_offsetof(WeaponDef, hasDetonator) == T6_OFF(0x739, 0x95D), "WeaponDef.hasDetonator");
static_assert(__builtin_offsetof(WeaponDef, holdButtonToThrow) == T6_OFF(0x73E, 0x962), "WeaponDef.holdButtonToThrow");
static_assert(__builtin_offsetof(WeaponDef, offhandHoldIsCancelable) == T6_OFF(0x73F, 0x963), "WeaponDef.offhandHoldIsCancelable");
static_assert(__builtin_offsetof(WeaponDef, bUseAsMelee) == T6_OFF(0x750, 0x974), "WeaponDef.bUseAsMelee");
static_assert(__builtin_offsetof(WeaponDef, isHoldUseGrenade) == T6_OFF(0x754, 0x978), "WeaponDef.isHoldUseGrenade");
static_assert(__builtin_offsetof(WeaponDef, iFireDelay) == T6_OFF(0x430, 0x5E0), "WeaponDef.iFireDelay");
static_assert(__builtin_offsetof(WeaponDef, crawlInTime) == T6_OFF(0x508, 0x6D4), "WeaponDef.crawlInTime");

struct WeaponAttachment
{
	const char *szInternalName;
	const char *szDisplayName;
	eAttachment attachmentType;
	unsigned char unknownC[T6_OFF(0x4, 0x4)];
	PenetrateType penetrateType;
	weapFireType_t fireType;
	unsigned char unknown18[T6_OFF(0x4, 0x4)];
	float fHipIdleAmount;
	bool bAltWeaponAdsOnly;
	bool bAltWeaponDisableSwitching;
	unsigned char unknown22[T6_OFF(0xA, 0xA)];
	bool bSilenced;
	bool bDualMag;
	bool laserSight;
	unsigned char unknown2F[T6_OFF(0x1, 0x1)];
	bool bUseAsMelee;
	bool bDualWield;
	bool sharedAmmo;
	unsigned char unknown33[1];
	float fDamageRangeScale;
	float fAdsZoomFov1;
	float fAdsZoomFov2;
	float fAdsZoomFov3;
	float fAdsZoomInFrac;
	float fAdsZoomOutFrac;
	float fAdsTransInTimeScale;
	float fAdsTransOutTimeScale;
	unsigned char unknown54[T6_OFF(0x8, 0x8)];
	float fAdsViewKickCenterSpeedScale;
	float fAdsIdleAmountScale;
	bool swayOverride;
	unsigned char unknown65[T6_OFF(0x3, 0x3)];
	float swayMaxAngle;
	float swayLerpSpeed;
	float swayPitchScale;
	float swayYawScale;
	float swayHorizScale;
	float swayVertScale;
	bool adsSwayOverride;
	unsigned char unknown81[T6_OFF(0x3, 0x3)];
	float adsSwayMaxAngle;
	float adsSwayLerpSpeed;
	float adsSwayPitchScale;
	float adsSwayYawScale;
	float fAdsSwayHorizScale;
	float fAdsSwayVertScale;
	float adsMoveSpeedScale;
	unsigned char unknownA0[T6_OFF(0x8, 0x8)];
	float strafeRotR;
	float standMoveF;
	vec3_t vStandRot;
	float fFireTimeScale;
	float fReloadTimeScale;
	float fReloadEmptyTimeScale;
	float fReloadAddTimeScale;
	float fReloadQuickTimeScale;
	float fReloadQuickEmptyTimeScale;
	unsigned char unknownD4[T6_OFF(0x4, 0x4)];
	bool mmsWeapon;
	unsigned char unknownD9[T6_OFF(0xB, 0xB)];
	float mmsMaxDist;
	float clipSizeScale;
	int iClipSize;
	unsigned char unknownF0[T6_OFF(0x8, 0x8)];
	float stackFireAccuracyDecay;
	unsigned int perks[2];
	unsigned char unknown104[T6_OFF(0x18, 0x1C)];
};
static_assert(__builtin_offsetof(WeaponAttachment, swayOverride) == T6_OFF(0x64, 0x6C), "WeaponAttachment.swayOverride");
static_assert(__builtin_offsetof(WeaponAttachment, swayMaxAngle) == T6_OFF(0x68, 0x70), "WeaponAttachment.swayMaxAngle");
static_assert(__builtin_offsetof(WeaponAttachment, swayLerpSpeed) == T6_OFF(0x6C, 0x74), "WeaponAttachment.swayLerpSpeed");
static_assert(__builtin_offsetof(WeaponAttachment, swayPitchScale) == T6_OFF(0x70, 0x78), "WeaponAttachment.swayPitchScale");
static_assert(__builtin_offsetof(WeaponAttachment, swayYawScale) == T6_OFF(0x74, 0x7C), "WeaponAttachment.swayYawScale");
static_assert(__builtin_offsetof(WeaponAttachment, swayHorizScale) == T6_OFF(0x78, 0x80), "WeaponAttachment.swayHorizScale");
static_assert(__builtin_offsetof(WeaponAttachment, swayVertScale) == T6_OFF(0x7C, 0x84), "WeaponAttachment.swayVertScale");
static_assert(__builtin_offsetof(WeaponAttachment, adsSwayOverride) == T6_OFF(0x80, 0x88), "WeaponAttachment.adsSwayOverride");
static_assert(__builtin_offsetof(WeaponAttachment, adsSwayMaxAngle) == T6_OFF(0x84, 0x8C), "WeaponAttachment.adsSwayMaxAngle");
static_assert(__builtin_offsetof(WeaponAttachment, adsSwayLerpSpeed) == T6_OFF(0x88, 0x90), "WeaponAttachment.adsSwayLerpSpeed");
static_assert(__builtin_offsetof(WeaponAttachment, adsSwayPitchScale) == T6_OFF(0x8C, 0x94), "WeaponAttachment.adsSwayPitchScale");
static_assert(__builtin_offsetof(WeaponAttachment, adsSwayYawScale) == T6_OFF(0x90, 0x98), "WeaponAttachment.adsSwayYawScale");
static_assert(__builtin_offsetof(WeaponAttachment, fAdsSwayHorizScale) == T6_OFF(0x94, 0x9C), "WeaponAttachment.fAdsSwayHorizScale");
static_assert(__builtin_offsetof(WeaponAttachment, fAdsSwayVertScale) == T6_OFF(0x98, 0xA0), "WeaponAttachment.fAdsSwayVertScale");
static_assert(__builtin_offsetof(WeaponAttachment, strafeRotR) == T6_OFF(0xA8, 0xB0), "WeaponAttachment.strafeRotR");
static_assert(__builtin_offsetof(WeaponAttachment, standMoveF) == T6_OFF(0xAC, 0xB4), "WeaponAttachment.standMoveF");
static_assert(__builtin_offsetof(WeaponAttachment, vStandRot) == T6_OFF(0xB0, 0xB8), "WeaponAttachment.vStandRot");
static_assert(__builtin_offsetof(WeaponAttachment, fAdsZoomFov1) == T6_OFF(0x38, 0x40), "WeaponAttachment.fAdsZoomFov1");
static_assert(__builtin_offsetof(WeaponAttachment, fAdsZoomFov2) == T6_OFF(0x3C, 0x44), "WeaponAttachment.fAdsZoomFov2");
static_assert(__builtin_offsetof(WeaponAttachment, fAdsZoomFov3) == T6_OFF(0x40, 0x48), "WeaponAttachment.fAdsZoomFov3");
static_assert(__builtin_offsetof(WeaponAttachment, mmsWeapon) == T6_OFF(0xD8, 0xE0), "WeaponAttachment.mmsWeapon");
static_assert(__builtin_offsetof(WeaponAttachment, mmsMaxDist) == T6_OFF(0xE4, 0xEC), "WeaponAttachment.mmsMaxDist");
static_assert(__builtin_offsetof(WeaponAttachment, fAdsTransInTimeScale) == T6_OFF(0x4C, 0x54), "WeaponAttachment.fAdsTransInTimeScale");
static_assert(__builtin_offsetof(WeaponAttachment, fAdsTransOutTimeScale) == T6_OFF(0x50, 0x58), "WeaponAttachment.fAdsTransOutTimeScale");
static_assert(__builtin_offsetof(WeaponAttachment, bAltWeaponAdsOnly) == T6_OFF(0x20, 0x28), "WeaponAttachment.bAltWeaponAdsOnly");
static_assert(__builtin_offsetof(WeaponDef, overlayReticle) == T6_OFF(0x594, 0x764), "WeaponDef.overlayReticle");
static_assert(__builtin_offsetof(WeaponDef, laserSight) == T6_OFF(0x64B, 0x81B), "WeaponDef.laserSight");
static_assert(__builtin_offsetof(WeaponAttachment, sharedAmmo) == T6_OFF(0x32, 0x3A), "WeaponAttachment.sharedAmmo");
static_assert(__builtin_offsetof(WeaponAttachment, laserSight) == T6_OFF(0x2E, 0x36), "WeaponAttachment.laserSight");
static_assert(sizeof(WeaponAttachment) == T6_OFF(0x11C, 0x128), "WeaponAttachment");
static_assert(__builtin_offsetof(WeaponAttachment, attachmentType) == T6_OFF(0x8, 0x10), "WeaponAttachment.attachmentType");
static_assert(__builtin_offsetof(WeaponAttachment, penetrateType) == T6_OFF(0x10, 0x18), "WeaponAttachment.penetrateType");
static_assert(__builtin_offsetof(WeaponAttachment, fireType) == T6_OFF(0x14, 0x1C), "WeaponAttachment.fireType");
static_assert(__builtin_offsetof(WeaponAttachment, fHipIdleAmount) == T6_OFF(0x1C, 0x24), "WeaponAttachment.fHipIdleAmount");
static_assert(__builtin_offsetof(WeaponAttachment, bSilenced) == T6_OFF(0x2C, 0x34), "WeaponAttachment.bSilenced");
static_assert(__builtin_offsetof(WeaponAttachment, bDualMag) == T6_OFF(0x2D, 0x35), "WeaponAttachment.bDualMag");
static_assert(__builtin_offsetof(WeaponAttachment, fDamageRangeScale) == T6_OFF(0x34, 0x3C), "WeaponAttachment.fDamageRangeScale");
static_assert(__builtin_offsetof(WeaponAttachment, fAdsZoomInFrac) == T6_OFF(0x44, 0x4C), "WeaponAttachment.fAdsZoomInFrac");
static_assert(__builtin_offsetof(WeaponAttachment, fAdsZoomOutFrac) == T6_OFF(0x48, 0x50), "WeaponAttachment.fAdsZoomOutFrac");
static_assert(__builtin_offsetof(WeaponAttachment, fAdsViewKickCenterSpeedScale) == T6_OFF(0x5C, 0x64), "WeaponAttachment.fAdsViewKickCenterSpeedScale");
static_assert(__builtin_offsetof(WeaponAttachment, fAdsIdleAmountScale) == T6_OFF(0x60, 0x68), "WeaponAttachment.fAdsIdleAmountScale");
static_assert(__builtin_offsetof(WeaponAttachment, adsMoveSpeedScale) == T6_OFF(0x9C, 0xA4), "WeaponAttachment.adsMoveSpeedScale");
static_assert(__builtin_offsetof(WeaponAttachment, fFireTimeScale) == T6_OFF(0xBC, 0xC4), "WeaponAttachment.fFireTimeScale");
static_assert(__builtin_offsetof(WeaponAttachment, fReloadTimeScale) == T6_OFF(0xC0, 0xC8), "WeaponAttachment.fReloadTimeScale");
static_assert(__builtin_offsetof(WeaponAttachment, fReloadEmptyTimeScale) == T6_OFF(0xC4, 0xCC), "WeaponAttachment.fReloadEmptyTimeScale");
static_assert(__builtin_offsetof(WeaponAttachment, fReloadAddTimeScale) == T6_OFF(0xC8, 0xD0), "WeaponAttachment.fReloadAddTimeScale");
static_assert(__builtin_offsetof(WeaponAttachment, fReloadQuickTimeScale) == T6_OFF(0xCC, 0xD4), "WeaponAttachment.fReloadQuickTimeScale");
static_assert(__builtin_offsetof(WeaponAttachment, fReloadQuickEmptyTimeScale) == T6_OFF(0xD0, 0xD8), "WeaponAttachment.fReloadQuickEmptyTimeScale");
static_assert(__builtin_offsetof(WeaponAttachment, stackFireAccuracyDecay) == T6_OFF(0xF8, 0x100), "WeaponAttachment.stackFireAccuracyDecay");
static_assert(__builtin_offsetof(WeaponAttachment, bAltWeaponDisableSwitching) == T6_OFF(0x21, 0x29), "WeaponAttachment.bAltWeaponDisableSwitching");
static_assert(__builtin_offsetof(WeaponAttachment, bUseAsMelee) == T6_OFF(0x30, 0x38), "WeaponAttachment.bUseAsMelee");
static_assert(__builtin_offsetof(WeaponAttachment, bDualWield) == T6_OFF(0x31, 0x39), "WeaponAttachment.bDualWield");
static_assert(__builtin_offsetof(WeaponAttachment, perks) == T6_OFF(0xFC, 0x104), "WeaponAttachment.perks");
static_assert(__builtin_offsetof(WeaponAttachment, clipSizeScale) == T6_OFF(0xE8, 0xF0), "WeaponAttachment.clipSizeScale");
static_assert(__builtin_offsetof(WeaponAttachment, iClipSize) == T6_OFF(0xEC, 0xF4), "WeaponAttachment.iClipSize");

struct WeaponAttachmentUnique
{
	const char *szInternalName;
	eAttachment attachmentType;
	unsigned char unknown8[T6_OFF(0x10, 0x14)];
	int altWeaponIndex;
	unsigned char unknown1C[T6_OFF(0x4, 0xC)];
	unsigned int dualWieldWeaponIndex;
	unsigned char unknown24[T6_OFF(0x10, 0x24)];
	XModel *worldModel;
	unsigned char unknown38[T6_OFF(0x70, 0x80)];
	bool disableBaseWeaponAttachment;
	bool disableBaseWeaponClip;
	bool overrideBaseWeaponAttachmentOffsets;
	unsigned char unknownAB[T6_OFF(0x19, 0x1D)];
	Material *overlayMaterial;
	Material *overlayMaterialLowRes;
	int overlayReticle;  // weapOverlayReticle_t
	int iFirstRaiseTime;
	int iAltRaiseTime;
	int iAltDropTime;
	int iReloadAmmoAdd;
	int iReloadStartAdd;
	bool bSegmentedReload;
	unsigned char unknownE5[T6_OFF(0x3, 0x7)];
	const char **szXAnims;
	int animationOverrides[3];
	float *locationDamageMultipliers;
	int soundOverrides;
	const char *fireSound;
	const char *fireSoundPlayer;
	const char *fireLoopSound;
	const char *fireLoopSoundPlayer;
	const char *fireLoopEndSound;
	const char *fireLoopEndSoundPlayer;
	const char *fireStartSound;
	const char *fireStopSound;
	const char *fireStartSoundPlayer;
	const char *fireStopSoundPlayer;
	const char *fireLastSound;
	const char *fireLastSoundPlayer;
	const char *fireKillcamSound;
	const char *fireKillcamSoundPlayer;
	int effectOverrides;
	const struct FxEffectDef *viewFlashEffect;
	const FxEffectDef *worldFlashEffect;
	TracerDef *tracerType;
	TracerDef *enemyTracerType;
	float adsDofStart;
	float adsDofEnd;
	int iAmmoIndex;
	int iClipIndex;
	bool bOverrideLeftHandIK;
	bool bOverrideLeftHandProneIK;
	unsigned char unknown15E[T6_OFF(0x2, 0x2)];
	vec3_t ikLeftHandOffset;
	vec3_t ikLeftHandRotation;
	vec3_t ikLeftHandProneOffset;
	vec3_t ikLeftHandProneRotation;
	unsigned char unknown190[T6_OFF(0x18, 0x1C)];
};
static_assert(__builtin_offsetof(WeaponAttachmentUnique, bOverrideLeftHandIK) == T6_OFF(0x15C, 0x200), "WeaponAttachmentUnique.bOverrideLeftHandIK");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, bOverrideLeftHandProneIK) == T6_OFF(0x15D, 0x201), "WeaponAttachmentUnique.bOverrideLeftHandProneIK");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, ikLeftHandOffset) == T6_OFF(0x160, 0x204), "WeaponAttachmentUnique.ikLeftHandOffset");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, ikLeftHandRotation) == T6_OFF(0x16C, 0x210), "WeaponAttachmentUnique.ikLeftHandRotation");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, ikLeftHandProneOffset) == T6_OFF(0x178, 0x21C), "WeaponAttachmentUnique.ikLeftHandProneOffset");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, ikLeftHandProneRotation) == T6_OFF(0x184, 0x228), "WeaponAttachmentUnique.ikLeftHandProneRotation");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, szXAnims) == T6_OFF(0xE8, 0x130), "WeaponAttachmentUnique.szXAnims");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, animationOverrides) == T6_OFF(0xEC, 0x138), "WeaponAttachmentUnique.animationOverrides");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, locationDamageMultipliers) == T6_OFF(0xF8, 0x148), "WeaponAttachmentUnique.locationDamageMultipliers");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, soundOverrides) == T6_OFF(0xFC, 0x150), "WeaponAttachmentUnique.soundOverrides");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, fireSound) == T6_OFF(0x100, 0x158), "WeaponAttachmentUnique.fireSound");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, fireSoundPlayer) == T6_OFF(0x104, 0x160), "WeaponAttachmentUnique.fireSoundPlayer");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, fireLoopSound) == T6_OFF(0x108, 0x168), "WeaponAttachmentUnique.fireLoopSound");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, fireLoopSoundPlayer) == T6_OFF(0x10C, 0x170), "WeaponAttachmentUnique.fireLoopSoundPlayer");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, fireLoopEndSound) == T6_OFF(0x110, 0x178), "WeaponAttachmentUnique.fireLoopEndSound");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, fireLoopEndSoundPlayer) == T6_OFF(0x114, 0x180), "WeaponAttachmentUnique.fireLoopEndSoundPlayer");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, fireStartSound) == T6_OFF(0x118, 0x188), "WeaponAttachmentUnique.fireStartSound");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, fireStopSound) == T6_OFF(0x11C, 0x190), "WeaponAttachmentUnique.fireStopSound");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, fireStartSoundPlayer) == T6_OFF(0x120, 0x198), "WeaponAttachmentUnique.fireStartSoundPlayer");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, fireStopSoundPlayer) == T6_OFF(0x124, 0x1A0), "WeaponAttachmentUnique.fireStopSoundPlayer");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, fireLastSound) == T6_OFF(0x128, 0x1A8), "WeaponAttachmentUnique.fireLastSound");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, fireLastSoundPlayer) == T6_OFF(0x12C, 0x1B0), "WeaponAttachmentUnique.fireLastSoundPlayer");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, fireKillcamSound) == T6_OFF(0x130, 0x1B8), "WeaponAttachmentUnique.fireKillcamSound");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, fireKillcamSoundPlayer) == T6_OFF(0x134, 0x1C0), "WeaponAttachmentUnique.fireKillcamSoundPlayer");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, effectOverrides) == T6_OFF(0x138, 0x1C8), "WeaponAttachmentUnique.effectOverrides");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, viewFlashEffect) == T6_OFF(0x13C, 0x1D0), "WeaponAttachmentUnique.viewFlashEffect");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, worldFlashEffect) == T6_OFF(0x140, 0x1D8), "WeaponAttachmentUnique.worldFlashEffect");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, tracerType) == T6_OFF(0x144, 0x1E0), "WeaponAttachmentUnique.tracerType");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, enemyTracerType) == T6_OFF(0x148, 0x1E8), "WeaponAttachmentUnique.enemyTracerType");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, adsDofStart) == T6_OFF(0x14C, 0x1F0), "WeaponAttachmentUnique.adsDofStart");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, adsDofEnd) == T6_OFF(0x150, 0x1F4), "WeaponAttachmentUnique.adsDofEnd");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, iAltDropTime) == T6_OFF(0xD8, 0x11C), "WeaponAttachmentUnique.iAltDropTime");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, iReloadAmmoAdd) == T6_OFF(0xDC, 0x120), "WeaponAttachmentUnique.iReloadAmmoAdd");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, iReloadStartAdd) == T6_OFF(0xE0, 0x124), "WeaponAttachmentUnique.iReloadStartAdd");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, bSegmentedReload) == T6_OFF(0xE4, 0x128), "WeaponAttachmentUnique.bSegmentedReload");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, iFirstRaiseTime) == T6_OFF(0xD0, 0x114), "WeaponAttachmentUnique.iFirstRaiseTime");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, worldModel) == T6_OFF(0x34, 0x58), "WeaponAttachmentUnique.worldModel");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, disableBaseWeaponAttachment) == T6_OFF(0xA8, 0xE0), "WeaponAttachmentUnique.disableBaseWeaponAttachment");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, disableBaseWeaponClip) == T6_OFF(0xA9, 0xE1), "WeaponAttachmentUnique.disableBaseWeaponClip");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, overrideBaseWeaponAttachmentOffsets) == T6_OFF(0xAA, 0xE2), "WeaponAttachmentUnique.overrideBaseWeaponAttachmentOffsets");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, overlayMaterial) == T6_OFF(0xC4, 0x100), "WeaponAttachmentUnique.overlayMaterial");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, overlayMaterialLowRes) == T6_OFF(0xC8, 0x108), "WeaponAttachmentUnique.overlayMaterialLowRes");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, szInternalName) == T6_OFF(0x0, 0x0), "WeaponAttachmentUnique.szInternalName");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, attachmentType) == T6_OFF(0x4, 0x8), "WeaponAttachmentUnique.attachmentType");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, iAmmoIndex) == T6_OFF(0x154, 0x1F8), "WeaponAttachmentUnique.iAmmoIndex");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, iClipIndex) == T6_OFF(0x158, 0x1FC), "WeaponAttachmentUnique.iClipIndex");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, overlayReticle) == T6_OFF(0xCC, 0x110), "WeaponAttachmentUnique.overlayReticle");
static_assert(sizeof(WeaponAttachmentUnique) == T6_OFF(0x1A8, 0x250), "WeaponAttachmentUnique");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, altWeaponIndex) == T6_OFF(0x18, 0x20), "WeaponAttachmentUnique.altWeaponIndex");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, iAltRaiseTime) == T6_OFF(0xD4, 0x118), "WeaponAttachmentUnique.iAltRaiseTime");
static_assert(__builtin_offsetof(WeaponAttachmentUnique, dualWieldWeaponIndex) == T6_OFF(0x20, 0x30), "WeaponAttachmentUnique.dualWieldWeaponIndex");

struct WeaponVariantDef
{
	const char *szInternalName;
	int iVariantCount;
	WeaponDef *weapDef;
	unsigned char unknownC[T6_OFF(0xC, 0x18)];
	WeaponAttachment **attachments;
	WeaponAttachmentUnique **attachmentUniques;
	unsigned char unknown20[T6_OFF(0xC, 0x18)];
	XModel **attachWorldModel;
	unsigned char unknown30[T6_OFF(0x1A0, 0x1A8)];
	int altWeaponIndex;
	int iAttachments;  // a bit an attachment, for a weapon whose attachments are built in
	bool bIgnoreAttachments;
	unsigned char unknown1D9[T6_OFF(0x3, 0x3)];
	int iClipSize;
	int iReloadTime;
	int iReloadEmptyTime;
	int iReloadQuickTime;
	int iReloadQuickEmptyTime;
	unsigned char unknown1F0[T6_OFF(0x8, 0x8)];
	int iAltRaiseTime;
	unsigned char unknown1FC[T6_OFF(0x4, 0xC)];
	const char *szAmmoName;
	unsigned char unknown204[T6_OFF(0x10, 0x18)];
	float fAdsSwayHorizScale;
	float fAdsSwayVertScale;
	float fAdsViewKickCenterSpeed;
	float fHipViewKickCenterSpeed;
	float fAdsZoomFov1;
	float fAdsZoomFov2;
	float fAdsZoomFov3;
	float fAdsZoomInFrac;
	float fAdsZoomOutFrac;
	unsigned char unknown238[T6_OFF(0xC, 0xC)];
	bool bSilenced;
	bool bDualMag;
	unsigned char unknown246[T6_OFF(0x2, 0x2)];
	unsigned int perks[2];
	unsigned char unknown250[T6_OFF(0x4, 0x4)];
	Material *overlayMaterial;
	Material *overlayMaterialLowRes;
	Material *dpadIcon;
	weaponIconRatioType_t dpadIconRatio;
	unsigned char unknown264[T6_OFF(0xC, 0xC)];
	float mmsMaxDist;
	vec3_t ikLeftHandIdlePos;
	vec3_t ikLeftHandOffset;
	vec3_t ikLeftHandRotation;
	bool bUsingLeftHandProneIK;
	unsigned char unknown299[T6_OFF(0x3, 0x3)];
	vec3_t ikLeftHandProneOffset;
	vec3_t ikLeftHandProneRotation;
	unsigned char unknown2B4[T6_OFF(0x18, 0x1C)];
};
static_assert(__builtin_offsetof(WeaponVariantDef, fAdsSwayHorizScale) == T6_OFF(0x214, 0x260), "WeaponVariantDef.fAdsSwayHorizScale");
static_assert(__builtin_offsetof(WeaponVariantDef, fAdsSwayVertScale) == T6_OFF(0x218, 0x264), "WeaponVariantDef.fAdsSwayVertScale");
static_assert(__builtin_offsetof(WeaponVariantDef, fAdsZoomFov1) == T6_OFF(0x224, 0x270), "WeaponVariantDef.fAdsZoomFov1");
static_assert(__builtin_offsetof(WeaponVariantDef, fAdsZoomFov2) == T6_OFF(0x228, 0x274), "WeaponVariantDef.fAdsZoomFov2");
static_assert(__builtin_offsetof(WeaponVariantDef, fAdsZoomFov3) == T6_OFF(0x22C, 0x278), "WeaponVariantDef.fAdsZoomFov3");
static_assert(__builtin_offsetof(WeaponVariantDef, ikLeftHandIdlePos) == T6_OFF(0x274, 0x2CC), "WeaponVariantDef.ikLeftHandIdlePos");
static_assert(__builtin_offsetof(WeaponVariantDef, ikLeftHandOffset) == T6_OFF(0x280, 0x2D8), "WeaponVariantDef.ikLeftHandOffset");
static_assert(__builtin_offsetof(WeaponVariantDef, ikLeftHandRotation) == T6_OFF(0x28C, 0x2E4), "WeaponVariantDef.ikLeftHandRotation");
static_assert(__builtin_offsetof(WeaponVariantDef, bUsingLeftHandProneIK) == T6_OFF(0x298, 0x2F0), "WeaponVariantDef.bUsingLeftHandProneIK");
static_assert(__builtin_offsetof(WeaponVariantDef, ikLeftHandProneOffset) == T6_OFF(0x29C, 0x2F4), "WeaponVariantDef.ikLeftHandProneOffset");
static_assert(__builtin_offsetof(WeaponVariantDef, ikLeftHandProneRotation) == T6_OFF(0x2A8, 0x300), "WeaponVariantDef.ikLeftHandProneRotation");
static_assert(__builtin_offsetof(WeaponVariantDef, mmsMaxDist) == T6_OFF(0x270, 0x2C8), "WeaponVariantDef.mmsMaxDist");
static_assert(__builtin_offsetof(WeaponVariantDef, overlayMaterial) == T6_OFF(0x254, 0x2A0), "WeaponVariantDef.overlayMaterial");
static_assert(__builtin_offsetof(WeaponVariantDef, overlayMaterialLowRes) == T6_OFF(0x258, 0x2A8), "WeaponVariantDef.overlayMaterialLowRes");
static_assert(__builtin_offsetof(WeaponVariantDef, attachWorldModel) == T6_OFF(0x2C, 0x58), "WeaponVariantDef.attachWorldModel");
static_assert(sizeof(WeaponVariantDef) == T6_OFF(0x2CC, 0x328), "WeaponVariantDef");
static_assert(__builtin_offsetof(WeaponVariantDef, szAmmoName) == T6_OFF(0x200, 0x240), "WeaponVariantDef.szAmmoName");
static_assert(__builtin_offsetof(WeaponVariantDef, weapDef) == T6_OFF(0x8, 0x10), "WeaponVariantDef.weapDef");
static_assert(__builtin_offsetof(WeaponVariantDef, attachments) == T6_OFF(0x18, 0x30), "WeaponVariantDef.attachments");
static_assert(__builtin_offsetof(WeaponVariantDef, attachmentUniques) == T6_OFF(0x1C, 0x38), "WeaponVariantDef.attachmentUniques");
static_assert(__builtin_offsetof(WeaponVariantDef, altWeaponIndex) == T6_OFF(0x1D0, 0x208), "WeaponVariantDef.altWeaponIndex");
static_assert(__builtin_offsetof(WeaponVariantDef, bIgnoreAttachments) == T6_OFF(0x1D8, 0x210), "WeaponVariantDef.bIgnoreAttachments");
static_assert(__builtin_offsetof(WeaponVariantDef, iClipSize) == T6_OFF(0x1DC, 0x214), "WeaponVariantDef.iClipSize");
static_assert(__builtin_offsetof(WeaponVariantDef, iReloadTime) == T6_OFF(0x1E0, 0x218), "WeaponVariantDef.iReloadTime");
static_assert(__builtin_offsetof(WeaponVariantDef, iReloadEmptyTime) == T6_OFF(0x1E4, 0x21C), "WeaponVariantDef.iReloadEmptyTime");
static_assert(__builtin_offsetof(WeaponVariantDef, iReloadQuickTime) == T6_OFF(0x1E8, 0x220), "WeaponVariantDef.iReloadQuickTime");
static_assert(__builtin_offsetof(WeaponVariantDef, iReloadQuickEmptyTime) == T6_OFF(0x1EC, 0x224), "WeaponVariantDef.iReloadQuickEmptyTime");
static_assert(__builtin_offsetof(WeaponVariantDef, iAltRaiseTime) == T6_OFF(0x1F8, 0x230), "WeaponVariantDef.iAltRaiseTime");
static_assert(__builtin_offsetof(WeaponVariantDef, fAdsViewKickCenterSpeed) == T6_OFF(0x21C, 0x268), "WeaponVariantDef.fAdsViewKickCenterSpeed");
static_assert(__builtin_offsetof(WeaponVariantDef, fAdsZoomInFrac) == T6_OFF(0x230, 0x27C), "WeaponVariantDef.fAdsZoomInFrac");
static_assert(__builtin_offsetof(WeaponVariantDef, fAdsZoomOutFrac) == T6_OFF(0x234, 0x280), "WeaponVariantDef.fAdsZoomOutFrac");
static_assert(__builtin_offsetof(WeaponVariantDef, bSilenced) == T6_OFF(0x244, 0x290), "WeaponVariantDef.bSilenced");
static_assert(__builtin_offsetof(WeaponVariantDef, bDualMag) == T6_OFF(0x245, 0x291), "WeaponVariantDef.bDualMag");
static_assert(__builtin_offsetof(WeaponVariantDef, dpadIcon) == T6_OFF(0x25C, 0x2B0), "WeaponVariantDef.dpadIcon");
static_assert(__builtin_offsetof(WeaponVariantDef, dpadIconRatio) == T6_OFF(0x260, 0x2B8), "WeaponVariantDef.dpadIconRatio");
static_assert(__builtin_offsetof(WeaponVariantDef, szInternalName) == T6_OFF(0x0, 0x0), "WeaponVariantDef.szInternalName");
static_assert(__builtin_offsetof(WeaponVariantDef, iVariantCount) == T6_OFF(0x4, 0x8), "WeaponVariantDef.iVariantCount");
static_assert(__builtin_offsetof(WeaponVariantDef, perks) == T6_OFF(0x248, 0x294), "WeaponVariantDef.perks");

// bg_weapons_def.cpp data
extern WeaponVariantDef *bg_weaponVariantDefs[256];  // bg_weapons_def.cpp; Store 14265D3B0
extern WeaponAttachment *bg_weaponAttachmentDefault;  // bg_weapons_def.cpp; Store 14265DBB0
extern unsigned int bg_lastParsedWeaponIndex;        // bg_weapons_def.cpp

// bg_weapons_def.cpp
const WeaponVariantDef *BG_GetWeaponVariantDef(Weapon weapon);
const WeaponDef *BG_GetWeaponDef(Weapon weapon);

// bg_weapons_util.cpp
void BG_GetWeaponAttachments(Weapon weapon, WeaponAttachment *(&attachmentList)[3]);
bool BG_IsSilenced(Weapon weapon);
bool BG_IsDualMag(Weapon weapon);
float BG_GetADSZoomInFrac(Weapon weapon);
float BG_GetADSZoomOutFrac(Weapon weapon);
int BG_GetFireTime(Weapon weapon);
int BG_GetReloadTime(Weapon weapon);
int BG_GetReloadEmptyTime(Weapon weapon);
int BG_GetReloadAddTime(Weapon weapon);
int BG_GetReloadQuickTime(Weapon weapon);
int BG_GetReloadQuickEmptyTime(Weapon weapon);
weapFireType_t BG_GetFireType(Weapon weapon);
PenetrateType BG_GetPenetrateType(Weapon weapon);
float BG_GetADSIdleAmount(Weapon weapon);
float BG_GetDamageRangeScale(Weapon weapon);
float BG_GetADSMoveSpeedScale(Weapon weapon);
float BG_GetHipIdleAmount(Weapon weapon);
void BG_GetWeaponAttachmentUniques(Weapon weapon, WeaponAttachmentUnique *(&attachmentUniqueList)[3]);
WeaponAttachmentUnique *BG_GetAttachmentUnique(Weapon weapon, eAttachment attachment);
Weapon BG_GetAltWeapon(Weapon weapon);
float BG_GetStackFireAccuracyDecay(Weapon weapon);
float BG_GetADSViewKickCenterSpeed(Weapon weapon);
int BG_GetAltRaiseTime(Weapon weapon);
Material *BG_GetDpadIcon(Weapon weapon, weaponIconRatioType_t &ratio);

// bg_weapons.cpp
bool BG_WeaponBlocksProne(Weapon weapon);

// bg_misc.cpp
struct dvar_t;
extern const dvar_t *player_standingViewHeight;
