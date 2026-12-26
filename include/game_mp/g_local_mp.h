// game_mp/: the server game's entities and level state. Structures list their fields up to the last one
// reconstructed code uses, at the server PDB's offsets (CoDMPServer_PC) or the Store revision's (from the Store
// exes' own accesses: G_Spawn, MP 140309F60 and ZM 14030A2D0), then pad to the full size.
#pragma once

#include "bgame/bg_public.h"

// MAX_GENTITIES is 1024: entity numbers are sent in 10 bits. The last two are ENTITYNUM_WORLD and ENTITYNUM_NONE,
// so G_Spawn makes at most 1022 (bugs.tsv B0139).
enum
{
	MAX_GENTITIES = 1024,
	ENTITYNUM_WORLD = MAX_GENTITIES - 2,
	ENTITYNUM_NONE = MAX_GENTITIES - 1,
};

// q_shared.h / bg_public.h: an entity's networked state, as far as reconstructed code reads it. Everything up to
// entityShared_t's broadcastTime has no pointers, so the server PDB's offsets are the Store's too (its
// SV_SendClientMessages 1403E0DB0 reads pos.trBase at +0x18, apos.trBase +0x3C, clientLinkInfo.flags +0xBB of a gentity
// and r.linked +0xF8, r.svFlags +0xFA, r.broadcastTime +0xFC).
struct trajectory_t
{
	unsigned char trType;
	int trTime;
	int trDuration;
	vec3_t trBase;
	vec3_t trDelta;
};
static_assert(sizeof(trajectory_t) == 0x24, "trajectory_t");

struct LerpEntityStateZBarrierPiece
{
	unsigned char flags;
	unsigned char animTime;
};
struct LerpEntityStateZBarrier
{
	unsigned int barrierTypeIndex;
	LerpEntityStateZBarrierPiece pieces[6];
};
static_assert(sizeof(LerpEntityStateZBarrier) == 0x10, "LerpEntityStateZBarrier");

struct LerpEntityState
{
	int eFlags;
	int eFlags2;
	trajectory_t pos;
	trajectory_t apos;
	union __attribute__((packed, aligned(2)))  // 0x24 bytes
	{
		LerpEntityStateZBarrier zbarrier;
		struct
		{
			float leanf;
			int movementDir;
			int moveType;
			Weapon primaryWeapon;
			Weapon stowedWeapon;
			Weapon offhandWeapon;
			Weapon meleeWeapon;
			unsigned char meleeWeaponCamo;
			unsigned char meleeWeaponModel;
			unsigned char vehicleType;
			unsigned char vehicleAnimBoneIndex;
			unsigned char vehicleSeat;
			unsigned char stowedWeaponCamo;
			unsigned char weaponHeat;
			unsigned char proneLegsAngle;
		} player;
		struct
		{
			int launchTime;
			int parentClientNum;
			int fuseTime;
			int forcedDud;
		} missile;
		struct
		{
			float factor;
		} streamerHint;
		struct
		{
			int index;
			int species;       // 0 a dog, 1 a big dog, 2 a zombie, 3 a zombie dog
			unsigned char unknown58[0x66 - 0x58];
			unsigned short aiType;
		} actor;
		struct
		{
			unsigned char attachTagIndex[4];
			int attachedTagIndex;
			short attachModelIndex[4];
			short animScriptedAnim;
			short attachedEntNum;                  // ENTITYNUM_NONE for none
			int attachedEntTime;
			short exploderIndex;
			short scale;       // 65535 for 10
			unsigned char unknown6C[0x6E - 0x6C];
			unsigned short aiType;
		} scriptMover;
		struct
		{
			float scale;
			float radius;
			int duration;
		} earthquake;
		struct
		{
			unsigned char unknown50[0x54 - 0x50];
			int species;
		} actorSpecies;                        // actor
		struct
		{
			float steerYaw;
			float bodyRoll;
			struct
			{
				short pitch;
				short yaw;
			} gunnerAngles[4];                     // or a quad rotor's arms
			union
			{
				short bodyPitch;
				short throttle;                    // 32767 for all of it
			};
		} vehicle;
		struct
		{
			unsigned char colorAndExp[4];
			float intensity;
			float radius;
			float cosHalfFovOuter;
			float cosHalfFovInner;
			unsigned int mixerIndex;               // 1 on, 0 for none: a client script's light mixer
		} primaryLight;
		struct
		{
			vec3_t gunAngles;
			int ownerNum;
			float heatVal;
			int overheating;
			float pivotOffset;
			int flags;
		} turret;
		struct
		{
			int data[9];
		} anonymous;
	} u;
	short useCount;                        // which use of its number the entity is
	short teamAndOwnerIndex;               // faction: the team in the low 4 bits
	unsigned char unknown78[0x7C - 0x78];  // clientFields
};
static_assert(sizeof(LerpEntityState) == 0x7C, "LerpEntityState");

struct clientLinkInfo_t
{
	short parentEnt;
	unsigned char tagIndex;
	unsigned char flags;
};

