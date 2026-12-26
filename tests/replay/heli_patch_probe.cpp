// Compare helicopter patch traces, free camera fallback positions and player-controlled missile turns.
#include "bgame/bg_collision_store.h"
#include "demo/demo.h"
#include <cmath>
#include <cstring>
#include <xmmintrin.h>

#define MS __attribute__((ms_abi))
heli_height_lock_patches_t heli_height_lock_patches[32];
int num_heli_height_lock_patches;
const vec3_t vec3_origin = {};
bool CM_GetHeliHeight(const vec3_t &pt, float checkdist, float *result, bool checkDisabledPatches);
void BG_ClipCameraToHeliPatch(vec3_t &origin, vec3_t &oldpos, vec3_t &velocity, vec3_t *breachPos);
void BG_UpdateClientControlledMissile(vec3_t &angles, const usercmd_s *cmd, int msec);

static unsigned char *image;
static const unsigned *rva;

extern "C" __m128 Store_SinCosPair(float yaw, float pitch)
{
	return reinterpret_cast<__m128 (MS *)(float, float)>(image + rva[6])(yaw, pitch);
}

extern "C" __m128 __libm_sse2_sincosf_(float angle)
{
	return reinterpret_cast<__m128 (MS *)(float)>(image + rva[7])(angle);
}

extern "C" float MS HostAtan(float y, float x) { return atan2f(y, x); }

struct TraceCall
{
	vec3_t start, end, origin;
	int model;
};

static TraceCall calls[2][160];
static int side, count[2];
static bool badTrace;

void CM_TransformedBoxTrace(trace_t *trace, const vec3_t &start, const vec3_t &end, const vec3_t &mins,
                            const vec3_t &maxs, unsigned __int64 model, int mask, const vec3_t &origin,
                            const vec3_t &angles)
{
	if (trace->fraction != 1.0f || trace->boneIndex != 0xFE || mask != -1 ||
	    memcmp(&mins, &vec3_origin, sizeof(mins)) || memcmp(&maxs, &vec3_origin, sizeof(maxs)) ||
	    memcmp(&angles, &vec3_origin, sizeof(angles)) || count[side] >= 160)
	{
		badTrace = true;
		return;
	}
	calls[side][count[side]++] = {start, end, origin, (int)model};
	// Rectangular horizontal patches of differing size and height. Holes exercise both axis
	// slides and the old-position and breach-position paths.
	if (fabsf(start.x - origin.x) <= 16 + model % 27 && fabsf(start.y - origin.y) <= 16 + model % 31 &&
	    origin.z <= start.z && origin.z >= end.z && start.z != end.z)
		trace->fraction = (origin.z - start.z) / (end.z - start.z);
}

extern "C" void MS TraceHook(trace_t *trace, const vec3_t &start, const vec3_t &end, const vec3_t &mins,
                             const vec3_t &maxs, unsigned __int64 model, int mask, const vec3_t &origin,
                             const vec3_t &angles)
{
	CM_TransformedBoxTrace(trace, start, end, mins, maxs, model, mask, origin, angles);
}

static bool sameCalls()
{
	bool equal = !badTrace && count[0] == count[1] && !memcmp(calls[0], calls[1], count[0] * sizeof(TraceCall));
	count[0] = count[1] = 0;
	return equal;
}

extern "C" int CheckPatch(unsigned char *base, const unsigned *addresses, unsigned seed)
{
	image = base;
	rva = addresses;
	unsigned state = seed;
	auto next = [&]() { state = state * 1664525u + 1013904223u; return state >> 8; };
	auto point = [&]() {
		return vec3_t{{float(int(next() % 161) - 80), float(int(next() % 161) - 80), float(int(next() % 401) - 200)}};
	};
	num_heli_height_lock_patches = next() % 33;
	for (int i = 0; i < num_heli_height_lock_patches; ++i)
	{
		auto &patch = heli_height_lock_patches[i];
		patch.enabled = next() % 2;
		patch.brushmodel = next();
		patch.origin = point();
	}
	*reinterpret_cast<int *>(image + rva[4]) = num_heli_height_lock_patches;
	memcpy(image + rva[5], heli_height_lock_patches, sizeof(heli_height_lock_patches));
	using Height = bool (MS *)(const vec3_t &, float, float *, bool);
	vec3_t origin = point(), old = point(), velocity = point(), breach = point();
	const float dist = next() % 600;
	const bool disabled = next() & 1;
	float a = -5000.0f, b = a;
	side = 0;
	const bool expected = reinterpret_cast<Height>(image + rva[0])(origin, dist, &a, disabled);
	side = 1;
	if (CM_GetHeliHeight(origin, dist, &b, disabled) != expected || a != b || !sameCalls())
		return 1;

	using Clip = void (MS *)(vec3_t &, vec3_t &, vec3_t &, vec3_t *);
	vec3_t pos = origin, vel = velocity;
	vec3_t *fallback = next() & 1 ? &breach : nullptr;
	side = 0;
	reinterpret_cast<Clip>(image + rva[1])(origin, old, velocity, fallback);
	side = 1;
	BG_ClipCameraToHeliPatch(pos, old, vel, fallback);
	if (memcmp(&origin, &pos, sizeof(pos)) || memcmp(&velocity, &vel, sizeof(vel)) || !sameCalls())
		return 2;

	using Missile = void (MS *)(vec3_t &, const usercmd_s *, int);
	vec3_t angles = point();
	if (seed < 64)
		for (int j = 0; j < 3; ++j)
			angles[j] = 90.0f * ((seed >> (2 * j)) & 3);
	vec3_t copy = angles;
	usercmd_s cmd = {};
	cmd.pitchmove = next();
	cmd.yawmove = next();
	cmd.lastInput = next() & 1;
	const int msec = next() % 300;
	reinterpret_cast<Missile>(image + rva[2])(angles, &cmd, msec);
	BG_UpdateClientControlledMissile(copy, &cmd, msec);
	return memcmp(&copy, &angles, sizeof(angles)) ? 3 : 0;
}
