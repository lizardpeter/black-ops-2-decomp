// bgame/bg_vehicle.cpp (CoDMPServer_PC: bg_vehicle.obj)
//
// The vehicles a player drives: moving along the ground, and what the others are sent. Store builds.
#ifdef T6_STORE

#include "bgame/bg_vehicle_store.h"
#include "game_mp/g_local_mp.h"
#include "universal/dvar.h"

extern const dvar_t *bg_vehicle_overclip;
extern const dvar_t *bg_vehicle_trace_offset;
extern const dvar_t *bg_vehicle_ground_min_normal;
extern int g_num_server_trace_calls;
extern int g_num_client_trace_calls;

// The fields of a vehicle's definition used here (0xDD8 bytes; VehicleDef in the server's PDB)
struct VehicleDef
{
	unsigned char unknown0[0x664];
	int fakeBodyStabilizer;
	unsigned char unknown668[0x688 - 0x668];
	int vehHelicopterQuadRotor;
};
static_assert(__builtin_offsetof(VehicleDef, fakeBodyStabilizer) == 0x664, "VehicleDef.fakeBodyStabilizer");          // 140643ECB
static_assert(__builtin_offsetof(VehicleDef, vehHelicopterQuadRotor) == 0x688, "VehicleDef.vehHelicopterQuadRotor");  // 140643F04

enum
{
	ET_HELICOPTER = 0xC,  // entityState_s.eType (name descriptive)
	TR_INTERPOLATE = 1,   // trajectory_t.trType
};

// 00946D80  bg_pmove.cpp:361 (inlined): a trace through what the player's own cache holds
static void PM_trace(pmove_t *pm, trace_t *results, const vec3_t &start, const vec3_t &mins, const vec3_t &maxs,
                     const vec3_t &end, int passEntityNum, int contentMask)
{
	if (pm->handler == PMOVE_HANDLER_SERVER)
		++g_num_server_trace_calls;
	else
		++g_num_client_trace_calls;
	col_context_t context;
	auto *proximity = reinterpret_cast<colgeom_visitor_inlined_t<300> *>(pm->proximity_data);
	proximity->update(start, end, mins, maxs, contentMask);
	context.prims = proximity->prims;
	context.nprims = proximity->nprims;
	pmoveHandlers[pm->handler].trace(results, start, mins, maxs, end, passEntityNum, contentMask, context);
}

// 0095E690  bg_vehicle.cpp:508 (1406404B0): the velocity left after meeting a surface
void BG_VehicleClipVelocity(const vec3_t &in, const vec3_t &normal, vec3_t &out)
{
	const float into = normal.x * in.x + normal.y * in.y + normal.z * in.z;
	const float back = __builtin_fabsf(into) * Dvar_GetFloat(bg_vehicle_overclip) - into;
	out.x = normal.x * back + in.x;
	out.y = normal.y * back + in.y;
	out.z = normal.z * back + in.z;
}

// 0095F460  bg_vehicle.cpp:1588 (140643E30): the driver's vehicle as an entity the others are sent
void BG_PlayerStateToVehicleState(LocalClientNum_t localClientNum, const playerState_s *ps, entityState_s *s, int snap,
                                  unsigned char handler)
{
	const VehicleDef *vehDef = bgVehicleHanders[handler].vehicle(localClientNum, ps);
	s->lerp.pos.trType = TR_INTERPOLATE;
	s->lerp.pos.trTime = 0;
	s->lerp.pos.trDuration = 0;
	s->lerp.pos.trDelta = ps->vehicleState.velocity;
	s->lerp.pos.trBase = ps->vehicleState.origin;
	s->lerp.apos.trType = TR_INTERPOLATE;
	s->lerp.apos.trTime = 0;
	s->lerp.apos.trDuration = 0;
	s->lerp.apos.trDelta.x = 0.0f;
	s->lerp.apos.trDelta.y = 0.0f;
	s->lerp.apos.trDelta.z = 0.0f;
	s->lerp.apos.trBase = ps->vehicleState.angles;
	if (vehDef->fakeBodyStabilizer)
	{
		s->lerp.u.vehicle.bodyPitch = (short)(int)ps->vehicleState.tilt[0];
		s->lerp.u.vehicle.bodyRoll = ps->vehicleState.tilt[1];
	}
	s->lerp.u.vehicle.steerYaw = 0.0f;
	s->animState = (short)ps->vehicleState.flags;
	// BG_PlayerStateToVehicleStateHelicopter, inlined
	if (s->eType == ET_HELICOPTER && vehDef->vehHelicopterQuadRotor)
	{
		BG_CalculateRotorArms(vehDef, ps->vehicleState.velocity, ps->vehicleState.angles, ps->vehicleState.angVelocity, s, 1.0f);
	}
}