// entityState_s.eType
enum
{
	ET_GENERAL = 0,
	ET_PLAYER = 1,
	ET_PLAYER_CORPSE = 2,
	ET_ITEM = 3,
	ET_MISSILE = 4,
	ET_PLAYER_INVISIBLE = 5,
	ET_SCRIPTMOVER = 6,
	ET_FX = 8,
	ET_LIGHT = 10,
	ET_TURRET = 11,
	ET_HELICOPTER = 12,
	ET_PLANE = 13,
	ET_VEHICLE = 14,
	ET_VEHICLE_CORPSE = 15,
	ET_ACTOR = 16,
	ET_ACTOR_SPAWNER = 17,
	ET_ACTOR_CORPSE = 18,
	ET_STREAMER_HINT = 19,
	ET_ZBARRIER = 20,
};
struct entityState_s
{
	int number;
	LerpEntityState lerp;
	int time2;
	unsigned int loopSoundId;
	int solid;                       // its box in three bytes, 0xFFFFFF for a brush model
	unsigned char unknown8C[0x90 - 0x8C];  // renderOptions
	union
	{
		unsigned char hardlineTeam;        // un2.hardline.team; a script mover's killcam field of view
		struct
		{
			unsigned char team;
			unsigned char perk;
			unsigned char hintString;      // an index from CS_HINTSTRINGS on
		} hardline;                        // un2.hardline: a script mover's hint
		short animState;                   // un2.animState.state: a player's vehicle's flags
		struct
		{
			short flags;
			unsigned char defIndex;        // of bg_vehicleDefs
		} vehicleState;                    // un2.vehicleState
		struct
		{
			unsigned short state;
			unsigned char subState;
		} actorAnimState;                  // un2.animState
		struct
		{
			int legsAnim;
			int torsoAnim;
		} anim;                            // un2.anim
	};
	unsigned char unknown98[0xA0 - 0x98];
	unsigned int secondBcAlias;            // un3
	unsigned char unknownA4[0xB8 - 0xA4];
	clientLinkInfo_t clientLinkInfo;
	int clientMask[1];  // a bit a client the entity isn't sent to
	unsigned char events[4];
	unsigned int eventParms[4];
	unsigned int eventParm;
	short eType;  // MSG_ReadDeltaEntity (Store 1403B0CA5) writes it and picks the entity's field list by it
	short groundEntityNum;
	short index;
	short otherEntityNum;
	short attackerEntityNum;
	short enemyModel;
	Weapon weapon;
	unsigned char unknownE8[0xEE - 0xE8];
	short loopSoundFade;
	short eventSequence;
	unsigned char surfType;
	unsigned char clientNum;
	unsigned char iHeadIcon;
	unsigned char weaponModel;
	unsigned char scale;                   // un1: a hint string's index, or an effect's
	unsigned char unknownF7;
};
static_assert(__builtin_offsetof(entityState_s, enemyModel) == 0xE2, "entityState_s.enemyModel");
static_assert(sizeof(entityState_s) == 0xF8, "entityState_s");
static_assert(__builtin_offsetof(entityState_s, lerp.pos.trTime) == 0x10, "entityState_s.lerp.pos.trTime");
static_assert(__builtin_offsetof(entityState_s, lerp.apos.trTime) == 0x34, "entityState_s.lerp.apos.trTime");
static_assert(__builtin_offsetof(entityState_s, lerp.u.anonymous.data) == 0x54, "entityState_s.lerp.u.anonymous.data");
static_assert(__builtin_offsetof(entityState_s, lerp.u.missile.launchTime) == 0x54, "entityState_s.lerp.u.missile.launchTime");
static_assert(__builtin_offsetof(entityState_s, lerp.u.missile.fuseTime) == 0x5C, "entityState_s.lerp.u.missile.fuseTime");
static_assert(__builtin_offsetof(entityState_s, time2) == 0x80, "entityState_s.time2");
static_assert(__builtin_offsetof(entityState_s, lerp.u.player.movementDir) == 0x58, "entityState_s.movementDir");
static_assert(__builtin_offsetof(entityState_s, eType) == 0xD8, "entityState_s.eType");
static_assert(__builtin_offsetof(entityState_s, loopSoundId) == 0x84, "entityState_s.loopSoundId");
static_assert(__builtin_offsetof(entityState_s, clientMask) == 0xBC, "entityState_s.clientMask");
static_assert(__builtin_offsetof(entityState_s, eventParms) == 0xC4, "entityState_s.eventParms");
static_assert(__builtin_offsetof(entityState_s, otherEntityNum) == 0xDE, "entityState_s.otherEntityNum");
static_assert(__builtin_offsetof(entityState_s, weapon) == 0xE4, "entityState_s.weapon");
static_assert(__builtin_offsetof(entityState_s, clientNum) == 0xF3, "entityState_s.clientNum");
static_assert(__builtin_offsetof(entityState_s, clientLinkInfo) == 0xB8, "entityState_s.clientLinkInfo");

struct entityShared_t
{
	unsigned char linked;
	unsigned char bmodel;
	unsigned char svFlags;
	unsigned char inuse;
	int broadcastTime;
	// clientMask ..: not read yet
};

