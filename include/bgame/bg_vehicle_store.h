// bgame/bg_vehicle.h: vehicles a player drives, Store x64 layout; only the fields reconstructed code uses.
#pragma once
#include "bgame/bg_collision_store.h"
#include "bgame/bg_pmove_store.h"

struct entityState_s;
struct VehicleDef;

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
	void (*unknown8[8])();  // playerEvent .. isEntWalkable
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
