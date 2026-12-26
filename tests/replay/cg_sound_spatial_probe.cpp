// Replay the client-side part of SND_PlayInternal's moving source path against the mapped Store executable.
#include "cgame/cg_sound_spatial_store.h"
#include <cstring>
#include <initializer_list>

#define MS __attribute__((ms_abi))
enum { MAX_FAKE_ENTITIES = 768 };
cg_t *cgArray;
#ifdef T6_STORE_SP
using Entity = centity_sp_t;
using Globals = cg_sp_t;
centity_sp_t *cg_entitiesArray_sp[1];
static trajectory_t &previous(Entity &cent) { return cent.prevPos; }
static trajectory_t &following(Entity &cent) { return cent.nextPos; }
#else
using Entity = centity_t;
using Globals = cg_t;
centity_t *cg_entitiesArray[1];
static trajectory_t &previous(Entity &cent) { return cent.prevState.pos; }
static trajectory_t &following(Entity &cent) { return cent.nextState.lerp.pos; }
#endif
bitarray<MAX_FAKE_ENTITIES> cg_fakeEntitiesInuseBitArray[1];

static Entity pool[MAX_GENTITIES + MAX_FAKE_ENTITIES];
static Globals cg;
#ifdef T6_STORE_SP
static snapshot_sp_t snap, nextSnap;
#else
static snapshot_s snap, nextSnap;
#endif
static cLinkInfo_s link;
[[maybe_unused]] static bitarray<MAX_FAKE_ENTITIES> *retailBits;

struct Result
{
	vec3_t origin, axes[3], velocity;
	unsigned int calls;
	bool inUse;
};
static Result *out;
bool Com_IsDedicatedServer()
{
	out->calls = 10 * out->calls + 1;
	return false;
}
void Com_Error(errorParm_t, const char *, ...) { __builtin_trap(); }
#ifndef T6_STORE_SP
centity_t *CG_EntGetLinkToParent(LocalClientNum_t client, centity_t *cent)
{
	out->calls = 10 * out->calls + (client == LOCAL_CLIENT_0 && cent == pool + 23 ? 2 : 9);
	return cent->linkInfo ? &pool[cent->linkInfo->linkEnt] : nullptr;
}
#endif
void BG_EvaluateTrajectory(const trajectory_t *tr, int time, vec3_t &result)
{
	out->calls = 10 * out->calls + 3;
	for (int i = 0; i < 3; ++i)
		result[i] = tr->trBase[i] + tr->trDelta[i] * (time - tr->trTime);
}
void AnglesToAxis(const vec3_t &angles, vec3_t *const axis)
{
	out->calls = 10 * out->calls + 4;
	for (int i = 0; i < 3; ++i)
		for (int j = 0; j < 3; ++j)
			axis[i][j] = angles[(i + j) % 3] + i;
}

extern "C" MS bool dedicated_hook() { return Com_IsDedicatedServer(); }
#ifndef T6_STORE_SP
extern "C" MS centity_t *parent_hook(LocalClientNum_t client, centity_t *cent) { return CG_EntGetLinkToParent(client, cent); }
#endif
extern "C" MS void trajectory_hook(const trajectory_t *tr, int time, vec3_t &result) { BG_EvaluateTrajectory(tr, time, result); }
extern "C" MS void axis_hook(const vec3_t &angles, vec3_t *axis) { AnglesToAxis(angles, axis); }

extern "C" void setup(Entity **entities, cg_t **globals, bitarray<MAX_FAKE_ENTITIES> *bits)
{
#ifdef T6_STORE_SP
	*entities = cg_entitiesArray_sp[0] = pool;
#else
	*entities = cg_entitiesArray[0] = pool;
#endif
	*globals = cgArray = reinterpret_cast<cg_t *>(&cg);
	retailBits = bits;
	link.linkEnt = 67;
	snap.serverTime = 1700;
	nextSnap.serverTime = 1750;
	for (int index : {23, 67})
	{
		auto &cent = pool[index];
		auto &prev = previous(cent);
		auto &next = following(cent);
		prev.trTime = 1703;
		next.trTime = 1745;
		for (int i = 0; i < 3; ++i)
		{
			cent.poseOrigin[i] = index + 4.25f * i;
			cent.poseAngles[i] = -index * 0.5f + i;
			prev.trBase[i] = index * 1.25f + i;
			next.trBase[i] = -index + i * 2.5f;
			prev.trDelta[i] = -0.75f + i;
			next.trDelta[i] = 1.5f + i;
		}
	}
}

#ifndef T6_STORE_SP
extern "C" int in_use(bool (MS *retail)(SndEntHandle), int index, int packed, int marked)
{
	SndEntHandle ent{0x1F8F000u | static_cast<unsigned int>(index)};
	pool[index].packed_bits[1] = packed;
	auto &bits = cg_fakeEntitiesInuseBitArray[0];
	bits = {};
	if (index >= MAX_GENTITIES && marked)
		bits.setBit(index - MAX_GENTITIES);
	*retailBits = bits;
	Result a{}, b{};
	out = &a;
	a.inUse = retail(ent);
	out = &b;
	b.inUse = CG_SoundEntInUse(ent);
	return a.calls != b.calls || a.inUse != b.inUse;
}

#endif
extern "C" int orientation(void (MS *retail)(SndEntHandle, vec3_t *, vec3_t *, vec3_t *), int flags, int prev, int next)
{
	SndEntHandle ent{0x1F8F000u | 23};
	cg.snap = flags & 1 ? &snap : nullptr;
	cg.nextSnap = flags & 2 ? &nextSnap : nullptr;
	pool[23].linkInfo = flags & 4 ? &link : nullptr;
	pool[67].packed_bits[0] = flags & 16 ? 2 : 0;
	for (int index : {23, 67})
	{
		previous(pool[index]).trType = prev;
		following(pool[index]).trType = next;
	}
	Result a, b;
	std::memset(&a, 0x5A, sizeof(a));
	std::memset(&b, 0x5A, sizeof(b));
	a.calls = b.calls = 0;
	out = &a;
	retail(ent, &a.origin, a.axes, flags & 8 ? &a.velocity : nullptr);
	out = &b;
	CG_GetSoundEntityOrientation(ent, &b.origin, b.axes, flags & 8 ? &b.velocity : nullptr);
	return std::memcmp(&a, &b, sizeof(a));
}