struct gclient_t;
struct actor_t;
struct gentity_t;
struct XAnimTree_s;
struct EntHandle
{
	unsigned short number;     // the entity's number and 1, 0 for none
	unsigned short infoIndex;
	void setEnt(gentity_t *ent);
};
struct sentient_t
{
	gentity_t *ent;
	int eTeam;
#ifdef T6_STORE
	unsigned char unknownC[0x3C - 0xC];
	EntHandle syncedMeleeEnt;
	EntHandle targetEnt;
	unsigned char unknown44[0x68 - 0x44];
	struct pathnode_t *pClaimedNode;
	struct pathnode_t *pPrevClaimedNode;
	struct pathnode_t *pNearestNode;
	unsigned char bNearestNodeValid;
	unsigned char unknown81[0x94 - 0x81];
	int banNodeTime;
	unsigned char unknown98[0xA0 - 0x98];
#endif
};
#ifdef T6_STORE
static_assert(sizeof(sentient_t) == 0xA0, "sentient_t");
#endif
#ifdef T6_STORE
// game/g_vehicle.cpp: a vehicle's physics, as far as reconstructed code reads it (offsets from the Store's accesses)
struct VehicleParameter
{
	float m_speed_max;
	unsigned char unknown4[0x18 - 0x4];  // m_accel_max ..
	float m_wheel_radius;
	unsigned char unknown1C[0x5C - 0x1C];
	float m_peel_out_max_speed;
	unsigned char unknown60[0xF8 - 0x60];
	bool m_drive_on_walls;
	// m_linear_drag_scale ..: not read yet
};
enum
{
	// NitrousVehicle.m_flags; descriptive
	NITROUS_PAUSED = 0x1,           // is_physics_paused
	NITROUS_PLAYER = 0x40,          // a player drives it (VEH_SetPlayerVehicle)
	NITROUS_ON_PATH_RAIL = 0x80,    // start_path(0): the path holds its body
	NITROUS_ON_PATH = 0x100,        // start_path(1): it drives along the path
	NITROUS_NO_UPRIGHT = 0x800,     // _update_orientation_constraint takes nothing to right it
	NITROUS_BOOSTING = 0x10000,     // get_max_speed adds the boost's speed with it
};
struct VehicleDef;
enum { WHEEL_SLIDING = 2 };  // WheelState.m_state; descriptive, CScrCmd_IsWheelSliding asks for it
struct WheelState
{
	int m_state;  // WheelEffectState
	int m_last_state;
	float m_state_time;
	float m_rate;
};
struct rigid_body_constraint_wheel
{
	unsigned char unknown0[0x70];
	float m_wheel_radius;
	float m_fwd_fric_k;
	float m_side_fric_k;
	unsigned char unknown7C[0x8C - 0x7C];
	float m_roll_stability_factor;
	float m_pitch_stability_factor;
	unsigned char unknown94[0xC0 - 0x94];
	unsigned int m_wheel_flags;  // bit 0: it touches the ground
};
// The physics library's vectors and matrices
struct alignas(16) phys_vec3
{
	float x, y, z, w;
};
struct phys_mat44
{
	phys_vec3 x, y, z, w;  // the axis, then the origin; each fourth number is unused
};
static_assert(sizeof(phys_mat44) == 0x40, "phys_mat44");
struct NitrousVehicle
{
	struct PhysObjUserData *m_phys_user_data;
	WheelState m_wheel_state[6];
	unsigned char unknown68[0x220 - 0x68];
	const VehicleParameter *m_parameter;
	float m_throttle;
	float m_brake;
	float m_hand_brake;
	float m_script_brake;
	unsigned char unknown238[0x240 - 0x238];
	float m_forward_vel;
	unsigned char unknown244[0x268 - 0x244];
	gentity_t *m_owner;
	int m_entnum;
	const VehicleDef *m_vehicle_def;
	struct XModel *m_xmodel;
	class rigid_body_constraint_custom_orientation *m_orientation_constraint;
	class rigid_body_constraint_custom_path *m_vpc;
	int m_flags;
	unsigned char unknown29C[0x2D0 - 0x29C];
	phys_mat44 m_mat;  // where it is while it has no body
	unsigned char unknown310[0x324 - 0x310];
	float m_script_goal_speed;  // mVehicleController
	unsigned char unknown328[0x3C4 - 0x328];
	int m_num_colliding_wheels;
	unsigned char unknown3C8[0x400 - 0x3C8];
	float m_speed_scale;
	float m_drivepath_scale;
	unsigned char unknown408[0x428 - 0x408];
	volatile int m_mutex;       // minspec_mutex: a lock
	int id;
	int refcount;
	rigid_body_constraint_wheel *m_wheels[6];
	unsigned char unknown468[0x480 - 0x468];
	float m_steer_current_angle;
	float m_steer_max_angle;
	void start_path(int attach_mode);
	void end_path();
	void pause_physics(bool shutdown);
	void destructible_damage(const char *notifyLabel, int value);
	void _update_orientation_constraint();
	static NitrousVehicle *add_vehicle(int id);
};
static_assert(__builtin_offsetof(NitrousVehicle, m_parameter) == 0x220, "NitrousVehicle.m_parameter");
static_assert(__builtin_offsetof(NitrousVehicle, m_mat) == 0x2D0 && __builtin_offsetof(NitrousVehicle, m_wheels) == 0x438, "NitrousVehicle.m_mat");
static_assert(__builtin_offsetof(NitrousVehicle, m_num_colliding_wheels) == 0x3C4 && __builtin_offsetof(NitrousVehicle, m_mutex) == 0x428, "NitrousVehicle.m_mutex");
static_assert(__builtin_offsetof(NitrousVehicle, m_flags) == 0x298, "NitrousVehicle.m_flags");
static_assert(__builtin_offsetof(NitrousVehicle, m_drivepath_scale) == 0x404, "NitrousVehicle.m_drivepath_scale");
static_assert(__builtin_offsetof(NitrousVehicle, m_xmodel) == 0x280, "NitrousVehicle.m_xmodel");

// game/turret.cpp: a turret's state, as far as reconstructed code reads it
struct TurretInfo
{
	bool inuse;
	int state;
	int flags;               // the mode in the low 2 bits
	unsigned char unknownC[4];
	EntHandle manualTarget;
	EntHandle target;
	unsigned char unknown18[0x34 - 0x18];
	float arcmin[2];
	float arcmax[2];
	unsigned char unknown44[0x50 - 0x44];
	float dropPitch;
	float scanningPitch;
	int convergenceTime[2];  // pitch, yaw
	int suppressTime;
	unsigned char unknown64[0x8C - 0x64];
	float aiSpread;
	float playerSpread;
	int eTeam;               // team_t
};
static_assert(__builtin_offsetof(TurretInfo, manualTarget) == 0x10, "TurretInfo.manualTarget");
static_assert(__builtin_offsetof(TurretInfo, target) == 0x14, "TurretInfo.target");
static_assert(__builtin_offsetof(TurretInfo, arcmin) == 0x34, "TurretInfo.arcmin");
static_assert(__builtin_offsetof(TurretInfo, arcmax) == 0x3C, "TurretInfo.arcmax");
static_assert(__builtin_offsetof(TurretInfo, dropPitch) == 0x50, "TurretInfo.dropPitch");
static_assert(__builtin_offsetof(TurretInfo, scanningPitch) == 0x54, "TurretInfo.scanningPitch");
static_assert(__builtin_offsetof(TurretInfo, suppressTime) == 0x60, "TurretInfo.suppressTime");
static_assert(__builtin_offsetof(TurretInfo, aiSpread) == 0x8C, "TurretInfo.aiSpread");
static_assert(__builtin_offsetof(TurretInfo, playerSpread) == 0x90, "TurretInfo.playerSpread");
static_assert(__builtin_offsetof(TurretInfo, eTeam) == 0x94, "TurretInfo.eTeam");
static_assert(__builtin_offsetof(TurretInfo, convergenceTime) == 0x58, "TurretInfo.convergenceTime");

struct vehicle_gunner_target_t
{
	int valid;
	int unknown4;
	int targetEnt;
	int unknownC;
	vec3_t targetOrigin;
	vec3_t targetOffset;
	int unknown28;
};
static_assert(sizeof(vehicle_gunner_target_t) == 0x2C, "vehicle gunner target");

struct vehicle_turret_t
{
	int fireTime;
	int fireBarrel;
	float barrelOffset;
	int flags;
	float heatVal;
	float onTargetRange;
	int overheating;
	int weaponShotCount;
	int turretState;
};
static_assert(sizeof(vehicle_turret_t) == 0x24, "VehicleTurret");

struct vehicle_gunner_tags_t
{
	int unknown0[2];
	int flash;
	int flash2;
};
static_assert(sizeof(vehicle_gunner_tags_t) == 0x10, "VehicleGunnerTags");

