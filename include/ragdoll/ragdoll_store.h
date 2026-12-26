// ragdoll/ragdoll.h, Store build: a body, from the server's PDB laid out for x64
#pragma once
#ifdef T6_STORE
#include "universal/q_shared.h"

struct DObj;
enum RagdollBodyState : int
{
	BS_DEAD = 0,
};
struct RagdollBody
{
	int references;
	int ragdollDef;
	int dobj;
	DObj *obj;
	const void *pose;  // cpose_t
	vec3_t poseOffset;
	int localClientNum;
	RagdollBodyState state;
	int stateMsec;
	int stateFrames;
	int velCaptureMsec;
	int stableTime;
	int numBones;
	unsigned char unknown48[0xD00 - 0x48];  // bones ..: not read yet
};
static_assert(sizeof(RagdollBody) == 0xD00 && __builtin_offsetof(RagdollBody, state) == 0x30, "RagdollBody (x64)");
bool Ragdoll_BodyNewState(RagdollBody *body, RagdollBodyState state);
#endif