// 0095F7F0  bg_vehicle.cpp:454 (140640200): looks for the ground just above and below the vehicle
void BG_VehicleGroundTrace(pmove_t *pm, VehicleState *vehicleState, GroundTrace *groundTrace, float /*dt*/)
{
	const float offset = Dvar_GetFloat(bg_vehicle_trace_offset);
	vec3_t start, end;
	start.x = vehicleState->origin.x;
	start.y = vehicleState->origin.y;
	start.z = vehicleState->origin.z + offset;
	end.x = vehicleState->origin.x;
	end.y = vehicleState->origin.y;
	end.z = vehicleState->origin.z - offset;
	PM_trace(pm, &groundTrace->trace, start, vehicleState->mins, vehicleState->maxs, end, vehicleState->entity,
	         vehicleState->clipmask);
	const float fraction = groundTrace->trace.fraction;
	if (fraction < 1.0f)
	{
		groundTrace->location.x = (end.x - start.x) * fraction + start.x;
		groundTrace->location.y = (end.y - start.y) * fraction + start.y;
		groundTrace->location.z = (end.z - start.z) * fraction + start.z;
	}
	else
		groundTrace->location = end;
	groundTrace->onGround = 0;
	groundTrace->hasGround = 0;
	groundTrace->validGroundNormal = 0;
	if (groundTrace->trace.allsolid && !BG_VehicleCorrectAllSolid(pm, vehicleState, &groundTrace->trace))
	{
		if (groundTrace->trace.walkable)
			groundTrace->onGround = 1;
		return;
	}
	if (groundTrace->trace.fraction < 1.0f)
	{
		groundTrace->hasGround = 1;
		groundTrace->onGround = 1;
		if (!groundTrace->trace.walkable && groundTrace->trace.normal[2] < Dvar_GetFloat(bg_vehicle_ground_min_normal))
			return;
		groundTrace->validGroundNormal = 1;
	}
}

// 00961010  bg_vehicle.cpp:1004 (140641FA0): along the ground, without losing speed to a slope
void BG_VehicleGroundMove(pmove_t *pm, VehicleState *vehicleState, const GroundTrace *groundTrace, int gravity, float dt)
{
	const vec3_t before = vehicleState->velocity;
	vec3_t &velocity = vehicleState->velocity;
	const float speed = __builtin_sqrtf(before.y * before.y + before.x * before.x);
	BG_VehicleClipVelocity(before, vehicleState->groundNormal, velocity);
	if (velocity.y * before.y + velocity.x * before.x + before.z * velocity.z > 0.0f)
	{
		float length = __builtin_sqrtf(velocity.y * velocity.y + velocity.x * velocity.x);
		if (-length >= 0.0f)
			length = 1.0f;
		const float inverse = 1.0f / length;
		velocity.x *= inverse;
		velocity.y *= inverse;
		velocity.x *= speed;
		velocity.y *= speed;
	}
	if (velocity.x != 0.0f || velocity.y != 0.0f || gravity)
		BG_VehicleStepSlideMove(pm, vehicleState, groundTrace, gravity, dt);
}
#endif