struct vehicle_pathpos_t
{
	short nodeIdx;
	short prevIdx;
	short endOfPath;
	unsigned char unknown6[0x28 - 6];
	vec3_t origin;
	vec3_t angles;
	unsigned char unknown40[0x114 - 0x40];
	int flags;
	struct vehicle_custom_path_t *customPath;
	unsigned char unknown120[0x130 - 0x120];
	struct path_t *aiPath;
	int path_type;
	short startNodeIdx;
	unsigned char unknown13E[0x150 - 0x13E];
};
static_assert(__builtin_offsetof(vehicle_pathpos_t, path_type) == 0x138, "vehicle_pathpos_t.path_type");

struct vehicle_physic_t
{
	vec3_t origin;
	vec3_t prevOrigin;
	vec3_t angles;
	vec3_t prevAngles;
	vec3_t maxAngleVel;
	float yawAccel;
	float yawDecel;
	vec3_t mins;
	vec3_t maxs;
	vec3_t vel;
	unsigned char unknown68[0x8C - 0x68];
	float maxPitchAngle;
	float maxRollAngle;
	unsigned char unknown94[0xC4 - 0x94];
	int wheelSurfType[6];
	unsigned char unknownDC[0x118 - 0xDC];
};
static_assert(__builtin_offsetof(vehicle_physic_t, mins) == 0x44 && __builtin_offsetof(vehicle_physic_t, maxs) == 0x50,
              "vehicle_physic_t bounds");
static_assert(sizeof(vehicle_physic_t) == 0x118, "vehicle_physic_t");

struct vehicle_t
{
	vehicle_pathpos_t pathPos;
	unsigned char unknown150[0x1BC - 0x150];  // pathOffsetFlags ..
	vehicle_physic_t phys;
	int entNum;
	short defIndex;
	int flags;
	int team;
	int moveState;
	vehicle_turret_t turret;
	unsigned char unknown30C[0x368 - 0x30C];
	vehicle_turret_t gunnerTurrets[4];
	unsigned char unknown3F8[0x4EC - 0x3F8];
	unsigned short lookAtText0;
	unsigned short lookAtText1;
	int manualMode;
	float manualSpeed;
	float manualAccel;
	float manualDecel;
	float speed;
	float maxSpeedOverride;
	unsigned char unknown508[0x51C - 0x508];
	int stopAtGoal;
	int stopping;
	unsigned char unknown524[0x528 - 0x524];
	EntHandle lookAtEnt;
	vec3_t targetOrigin;
	vec3_t targetOffset;
	unsigned char unknown544[0x55C - 0x544];
	float yawOverShoot;
	int yawSlowDown;
	float pathTransitionTime;
	float maxPathTransitionTime;
	vec3_t pathTransitionOffset;
	vec3_t pathTransitionAngleOffset;
	unsigned char unknown584[0x5A0 - 0x584];
	vehicle_gunner_target_t gunnerTargets[4];
	float nearGoalNotifyDist;
	vec2_t joltDir;
	float joltTime;
	float joltWave;
	float joltSpeed;
	float joltDecel;
	unsigned char unknown66C[0x684 - 0x66C];  // boneIndex
	int flashTags[4];
	vehicle_gunner_tags_t gunnerTags[4];
	unsigned char unknown6D4[0x6EC - 0x6D4];
	int seats[11];  // boneIndex.seats
	int entryPoints[5];  // boneIndex.entryPoints
	unsigned char unknown72C[4];
	int riders[11];  // entity numbers
	unsigned char unknown75C[0x778 - 0x75C];
	NitrousVehicle *nitrousVehicle;
};
static_assert(__builtin_offsetof(vehicle_t, phys) == 0x1BC, "vehicle_t.phys");
static_assert(__builtin_offsetof(vehicle_t, flags) == 0x2DC, "vehicle_t.flags");
static_assert(__builtin_offsetof(vehicle_t, lookAtEnt) == 0x528, "vehicle_t.lookAtEnt");
static_assert(__builtin_offsetof(vehicle_t, gunnerTargets) == 0x5A0, "vehicle_t.gunnerTargets");
static_assert(__builtin_offsetof(vehicle_t, seats) == 0x6EC, "vehicle_t.seats");
static_assert(__builtin_offsetof(vehicle_t, entryPoints) == 0x718, "vehicle_t.entryPoints");
static_assert(__builtin_offsetof(vehicle_t, riders) == 0x730, "vehicle_t.seats");
static_assert(__builtin_offsetof(vehicle_t, nearGoalNotifyDist) == 0x650, "vehicle_t.nearGoalNotifyDist");
static_assert(__builtin_offsetof(vehicle_t, nitrousVehicle) == 0x778, "vehicle_t.nitrousVehicle");
#endif

struct zbarrier_piece_t
{
	unsigned char state;
	unsigned char scalar;
	unsigned char nextState;
	int startTime;
};
struct zbarrier_ent_t
{
	zbarrier_piece_t pieces[6];
};
static_assert(sizeof(zbarrier_piece_t) == 8, "zbarrier_piece_t");

struct tagInfo_t
{
	gentity_t *parent;
};
static_assert(__builtin_offsetof(tagInfo_t, parent) == 0, "tagInfo_t.parent");

