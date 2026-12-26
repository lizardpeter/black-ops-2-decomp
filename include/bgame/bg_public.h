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
	unsigned char unknown1C[0x30 - 0x1C];  // icon ..
};
static_assert(sizeof(objective_t) == 0x30, "objective_t");
static_assert(__builtin_offsetof(objective_t, size) == 0x14, "objective_t.size");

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
	unsigned char unknown1B0[0x1B8 - 0x1B0];
	Weapon weapon;
	unsigned char unknown1BC[0x1C0 - 0x1BC];
	Weapon lastWeaponAltModeSwitch;
	unsigned char unknown1C4[0x1CC - 0x1C4];
	Weapon meleeWeapon;
	int weaponstate;
	int weaponstateLeft;
	unsigned int weaponShotCount;
	unsigned int weaponShotCountLeft;
	float fWeaponPosFrac;  // 0 at the hip, 1 aimed down the sights
	unsigned char unknown1E4[0x1E8 - 0x1E4];
	int spreadOverride;
	int spreadOverrideState;
	unsigned char unknown1F0[0x1F4 - 0x1F0];
	int viewmodelIndex;
	vec3_t viewangles;
	int viewHeightTarget;
	float viewHeightCurrent;
	int viewHeightLerpTime;    // when it started to change
	int viewHeightLerpTarget;
	int viewHeightLerpDown;
	unsigned char unknown218[0x238 - 0x218];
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
	unsigned char unknown488[0x494 - 0x488];
	int cursorHint;
	int cursorHintString;
	int cursorHintEntIndex;
	unsigned char unknown4A0[0x4B8 - 0x4A0];
	int sprintButtonUpRequired;  // sprintState, to lastSprintEnd
	unsigned char unknown4BC[0x4C0 - 0x4BC];
	int lastSprintStart;
	int lastSprintEnd;
	unsigned char unknown4C8[0x4CC - 0x4C8];
	int sprintDuration;  // sprintState: what the setsprintduration and setsprintcooldown commands set, milliseconds
	int sprintCooldown;
	int lastDtpEnd;  // when the last dive to prone ended
	unsigned char unknown4D8[0x4E8 - 0x4D8];
	int chargeShotTimer;
	unsigned int chargeShotLevel;
	unsigned int shotsFiredFromChamber;
	unsigned char unknown4F4[0x50C - 0x4F4];
	float moveSpeedScaleMultiplier;
	unsigned char unknown510[0x51C - 0x510];  // mantleState: yaw, timer, transIndex
	int mantleFlags;                          // mantleState.flags
	unsigned char unknown520[0x530 - 0x520];
	int meleeChargeEnt;
	int meleeChargeDist;
	int meleeChargeTime;
	unsigned char unknown53C[0x548 - 0x53C];
	unsigned int perks[2];
	unsigned char unknown550[0x570 - 0x550];
	Weapon inventoryWeapon;
	unsigned char unknown574[0x580 - 0x574];
	int weapAnim;
	int weapAnimLeft;
	unsigned char unknown588[0x590 - 0x588];
	int shellshockTime;
	int shellshockDuration;
	unsigned char unknown598[0x5B0 - 0x598];
	float dofViewmodelStart;
	float dofViewmodelEnd;
	int waterlevel;
	int smokeColorIndex;
	int hudElemLastAssignedSoundID;
	unsigned char unknown5C4[0x5EC - 0x5C4];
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
static_assert(__builtin_offsetof(playerState_s, shellshockTime) == 0x590, "playerState_s.shellshockTime");
static_assert(__builtin_offsetof(playerState_s, shellshockDuration) == 0x594, "playerState_s.shellshockDuration");
static_assert(__builtin_offsetof(playerState_s, deltaTime) == 0xBEC, "playerState_s.deltaTime");
static_assert(__builtin_offsetof(playerState_s, jumpTime) == 0xC0, "playerState_s.jumpTime");
static_assert(__builtin_offsetof(playerState_s, lastDtpEnd) == 0x4D4, "playerState_s.lastDtpEnd");
static_assert(__builtin_offsetof(playerState_s, moveSpeedScaleMultiplier) == 0x50C, "playerState_s.moveSpeedScaleMultiplier");
static_assert(__builtin_offsetof(playerState_s, mantleFlags) == 0x51C, "playerState_s.mantleFlags");
static_assert(__builtin_offsetof(playerState_s, meleeChargeEnt) == 0x530, "playerState_s.meleeChargeEnt");
static_assert(__builtin_offsetof(playerState_s, waterlevel) == 0x5B8, "playerState_s.waterlevel");
static_assert(__builtin_offsetof(playerState_s, delta_angles) == 0x98, "playerState_s.delta_angles");
static_assert(__builtin_offsetof(playerState_s, viewangles) == 0x1F8, "playerState_s.viewangles");
static_assert(__builtin_offsetof(playerState_s, vehiclePos) == 0x478, "playerState_s.vehiclePos");
static_assert(__builtin_offsetof(playerState_s, cursorHint) == 0x494, "playerState_s.cursorHint");
static_assert(__builtin_offsetof(playerState_s, weapon) == 0x1B8, "playerState_s.weapon");
static_assert(__builtin_offsetof(playerState_s, clientNum) == 0x1A0, "playerState_s.clientNum");
static_assert(__builtin_offsetof(playerState_s, viewHeightCurrent) == 0x208, "playerState_s.viewHeightCurrent");
static_assert(__builtin_offsetof(playerState_s, inventoryWeapon) == 0x570, "playerState_s.inventoryWeapon");
static_assert(__builtin_offsetof(playerState_s, weaponstate) == 0x1D0, "playerState_s.weaponstate");
static_assert(__builtin_offsetof(playerState_s, linkFlags) == 0x484, "playerState_s.linkFlags");
static_assert(__builtin_offsetof(playerState_s, origin) == 0x28, "playerState_s.origin");
static_assert(__builtin_offsetof(playerState_s, movementDir) == 0xF8, "playerState_s.movementDir");
static_assert(__builtin_offsetof(playerState_s, vehicleState) == 0x104, "playerState_s.vehicleState");
static_assert(__builtin_offsetof(playerState_s, stats) == 0x238, "playerState_s.stats");
static_assert(__builtin_offsetof(playerState_s, heldWeapons) == 0x248, "playerState_s.heldWeapons");
static_assert(__builtin_offsetof(playerState_s, ammoNotInClip) == 0x3EC, "playerState_s.ammoNotInClip");
static_assert(__builtin_offsetof(playerState_s, ammoInClip) == 0x428, "playerState_s.ammoInClip");
static_assert(__builtin_offsetof(playerState_s, objective) == 0x5EC, "playerState_s.objective");
static_assert(__builtin_offsetof(playerState_s, hud) == 0xBFC, "playerState_s.hud");
static_assert(__builtin_offsetof(playerState_s, hud.archival) == 0x1B00, "playerState_s.hud.archival");
static_assert(__builtin_offsetof(playerState_s, predictableEventSequence) == 0x158, "playerState_s.predictableEventSequence");
static_assert(__builtin_offsetof(playerState_s, predictableEvents) == 0x15C, "playerState_s.predictableEvents");
static_assert(__builtin_offsetof(playerState_s, predictableEventParms) == 0x16C, "playerState_s.predictableEventParms");
static_assert(__builtin_offsetof(playerState_s, meleeWeapon) == 0x1CC, "playerState_s.meleeWeapon");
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
	ATTACHMENT_STACKFIRE = 0x18,  // the only value reconstructed code tests (BG_GetFireType)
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
	unsigned char unknown20[T6_OFF(0x4, 0x4)];
	PenetrateType penetrateType;
	unsigned char unknown28[T6_OFF(0x4, 0x4)];
	weapInventoryType_t inventoryType;
	weapFireType_t fireType;
	unsigned char unknown34[T6_OFF(0x10, 0x14)];
	int iJamFireTime;
	unsigned char unknown48[T6_OFF(0x18, 0x18)];
	int offhandClass;  // OFFHAND_CLASS_NONE (0) for a weapon that isn't an offhand
	int offhandSlot;   // OffhandSlot: 3 equipment, 4 a specific use
	unsigned char unknown68[T6_OFF(0x210, 0x36C)];
	float fDuckedSprintCycleScale;
	unsigned char unknown27C[T6_OFF(0x18, 0x18)];
	vec2_t vSprintBob;
	float fSprintCycleScale;
	unsigned char unknown2A0[T6_OFF(0x48, 0x48)];
	vec2_t vDtpBob;
	float fDtpCycleScale;
	unsigned char unknown2F4[T6_OFF(0xEC, 0x124)];
	bool unlimitedAmmo;
	unsigned char unknown3E1[T6_OFF(0x1B, 0x1B)];
	float damageRange[6];
	unsigned char unknown414[T6_OFF(0x1C, 0x1C)];
	int iFireDelay;
	unsigned char unknown434[T6_OFF(0x34, 0x50)];
	int iFireTime;
	unsigned char unknown46C[T6_OFF(0x18, 0x18)];
	int iBurstDelayTime;
	unsigned char unknown488[T6_OFF(0x14, 0x14)];
	int iReloadAddTime;
	unsigned char unknown4A0[T6_OFF(0x24, 0x24)];
	int quickDropTime;
	int quickRaiseTime;
	unsigned char unknown4CC[T6_OFF(0x3C, 0x3C)];
	int crawlInTime;
	unsigned char unknown50C[T6_OFF(0x10, 0x10)];
	int crawlOutFireTime;
	int crawlOutTime;
	unsigned char unknown524[T6_OFF(0x28, 0x28)];
	int fuseTime;
	unsigned char unknown550[T6_OFF(0x10, 0x10)];
	unsigned int stackFire;
	unsigned char unknown564[T6_OFF(0x4, 0x4)];
	float stackFireAccuracyDecay;
	unsigned char unknown56C[T6_OFF(0x1C, 0x20)];
	float moveSpeedScale;
	float adsMoveSpeedScale;
	unsigned char unknown590[T6_OFF(0x4, 0x4)];
	int overlayReticle;  // weapOverlayReticle_t
	unsigned char unknown598[T6_OFF(0xC, 0xC)];
	float fAdsBobFactor;
	unsigned char unknown5A8[T6_OFF(0x3C, 0x3C)];
	float fAdsIdleAmount;
	float fHipIdleAmount;
	unsigned char unknown5EC[T6_OFF(0x8, 0x8)];
	float fIdleCrouchFactor;
	float fIdleProneFactor;
	float fGunMaxPitch;
	float fGunMaxYaw;
	unsigned char unknown604[T6_OFF(0x30, 0x30)];
	bool bBoltAction;
	unsigned char unknown635[T6_OFF(0x3, 0x3)];
	bool aimDownSight;
	unsigned char unknown639[T6_OFF(0x12, 0x12)];
	bool laserSight;
	unsigned char unknown64C[T6_OFF(0x2, 0x2)];
	bool bHasBayonet;
	bool bDualWield;
	unsigned char unknown650[T6_OFF(0xD, 0xD)];
	bool bAltWeaponDisableSwitching;
	unsigned char unknown65E[T6_OFF(0x1E, 0x2A)];
	unsigned int dualWieldWeaponIndex;
	unsigned char unknown680[T6_OFF(0x10, 0x10)];
	int iShotsBeforeRechamber;
	unsigned char unknown694[T6_OFF(0xA5, 0xED)];
	bool hasDetonator;
	unsigned char unknown73A[T6_OFF(0x4, 0x4)];
	bool holdButtonToThrow;
	bool offhandHoldIsCancelable;
	unsigned char unknown740[T6_OFF(0x10, 0x10)];
	bool bUseAsMelee;
	unsigned char unknown751[T6_OFF(0x3, 0x3)];
	bool isHoldUseGrenade;
	unsigned char unknown755[T6_OFF(0x17, 0x2B)];
	int guidedMissileType;  // guidedMissileType_t
	unsigned char unknown770[T6_OFF(0x38, 0x3C)];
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
	unsigned char unknown830[T6_OFF(0x160, 0x1D4)];
};
static_assert(sizeof(WeaponDef) == T6_OFF(0x990, 0xC40), "WeaponDef");
static_assert(__builtin_offsetof(WeaponDef, penetrateType) == T6_OFF(0x24, 0x3C), "WeaponDef.penetrateType");
static_assert(__builtin_offsetof(WeaponDef, inventoryType) == T6_OFF(0x2C, 0x44), "WeaponDef.inventoryType");
static_assert(__builtin_offsetof(WeaponDef, fireType) == T6_OFF(0x30, 0x48), "WeaponDef.fireType");
static_assert(__builtin_offsetof(WeaponDef, iJamFireTime) == T6_OFF(0x44, 0x60), "WeaponDef.iJamFireTime");
static_assert(__builtin_offsetof(WeaponDef, offhandClass) == T6_OFF(0x60, 0x7C), "WeaponDef.offhandClass");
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
static_assert(__builtin_offsetof(WeaponDef, aimDownSight) == T6_OFF(0x638, 0x808), "WeaponDef.aimDownSight");
static_assert(__builtin_offsetof(WeaponDef, fAdsGunKickAccel) == T6_OFF(0x7A8, 0x9E4), "WeaponDef.fAdsGunKickAccel");
static_assert(__builtin_offsetof(WeaponDef, fHipGunKickAccel) == T6_OFF(0x7FC, 0xA38), "WeaponDef.fHipGunKickAccel");
static_assert(__builtin_offsetof(WeaponDef, fAdsViewKickCenterDuckedScale) == T6_OFF(0x828, 0xA64), "WeaponDef.fAdsViewKickCenterDuckedScale");
static_assert(__builtin_offsetof(WeaponDef, playerAnimType) == T6_OFF(0x18, 0x30), "WeaponDef.playerAnimType");
static_assert(__builtin_offsetof(WeaponDef, guidedMissileType) == T6_OFF(0x76C, 0x9A4), "WeaponDef.guidedMissileType");
static_assert(__builtin_offsetof(WeaponDef, fuseTime) == T6_OFF(0x54C, 0x718), "WeaponDef.fuseTime");
static_assert(__builtin_offsetof(WeaponDef, weapType) == T6_OFF(0x1C, 0x34), "WeaponDef.weapType");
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
	unsigned char unknown20[T6_OFF(0x1, 0x1)];
	bool bAltWeaponDisableSwitching;
	unsigned char unknown22[T6_OFF(0xA, 0xA)];
	bool bSilenced;
	bool bDualMag;
	bool laserSight;
	unsigned char unknown2F[T6_OFF(0x1, 0x1)];
	bool bUseAsMelee;
	bool bDualWield;
	unsigned char unknown32[T6_OFF(0x2, 0x2)];
	float fDamageRangeScale;
	unsigned char unknown38[T6_OFF(0xC, 0xC)];
	float fAdsZoomInFrac;
	float fAdsZoomOutFrac;
	unsigned char unknown4C[T6_OFF(0x10, 0x10)];
	float fAdsViewKickCenterSpeedScale;
	float fAdsIdleAmountScale;
	unsigned char unknown64[T6_OFF(0x38, 0x38)];
	float adsMoveSpeedScale;
	unsigned char unknownA0[T6_OFF(0x1C, 0x1C)];
	float fFireTimeScale;
	float fReloadTimeScale;
	float fReloadEmptyTimeScale;
	float fReloadAddTimeScale;
	float fReloadQuickTimeScale;
	float fReloadQuickEmptyTimeScale;
	unsigned char unknownD4[T6_OFF(0x14, 0x14)];
	float clipSizeScale;
	int iClipSize;
	unsigned char unknownF0[T6_OFF(0x8, 0x8)];
	float stackFireAccuracyDecay;
	unsigned int perks[2];
	unsigned char unknown104[T6_OFF(0x18, 0x1C)];
};
static_assert(__builtin_offsetof(WeaponDef, overlayReticle) == T6_OFF(0x594, 0x764), "WeaponDef.overlayReticle");
static_assert(__builtin_offsetof(WeaponDef, laserSight) == T6_OFF(0x64B, 0x81B), "WeaponDef.laserSight");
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
	unsigned char unknown0[T6_OFF(0x18, 0x20)];
	int altWeaponIndex;
	unsigned char unknown1C[T6_OFF(0x4, 0xC)];
	unsigned int dualWieldWeaponIndex;
	unsigned char unknown24[T6_OFF(0xA8, 0xDC)];
	int overlayReticle;  // weapOverlayReticle_t
	unsigned char unknownD0[T6_OFF(0x4, 0x4)];
	int iAltRaiseTime;
	unsigned char unknownD8[T6_OFF(0xD0, 0x134)];
};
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
	unsigned char unknown20[T6_OFF(0x1B0, 0x1C8)];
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
	unsigned char unknown1FC[T6_OFF(0x20, 0x34)];
	float fAdsViewKickCenterSpeed;
	float fHipViewKickCenterSpeed;
	unsigned char unknown224[T6_OFF(0xC, 0xC)];
	float fAdsZoomInFrac;
	float fAdsZoomOutFrac;
	unsigned char unknown238[T6_OFF(0xC, 0xC)];
	bool bSilenced;
	bool bDualMag;
	unsigned char unknown246[T6_OFF(0x2, 0x2)];
	unsigned int perks[2];
	unsigned char unknown250[T6_OFF(0xC, 0x14)];
	Material *dpadIcon;
	weaponIconRatioType_t dpadIconRatio;
	unsigned char unknown264[T6_OFF(0x68, 0x6C)];
};
static_assert(sizeof(WeaponVariantDef) == T6_OFF(0x2CC, 0x328), "WeaponVariantDef");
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
