// bgame/bg_vehicle.h: vehicles a player drives, Store x64 layout; only the fields reconstructed code uses.
#pragma once
#include "bgame/bg_collision_store.h"
#include "bgame/bg_pmove_store.h"

struct entityState_s;

struct GraphFloat;
struct Material;

// A vehicle type's settings (vehicles/<name>, 0xDD8 bytes): the parts reconstructed code uses
struct VehicleButton  // name made up: one of a vehicle's keys, by its name in the file and its number
{
	const char *name;
	int keynum;
};

struct VehicleDriveBySound
{
	int apex;
	const char *name;
	unsigned int alias;
};

struct VehicleEngineSound
{
	const char *name;
	unsigned int alias;
	float params[5];
};

// How far a seat's rider may turn the view
struct view_limits_t
{
	float horizSpanLeft;
	float horizSpanRight;
	float vertSpanUp;
	float vertSpanDown;
	unsigned char unknown10[0x20 - 0x10];
};
static_assert(sizeof(view_limits_t) == 0x20, "view_limits_t");

struct VehicleDef
{
	const char *name;
	short type;
	int remoteControl;
	int bulletDamage;           // whether each kind of damage hurts it
	int armorPiercingDamage;
	int grenadeDamage;
	int projectileDamage;
	int projectileSplashDamage;
	int heavyExplosiveDamage;
	short cameraMode;
	unsigned char unknown2A[0xB8 - 0x2A];
	int isDrivable;
	int numberOfSeats;
	int numberOfGunners;
	int seatSwitchOrder[11];
	int driverControlledGunPos;
	float entryPointRadius[5];
	unsigned char unknown108[0x118 - 0x108];
	float maxSpeed;
	unsigned char unknown11C[0x130 - 0x11C];
	float maxBodyPitch;
	float maxBodyRoll;
	unsigned char unknown138[0x170 - 0x138];
	const char *turretWeapon;
	view_limits_t turretViewLimits;
	float turretRotRate;
	int turretClampPlayerView;
	unsigned char unknown1A0[0x1A8 - 0x1A0];
	const char *gunnerWeapon[4];
	unsigned short gunnerWeaponIndex[4];
	float gunnerRotRate;
	vec2_t gunnerRestAngles[4];
	view_limits_t passengerViewLimits[6];
	unsigned char unknown2B4[0x2B8 - 0x2B4];
	const char *sndNames[2];
	unsigned int sndIndices[2];
	unsigned char unknown2D0[0x574 - 0x2D0];
	float boostSpeedIncrease;
	unsigned char unknown578[0x580 - 0x578];
	const char *compassIcon;
	Material *compassIconMaterial;
	VehicleButton gasButton;
	VehicleButton reverseBrakeButton;
	VehicleButton handBrakeButton;
	VehicleButton attackButton;
	VehicleButton attackSecondaryButton;
	VehicleButton boostButton;
	VehicleButton moveUpButton;
	VehicleButton moveDownButton;
	VehicleButton switchSeatButton;
	const char *steerGraphName;
	GraphFloat *steerGraph;
	const char *accelGraphName;
	GraphFloat *accelGraph;
	int isNitrous;
	unsigned char unknown644[0x664 - 0x644];
	int fakeBodyStabilizer;
	unsigned char unknown668[0x688 - 0x668];
	int vehHelicopterQuadRotor;
	unsigned char unknown68C[0x6B4 - 0x68C];
	int joltVehicle;
	int joltVehicleDriver;
	float joltMaxTime;
	float joltTime;
	float joltWaves;
	float joltIntensity;
	unsigned char unknown6CC[0x7E0 - 0x6CC];
	VehicleDriveBySound driveBySounds[40];
	unsigned char unknownBA0[0xBD8 - 0xBA0];  // doFootSteps, isSentient, engine from its idleRpms
	VehicleEngineSound engineOnload[5];       // engine.onload, engine.offload
	VehicleEngineSound engineOffload[5];
	unsigned char unknownD18[0xDD8 - 0xD18];
};
static_assert(__builtin_offsetof(VehicleDef, bulletDamage) == 0x10, "VehicleDef.bulletDamage");
static_assert(__builtin_offsetof(VehicleDef, turretViewLimits) == 0x178, "VehicleDef.turretViewLimits");
static_assert(__builtin_offsetof(VehicleDef, passengerViewLimits) == 0x1F4, "VehicleDef.passengerViewLimits");
static_assert(sizeof(VehicleDef) == 0xDD8, "VehicleDef (the server PDB's, x64)");
static_assert(__builtin_offsetof(VehicleDef, bulletDamage) == 0x10 && __builtin_offsetof(VehicleDef, cameraMode) == 0x28,
              "VehicleDef damage flags");