struct gentity_t
{
	entityState_s s;
#ifdef T6_STORE
	entityShared_t r;
	vec3_t mins;   // entityShared_t: mins .. currentAngles
	vec3_t maxs;
	int contents;
	vec3_t absmin;
	vec3_t absmax;
	vec3_t currentOrigin;
	vec3_t currentAngles;
	EntHandle ownerNum;
	int sharedEventTime;  // r.eventTime
	unsigned char unknown154[0x158 - 0x154];
	gclient_t *client;
	actor_t *actor;
	sentient_t *sentient;
	TurretInfo *pTurretInfo;
	void *destructible;
	vehicle_t *vehicle;
	unsigned short model;
	unsigned char physicsObject;
	unsigned char takedamage;
	unsigned char active;
	unsigned char nopickup;
	unsigned char handler;
	unsigned char team;
	unsigned char avoidHandle;
	unsigned char unknown191[0x192 - 0x191];
	unsigned short classname;
	unsigned short target;
	unsigned short targetname;
	unsigned short script_noteworthy;
	unsigned char unknown19A[0x1A0 - 0x19A];
	int spawnflags;
	int flags;
	int eventTime;
	int freeAfterEvent;
	unsigned char unknown1B0[0x1B4 - 0x1B0];
	int clipmask;
	int processedFrame;          // the level.framenum it last ran in (G_RunFrameForEntity)
	EntHandle parent;
	int nextthink;
	int health;
	int maxHealth;
	int damage;
	unsigned char unknown1D0[0x258 - 0x1D0];
	union
	{
		zbarrier_ent_t zbarrier;
		int spawnerTeam;
		struct
		{
			int threshold;
			int accumulate;
			int timestamp;
			int singleUserEntIndex;
			unsigned char perk;
			bool requireLookAt;
			bool ignoreTeam;
			bool excludeTeam;
		} trigger;
		struct
		{
			unsigned char unknown0[0x1C];
			int team;
			unsigned char flags;
			unsigned char unknown21[0x3C - 0x21];
			vec3_t targetOffset;
		} missile;
		struct
		{
			unsigned char unknown0[0x2A4 - 0x258];
			int mode;  // 1 flies straight, 0 in from above
		} missileFlight;  // missile: name made up
		struct
		{
			vec3_t mins;
			vec3_t maxs;
			vec3_t velocity;
		} slide;  // mover.slide
		struct
		{
			unsigned char unknown0[4];  // team: spawnerTeam
			int timestamp;
		} spawner;
		struct
		{
			int spawnTime;
			struct animscripted_t *scripted;
		} actorInfo;
		struct
		{
			int ammoCount;
			int clipAmmoCount;
			Weapon weapon;
		} item[2];
		unsigned char unknown258[0x2B8 - 0x258];
	};
	EntHandle missileTargetEnt;
	unsigned char unknown2BC[0x2D0 - 0x2BC];
	tagInfo_t *tagInfo;
	unsigned char unknown2D8[0x330 - 0x2D8];
	XAnimTree_s *pAnimTree;
	unsigned short disconnectedLinks;
	unsigned char unknown33A[0x350 - 0x33A];
	gentity_t *nextFree;
	int birthTime;
	unsigned char unknown35C[0x368 - 0x35C];
#else
	entityShared_t r;
	unsigned char unknown100[0x18C - 0xF8 - sizeof(entityShared_t)];
	int eventTime;
	unsigned char unknown190[0x30C - 0x190];
	gentity_t *nextFree;
	unsigned char unknown310[0x31C - 0x310];
#endif
};
#ifdef T6_STORE
static_assert(sizeof(gentity_t) == 0x368, "gentity_t");
static_assert(__builtin_offsetof(gentity_t, r.svFlags) == 0xFA, "gentity_t.r.svFlags");
static_assert(__builtin_offsetof(gentity_t, r.broadcastTime) == 0xFC, "gentity_t.r.broadcastTime");
static_assert(__builtin_offsetof(gentity_t, absmin) == 0x11C, "gentity_t.r.absmin");
static_assert(__builtin_offsetof(gentity_t, absmax) == 0x128, "gentity_t.r.absmax");
static_assert(__builtin_offsetof(gentity_t, health) == 0x1C4, "gentity_t.health");
static_assert(__builtin_offsetof(gentity_t, maxHealth) == 0x1C8, "gentity_t.maxHealth");
static_assert(__builtin_offsetof(gentity_t, contents) == 0x118, "gentity_t.r.contents");
static_assert(__builtin_offsetof(gentity_t, vehicle) == 0x180, "gentity_t.vehicle");
static_assert(__builtin_offsetof(gentity_t, ownerNum) == 0x14C, "gentity_t.r.ownerNum");
static_assert(__builtin_offsetof(gentity_t, parent) == 0x1BC, "gentity_t.parent");
static_assert(__builtin_offsetof(gentity_t, trigger.singleUserEntIndex) == 0x264, "gentity_t.trigger.singleUserEntIndex");
static_assert(__builtin_offsetof(gentity_t, actorInfo.scripted) == 0x260, "gentity_t.actorInfo.scripted");
static_assert(__builtin_offsetof(gentity_t, pAnimTree) == 0x330, "gentity_t.pAnimTree");
static_assert(__builtin_offsetof(gentity_t, active) == 0x18C, "gentity_t.active");
static_assert(__builtin_offsetof(gentity_t, pTurretInfo) == 0x170, "gentity_t.pTurretInfo");
static_assert(__builtin_offsetof(gentity_t, s.lerp.u.turret.flags) == 0x70, "gentity_t.s.lerp.u.turret.flags");
static_assert(__builtin_offsetof(gentity_t, s.lerp.teamAndOwnerIndex) == 0x7A, "gentity_t.s.lerp.teamAndOwnerIndex");
static_assert(__builtin_offsetof(gentity_t, classname) == 0x192, "gentity_t.classname");
static_assert(__builtin_offsetof(gentity_t, eventTime) == 0x1A8, "gentity_t.eventTime");
static_assert(__builtin_offsetof(gentity_t, actor) == 0x160, "gentity_t.actor");
static_assert(__builtin_offsetof(gentity_t, processedFrame) == 0x1B8, "gentity_t.processedFrame");
static_assert(__builtin_offsetof(gentity_t, nextthink) == 0x1C0, "gentity_t.nextthink");
static_assert(__builtin_offsetof(gentity_t, missile.targetOffset) == 0x294, "gentity_t.missile.targetOffset");
static_assert(__builtin_offsetof(gentity_t, missileTargetEnt) == 0x2B8, "gentity_t.missileTargetEnt");
static_assert(__builtin_offsetof(gentity_t, tagInfo) == 0x2D0, "gentity_t.tagInfo");
static_assert(__builtin_offsetof(gentity_t, nextFree) == 0x350, "gentity_t.nextFree");
#else
static_assert(sizeof(gentity_t) == 0x31C, "gentity_t");
static_assert(__builtin_offsetof(gentity_t, eventTime) == 0x18C, "gentity_t.eventTime");
static_assert(__builtin_offsetof(gentity_t, nextFree) == 0x30C, "gentity_t.nextFree");
#endif

// How far a player linked to something may turn away from it: where the limits were, are and go to
struct viewClamp
{
	vec2_t start;
	vec2_t current;
	vec2_t goal;
};
struct viewClampState
{
	viewClamp min;
	viewClamp max;
	float accelTime;
	float decelTime;
	float totalTime;
	float startTime;
};
static_assert(sizeof(viewClampState) == 0x40, "viewClampState");

struct gclient_t
{
	playerState_s ps;
#ifdef T6_STORE
	unsigned char unknown2A08[0x5410 - sizeof(playerState_s)];
	int sessionState;            // sess: 0 playing
	int forceSpectatorClient;    // sess
	unsigned char unknown5418[0x5420 - 0x5418];
	int archiveTime;             // sess
	unsigned char unknown5424[0x5428 - 0x5424];
	int connected;
	usercmd_s cmd;               // sess.cmd: the last command
	unsigned char unknown5468[0x54AC - 0x5468];
	char newnetname[32];
	int maxHealth;              // sess
	int enterTime;               // sess
	unsigned char unknown54D4[0x54E0 - 0x54D4];
	float moveSpeedScaleMultiplier;
	int viewmodelIndex;          // sess
	int noSpectate;              // sess
	unsigned char unknown54EC[0x54F0 - 0x54EC];
	int clientIndex;             // sess.cs
	int team;                    // sess.cs.team
	int ffaTeam;                 // sess.cs
	unsigned char unknown54FC[0x5534 - 0x54FC];
	char name[32];               // sess.cs
	unsigned char unknown5554[0x5558 - 0x5554];
	int rank;                    // sess.cs
	int prestige;                // sess.cs
	unsigned char unknown5560[4];
	int lastStandStartTime;      // sess.cs
	int turnedHumanTime;
	int beingRevived;
	unsigned char unknown5570[0x5594 - 0x5570];
	unsigned int perks[2];       // sess.cs
	int voiceConnectivityBits;   // sess.cs
	unsigned char unknown55A0[0x55B0 - 0x55A0];
	int needsRevive;             // sess.cs
	unsigned char unknown55B4[0x55C0 - 0x55B4];
	int statusIcon;              // sess.cs.score.status_icon
	int place;                   // sess.cs.score: among the connected players, from 1
	int score;
	int kills;
	int assists;
	int deaths;
	int wagerWinnings;
	int scoreboardColumns[5];
	unsigned char unknown55F0[0x5600 - 0x55F0];
	int currentStreak;           // sess.cs.score
	int clientUIVisibilityFlags; // sess.cs
	int offhandWeaponVisible;    // sess.cs
	unsigned char unknown560C[0x5680 - 0x560C];
	int spectatorClient;
	int flags;
	unsigned char unknown5688[0x568C - 0x5688];
	bitarray<64> button_bits;
	bitarray<64> oldbutton_bits;
	bitarray<64> latched_button_bits;
	bitarray<64> button_bitsSinceLastFrame;
	unsigned char unknown56AC[0x56B4 - 0x56AC];
	int damage_blood;
	vec3_t damage_from;
	unsigned char unknown56C4[0x56D0 - 0x56C4];
	int lastVoiceTime;
	unsigned char unknown56D4[0x56D8 - 0x56D4];
	int switchSeatTime;
	unsigned char unknown56DC[0x56FA - 0x56DC];
	bool link_useTagAnglesForViewAngles;
	bool link_useBaseAnglesForViewClamp;
	float linkAnglesFrac;
	viewClampState link_viewClamp;
	unsigned char unknown5740[0x5750 - 0x5740];
	int compassPingTime;
	unsigned char unknown5754[0x57E0 - 0x5754];
	int revive;
	unsigned char unknown57E4[0x57F0 - 0x57E4];
	int lastStand;
	int lastStandTime;
#else
	unsigned char unknown2A08[0x5808 - 0x2A08];
#endif
};
#ifdef T6_STORE
static_assert(__builtin_offsetof(gclient_t, lastVoiceTime) == 0x56D0, "gclient_t.lastVoiceTime");
static_assert(__builtin_offsetof(gclient_t, clientIndex) == 0x54F0, "gclient_t.sess.cs.clientIndex");
static_assert(__builtin_offsetof(gclient_t, team) == 0x54F4, "gclient_t.team");
static_assert(__builtin_offsetof(gclient_t, needsRevive) == 0x55B0, "gclient_t.needsRevive");
static_assert(__builtin_offsetof(gclient_t, currentStreak) == 0x5600, "gclient_t.currentStreak");
static_assert(__builtin_offsetof(gclient_t, lastStandStartTime) == 0x5564, "gclient_t.lastStandStartTime");
static_assert(__builtin_offsetof(gclient_t, turnedHumanTime) == 0x5568, "gclient_t.turnedHumanTime");
static_assert(__builtin_offsetof(gclient_t, beingRevived) == 0x556C, "gclient_t.beingRevived");
static_assert(__builtin_offsetof(gclient_t, offhandWeaponVisible) == 0x5608, "gclient_t.offhandWeaponVisible");
static_assert(__builtin_offsetof(gclient_t, compassPingTime) == 0x5750, "gclient_t.compassPingTime");
static_assert(__builtin_offsetof(gclient_t, revive) == 0x57E0, "gclient_t.revive");
static_assert(__builtin_offsetof(gclient_t, lastStand) == 0x57F0, "gclient_t.lastStand");
static_assert(__builtin_offsetof(gclient_t, lastStandTime) == 0x57F4, "gclient_t.lastStandTime");
static_assert(sizeof(gclient_t) == 0x57F8, "gclient_t");
static_assert(__builtin_offsetof(gentity_t, client) == 0x158, "gentity_t.client");
static_assert(__builtin_offsetof(gclient_t, forceSpectatorClient) == 0x5414, "gclient_t.sess.forceSpectatorClient");
static_assert(__builtin_offsetof(gclient_t, archiveTime) == 0x5420, "gclient_t.sess.archiveTime");
static_assert(__builtin_offsetof(gclient_t, newnetname) == 0x54AC, "gclient_t.sess.newnetname");
static_assert(__builtin_offsetof(gclient_t, maxHealth) == 0x54CC, "gclient_t.sess.maxHealth");
static_assert(__builtin_offsetof(gclient_t, enterTime) == 0x54D0, "gclient_t.enterTime");
static_assert(__builtin_offsetof(gclient_t, perks) == 0x5594, "gclient_t.perks");
static_assert(__builtin_offsetof(gclient_t, flags) == 0x5684, "gclient_t.flags");
static_assert(__builtin_offsetof(gclient_t, rank) == 0x5558, "gclient_t.sess.cs.rank");
static_assert(__builtin_offsetof(gclient_t, voiceConnectivityBits) == 0x559C, "gclient_t.sess.cs");  // 1401E8750
static_assert(__builtin_offsetof(gclient_t, damage_blood) == 0x56B4, "gclient_t.damage_blood");
static_assert(__builtin_offsetof(gclient_t, link_viewClamp) == 0x5700, "gclient_t.link_viewClamp");
static_assert(__builtin_offsetof(gclient_t, linkAnglesFrac) == 0x56FC, "gclient_t.linkAnglesFrac");
// SpectatorThink 140259DB0
static_assert(__builtin_offsetof(gclient_t, cmd) == 0x542C, "gclient_t.sess.cmd");
static_assert(__builtin_offsetof(gclient_t, noSpectate) == 0x54E8, "gclient_t.sess.noSpectate");
static_assert(__builtin_offsetof(gclient_t, button_bits) == 0x568C, "gclient_t.button_bits");
static_assert(__builtin_offsetof(gclient_t, button_bitsSinceLastFrame) == 0x56A4, "gclient_t.button_bitsSinceLastFrame");
#else
static_assert(sizeof(gclient_t) == 0x5808, "gclient_t");
#endif