static_assert(__builtin_offsetof(VehicleDef, seatSwitchOrder) == 0xC4, "VehicleDef.seatSwitchOrder");
static_assert(__builtin_offsetof(VehicleDef, entryPointRadius) == 0xF4, "VehicleDef.entryPointRadius");
static_assert(__builtin_offsetof(VehicleDef, driverControlledGunPos) == 0xF0, "VehicleDef.driverControlledGunPos");
static_assert(__builtin_offsetof(VehicleDef, gunnerRestAngles) == 0x1D4, "VehicleDef.gunnerRestAngles");
static_assert(__builtin_offsetof(VehicleDef, sndNames) == 0x2B8, "VehicleDef.sndNames");
static_assert(__builtin_offsetof(VehicleDef, joltVehicle) == 0x6B4, "VehicleDef.joltVehicle");
static_assert(__builtin_offsetof(VehicleDef, gasButton) == 0x590, "VehicleDef.gasButton");              // 1406442D6
static_assert(__builtin_offsetof(VehicleDef, steerGraphName) == 0x620, "VehicleDef.steerGraphName");    // 140644372
static_assert(__builtin_offsetof(VehicleDef, fakeBodyStabilizer) == 0x664, "VehicleDef.fakeBodyStabilizer");          // 140643ECB
static_assert(__builtin_offsetof(VehicleDef, vehHelicopterQuadRotor) == 0x688, "VehicleDef.vehHelicopterQuadRotor");  // 140643F04
static_assert(__builtin_offsetof(VehicleDef, driveBySounds) == 0x7E0, "VehicleDef.driveBySounds");      // 1406443D0
static_assert(__builtin_offsetof(VehicleDef, engineOffload) == 0xC78, "VehicleDef.engine.offload");     // 140644443

// What a frame of a vehicle's movement works on (the server PDB's; no pointers)
struct VehicleState
{
	int entity;
	vec3_t origin;
	vec3_t angles;
	vec3_t velocity;
	vec3_t angVelocity;
	vec3_t previousOrigin;
	vec3_t previousAngles;
	vec3_t bodyVelocity;
	float tilt[2];
	float tiltVelocity[2];
	vec3_t mins;
	vec3_t maxs;
	float targetHeightDelta;
	float lastGroundHeight;
	int clipmask;
	vec3_t groundNormal;
};
static_assert(sizeof(VehicleState) == 0x98, "VehicleState");
static_assert(__builtin_offsetof(VehicleState, velocity) == 0x1C, "VehicleState.velocity");
static_assert(__builtin_offsetof(VehicleState, mins) == 0x68, "VehicleState.mins");
static_assert(__builtin_offsetof(VehicleState, groundNormal) == 0x8C, "VehicleState.groundNormal");

struct GroundTrace
{
	trace_t trace;
	vec3_t location;
	int onGround;
	int hasGround;
	int validGroundNormal;
};
static_assert(sizeof(GroundTrace) == 0x60, "GroundTrace");
static_assert(__builtin_offsetof(GroundTrace, onGround) == 0x4C, "GroundTrace.onGround");

// What the client and the server do differently for vehicles, by pmove_t.handler
struct VehicleHandler
{
	const VehicleDef *(*vehicle)(LocalClientNum_t localClientNum, const playerState_s *ps);
	int (*wheel)(const pmove_t *pm, int wheelIndex, vec3_t &position);  // the parameters' names are made up
	colgeom_visitor_inlined_t<300> *(*proximityCache)(LocalClientNum_t localClientNum, const playerState_s *ps);
	const void *(*collmap)(LocalClientNum_t localClientNum, int entityNum);  // PhysGeomList
};
extern VehicleHandler bgVehicleHanders[2];  // the original's spelling

// The same for movement at large
struct pmoveHandler_t
{
	void (*trace)(trace_t *results, const vec3_t &start, const vec3_t &mins, const vec3_t &maxs, const vec3_t &end,
	              int passEntityNum, int contentMask, col_context_t &context);
	void (*playerEvent)(int clientNum, int event);
	void (*unknown10[4])();  // getEntityOriginAngles .. entityLinkFromPMove
	Weapon (*getPlayerWeapon)(playerState_s *ps, LocalClientNum_t localClientNum);
	void (*unknown38[2])();  // setVehDriverInputs .. isEntWalkable
};
static_assert(sizeof(pmoveHandler_t) == 0x48, "pmoveHandler_t (Store)");  // 140640349
extern pmoveHandler_t pmoveHandlers[2];

void BG_VehicleClipVelocity(const vec3_t &in, const vec3_t &normal, vec3_t &out);
int BG_VehicleCorrectAllSolid(pmove_t *pm, VehicleState *vehicleState, trace_t *trace);
void BG_VehicleGroundTrace(pmove_t *pm, VehicleState *vehicleState, GroundTrace *groundTrace, float dt);
void BG_VehicleStepSlideMove(pmove_t *pm, VehicleState *vehicleState, const GroundTrace *groundTrace, int gravity, float dt);
void BG_VehicleGroundMove(pmove_t *pm, VehicleState *vehicleState, const GroundTrace *groundTrace, int gravity, float dt);
void BG_CalculateRotorArms(const VehicleDef *vehDef, const vec3_t &velocity, const vec3_t &angles, const vec3_t &angVelocity,
                           entityState_s *s, float scale);
void BG_PlayerStateToVehicleState(LocalClientNum_t localClientNum, const playerState_s *ps, entityState_s *s, int snap,
                                  unsigned char handler);