struct actor_t
{
#ifdef T6_STORE
	unsigned char unknown0[0x58];
	struct
	{
		int eTransition;             // ai_state_transition_t: 3 leaves the state (AIS_TRANSITION_POP)
		int eState;
	} transitions[13];               // state (ActorState)
	unsigned int transitionCount;
	int eSimulatedState[6];          // ai_state_t: 9 plays a scripted animation (AIS_SCRIPTEDANIM)
	unsigned int simulatedStateLevel;
	unsigned char unknownE0[0x1DF0 - 0xE0];
	struct
	{
		vec3_t vOrigin;
		vec3_t vVelocity;
		unsigned char unknown18[0x4C - 0x18];
		vec3_t vMins;
		vec3_t vMaxs;
	} Physics;
	unsigned char unknown1E54[0x3300 - 0x1E54];
#else
	unsigned char unknown0[0x2720];
#endif
};

#ifdef T6_STORE
static_assert(__builtin_offsetof(actor_t, Physics.vVelocity) == 0x1DFC, "actor_t.Physics.vVelocity");
static_assert(__builtin_offsetof(vehicle_t, phys.vel) == 0x218, "vehicle_t.phys.vel");
static_assert(sizeof(actor_t) == 0x3300, "actor_t");
static_assert(__builtin_offsetof(actor_t, Physics.vMins) == 0x1E3C, "actor_t.Physics.vMins");
static_assert(__builtin_offsetof(actor_t, simulatedStateLevel) == 0xDC, "actor_t.state.simulatedStateLevel");
#endif

struct pathnode_t;
// game/g_path.h: where an actor or a bot is going
struct pathpoint_t
{
	vec3_t vOrigPoint;
	vec2_t fDir2D;
	float fOrigLength;
	int iNodeNum;  // -1 for a point that is no node
};
static_assert(sizeof(pathpoint_t) == 0x1C, "pathpoint_t");
struct path_t
{
	pathpoint_t pts[32];
	short wPathLen;
	short wOrigPathLen;
	short wDodgeCount;
	short wNegotiationStartNode;  // the point of the path a negotiation starts from, 0 for none
	short lookaheadNextNode;
	short pathChangeNotifyNode;
	short wDodgeEntity;
	unsigned char unknown38E[0x3A8 - 0x38E];
	vec3_t lookaheadDir;
	vec3_t lookaheadPos;
	float fLookaheadDist;
	unsigned char unknown3C4[0x3D8 - 0x3C4];
	int iPathClearedTime;
	unsigned char unknown3DC[0x3F9 - 0x3DC];
	bool lookaheadHitsStairs;
	unsigned char unknown3FA[0x414 - 0x3FA];
};
static_assert(sizeof(path_t) == 0x414, "path_t");

struct bot_goal_t
{
	vec3_t position;
	pathnode_t *node;
	float radius;
	int time;
	unsigned short notify;
	int priority;  // BotGoalPriority: 0 for a goal not in use
};
#ifdef T6_STORE
static_assert(sizeof(bot_goal_t) == 0x28, "bot_goal_t");
#endif

struct bot_t
{
	gentity_t *ent;
	bot_goal_t goals[4];
	struct
	{
		Weapon grenadeWeapon;  // none when no throw is under way
		vec3_t grenadeOrigin;
		int grenadeTime;       // no other throw before this
	} aim;
	unsigned char unknownBC[0xDC - 0xBC];  // steering
	path_t path;
	vec3_t vLookAt;
	pathnode_t *failsafe;
	unsigned int weapon;
	int stance;
	int useButtonEndTime;
	unsigned char unknown514[0x538 - 0x514];
	unsigned short flags;
};
#ifdef T6_STORE
static_assert(sizeof(bot_t) == 0x540, "bot_t");
static_assert(__builtin_offsetof(bot_t, vLookAt) == 0x4F0 && __builtin_offsetof(bot_t, aim) == 0xA8, "bot_t.vLookAt");
static_assert(__builtin_offsetof(bot_t, weapon) == 0x508, "bot_t.weapon");
static_assert(__builtin_offsetof(bot_t, flags) == 0x538, "bot_t.flags");
#endif

// The last bone matrix a script asked for
struct cached_tag_mat_t
{
	int time;
	int entnum;
	unsigned short name;
	vec3_t tagMat[4];  // axis, then origin
};
static_assert(sizeof(cached_tag_mat_t) == 0x3C, "cached_tag_mat_t");

// An effect that blocks sight (Scr_FXBlockSight)
struct sv_FxVisBlock_t
{
	const gentity_t *fxEnt;
	float radius;
};

struct ZBarrierType;
struct level_locals_t
{
	gclient_t *clients;
	gentity_t *gentities;
	int gentitySize;
	int num_entities;
	gentity_t *firstFreeEnt;
	gentity_t *lastFreeEnt;
#ifdef T6_STORE
	unsigned char unknown28[0x48 - 0x28];
	sentient_t *sentients;
	actor_t *actors;
	unsigned char unknown58[0x60 - 0x58];
	bot_t *bots;
	unsigned char unknown68[0x78 - 0x68];
	int initializing;
	unsigned char unknown7C[0x80 - 0x7C];
	int maxclients;
	unsigned char unknown84[0xCC - 0x84];
	objective_t objectives[32];
	int objectivesClientMask[32][2];
	int framenum;
	int time;
	int previousTime;
	int frametime;
	int startTime;
	unsigned char unknown7E0[0x13F0 - 0x7E0];
	EntHandle droppedWeaponCue[32];
	int savepersist;
	unsigned char unknown1474[0x1480 - 0x1474];
	int bPlayerIgnoreRadiusDamageLatched;
	int currentEntityThink;      // the entity number G_RunFrame is at, -1 outside its loop
	int registerWeapons;
	unsigned char unknown148C[0x1494 - 0x148C];
	cached_tag_mat_t cachedTagMat;
	unsigned char unknown14D0[0x2D48 - 0x14D0];
	int scriptPrintChannel;
	vec2_t compassMapUpperLeft;
	vec2_t compassMapWorldSize;
	unsigned char unknown2D5C[0x2D64 - 0x2D5C];
	int finished;                // 1: exitLevel was called, 2: map_restart (GScr_MapRestart)
	int manualNameChange;
	unsigned char unknown2D6C[0x3170 - 0x2D6C];
	int numConnectedClients;
	int sortedClients[18];       // client numbers, best first
	int bUpdateScoresForIntermission;
	int numVotingClients;
	unsigned char unknown31C4[0x3208 - 0x31C4];
	int bombTimer[2];            // matchState.archivedState: a bomb's end time, primary and secondary
	int roundsPlayed;
	unsigned char unknown3214[0x325C - 0x3214];
	int scoreboardColumnTypes[5];  // matchState.unarchivedState: scoreboardColumnType_t
	unsigned char unknown3270[0x3280 - 0x3270];
	int teamScores[10];
	unsigned char unknown32A8[4];
	unsigned int teamHasSpyplane[10];
	unsigned int teamHasSatellite[10];
	unsigned int teamHasMeat[10];
	unsigned char unknown3324[0x3B24 - 0x3324];
	int voteTime;
	int voteExecuteTime;
	int voteYes;
	int voteNo;
	unsigned char unknown3B34[0x3B40 - 0x3B34];
	sv_FxVisBlock_t fxVisibilityEnts[32];
	unsigned char unknown3D40[4];
	bool hostMigrationActive;
	int hostMigrationStart;
	unsigned char unknown3D4C[0x9F78 - 0x3D4C];
	ZBarrierType *zbarrierTypes[255];
#else
	unsigned char unknown18[0x2C - 0x18];
	actor_t *actors;
	unsigned char unknown30[0x798 - 0x30];
	int time;
#endif
};
#ifdef T6_STORE
static_assert(__builtin_offsetof(level_locals_t, num_entities) == 0x14, "level_locals_t.num_entities");
static_assert(__builtin_offsetof(level_locals_t, lastFreeEnt) == 0x20, "level_locals_t.lastFreeEnt");
static_assert(__builtin_offsetof(level_locals_t, actors) == 0x50, "level_locals_t.actors");
static_assert(__builtin_offsetof(level_locals_t, objectives) == 0xCC, "level_locals_t.objectives");
static_assert(__builtin_offsetof(level_locals_t, objectivesClientMask) == 0x6CC, "level_locals_t.objectivesClientMask");
static_assert(__builtin_offsetof(level_locals_t, time) == 0x7D0, "level_locals_t.time");
#else
static_assert(__builtin_offsetof(level_locals_t, num_entities) == 0xC, "level_locals_t.num_entities");
static_assert(__builtin_offsetof(level_locals_t, lastFreeEnt) == 0x14, "level_locals_t.lastFreeEnt");
static_assert(__builtin_offsetof(level_locals_t, actors) == 0x2C, "level_locals_t.actors");
static_assert(__builtin_offsetof(level_locals_t, time) == 0x798, "level_locals_t.time");
#endif

#ifdef T6_STORE
static_assert(__builtin_offsetof(level_locals_t, initializing) == 0x78, "level_locals_t.initializing");
static_assert(__builtin_offsetof(level_locals_t, droppedWeaponCue) == 0x13F0, "level_locals_t.droppedWeaponCue");
static_assert(__builtin_offsetof(level_locals_t, cachedTagMat) == 0x1494, "level_locals_t.cachedTagMat");
static_assert(__builtin_offsetof(level_locals_t, manualNameChange) == 0x2D68, "level_locals_t.manualNameChange");
static_assert(__builtin_offsetof(level_locals_t, fxVisibilityEnts) == 0x3B40, "level_locals_t.fxVisibilityEnts");
static_assert(__builtin_offsetof(level_locals_t, teamScores) == 0x3280, "level_locals_t.teamScores");
static_assert(__builtin_offsetof(level_locals_t, startTime) == 0x7DC, "level_locals_t.startTime");
static_assert(__builtin_offsetof(level_locals_t, bPlayerIgnoreRadiusDamageLatched) == 0x1480, "level_locals_t.bPlayerIgnoreRadiusDamageLatched");
static_assert(__builtin_offsetof(level_locals_t, roundsPlayed) == 0x3210, "level_locals_t.roundsPlayed");
static_assert(__builtin_offsetof(level_locals_t, teamHasSpyplane) == 0x32AC, "level_locals_t.teamHasSpyplane");
static_assert(__builtin_offsetof(level_locals_t, teamHasSatellite) == 0x32D4, "level_locals_t.teamHasSatellite");
static_assert(__builtin_offsetof(level_locals_t, teamHasMeat) == 0x32FC, "level_locals_t.teamHasMeat");
static_assert(__builtin_offsetof(level_locals_t, voteTime) == 0x3B24, "level_locals_t.voteTime");
static_assert(__builtin_offsetof(level_locals_t, voteYes) == 0x3B2C, "level_locals_t.voteYes");
static_assert(__builtin_offsetof(level_locals_t, voteNo) == 0x3B30, "level_locals_t.voteNo");
static_assert(__builtin_offsetof(level_locals_t, hostMigrationActive) == 0x3D44, "level_locals_t.hostMigrationActive");
static_assert(__builtin_offsetof(gentity_t, s.lerp.u.zbarrier.barrierTypeIndex) == 0x54, "zbarrier.barrierTypeIndex");
static_assert(__builtin_offsetof(gentity_t, s.lerp.u.zbarrier.pieces) == 0x58, "LerpEntityStateZBarrier.pieces");
static_assert(__builtin_offsetof(gentity_t, zbarrier.pieces) == 0x258, "gentity_t.zbarrier.pieces");
static_assert(__builtin_offsetof(level_locals_t, zbarrierTypes) == 0x9F78, "level_locals_t.zbarrierTypes");
static_assert(__builtin_offsetof(level_locals_t, hostMigrationStart) == 0x3D48, "level_locals_t.hostMigrationStart");
#endif
extern level_locals_t level;  // g_main_mp.cpp
extern gentity_t g_entities[MAX_GENTITIES];

void G_InitGentity(gentity_t *e);
void G_PrintEntities();
gentity_t *G_Spawn();
