// Player-to-entity events and trajectories, view origin and linked roll.
#include "bgame/bg_vehicle_store.h"
#include "bgame/bg_weapons_view_store.h"
#include "game_mp/g_local_mp.h"
#include "universal/dvar.h"
#include <cmath>
#include <cstring>
#include <xmmintrin.h>

#define MS __attribute__((ms_abi))
const dvar_t *bg_viewBobAmplitudeSwimming, *bg_viewBobAmplitudeDtp, *bg_viewBobAmplitudeProne;
const dvar_t *bg_viewBobAmplitudeDucked, *bg_viewBobAmplitudeDuckedAds, *bg_viewBobAmplitudeSprinting;
const dvar_t *bg_viewBobAmplitudeStanding, *bg_viewBobAmplitudeStandingAds, *bg_bobMax, *player_view_pitch_up;
extern const int serverOnlyEvents[] = {40, 23, 22, 29, -1};
extern const int singleClientEvents[] = {8, 9, 10, 234, 49, 16, 17, 49, 55, 67, 68, -1};
pmoveHandler_t pmoveHandlers[2] = {};

void BG_PlayerToEntityProcessEvents_Internal(entityState_s *, unsigned char, short *, short *, int *, unsigned *);
void BG_PlayerToEntitySetTrajectory(playerState_s *, entityState_s *, int);
void BG_GetPlayerViewOrigin(const playerState_s *, vec3_t &, int);
void BG_ApplyLinkAngles(const vec3_t &, vec3_t &);

static unsigned char *image;
static const unsigned *rva;
static int seen[2][512], count[2], side;

static void Record(int client, int event)
{
	seen[side][count[side]++] = client;
	seen[side][count[side]++] = event;
}
extern "C" void MS PlayerEvent(int client, int event) { Record(client, event); }
extern "C" float MS HostAtan(float y, float x) { return atan2f(y, x); }
extern "C" float MS HostSin(float a) { return sinf(a); }
extern "C" __m128 Store_SinCosPair(float yaw, float pitch)
{
	return reinterpret_cast<__m128 (MS *)(float, float)>(image + rva[6])(yaw, pitch);
}
extern "C" __m128 __libm_sse2_sincosf_(float angle)
{
	return reinterpret_cast<__m128 (MS *)(float)>(image + rva[7])(angle);
}
void AddLeanToPosition(vec3_t &origin, float yaw, float lean)
{
	reinterpret_cast<void (MS *)(vec3_t &, float, float)>(image + rva[10])(origin, yaw, lean);
}

extern "C" int CheckView(unsigned char *base, const unsigned *addresses, unsigned seed)
{
	image = base;
	rva = addresses;
	unsigned state = seed;
	auto next = [&]() { state = state * 1664525u + 1013904223u; return state >> 8; };
	auto value = [&]() { return float(int(next() % 10001) - 5000) * 0.125f; };
	const dvar_t **globals[] = {&bg_viewBobAmplitudeSwimming, &bg_viewBobAmplitudeDtp, &bg_viewBobAmplitudeProne,
	                           &bg_viewBobAmplitudeDucked, &bg_viewBobAmplitudeDuckedAds, &bg_viewBobAmplitudeSprinting,
	                           &bg_viewBobAmplitudeStanding, &bg_viewBobAmplitudeStandingAds, &bg_bobMax,
	                           &player_view_pitch_up};
	dvar_t settings[10] = {};
	for (int i = 0; i < 10; ++i)
	{
		auto &v = settings[i];
		v.type = i < 8 ? DVAR_TYPE_FLOAT_2 : DVAR_TYPE_FLOAT;
		v.current.vector[0] = i == 9 ? next() % 11 + 80.0f : i == 8 ? next() % 32 : value() * 0.0001f;
		v.current.vector[1] = value() * 0.0001f;
		*globals[i] = next() % 10 ? &v : nullptr;
		*reinterpret_cast<const dvar_t **>(image + rva[12 + i]) = *globals[i];
	}

	playerState_s ps = {};
	ps.waterlevel = next() % 6;
	ps.pm_flags = next();
	ps.fWeaponPosFrac = float(next() % 11) * 0.1f;
	const int heights[] = {11, 40, 60};
	ps.viewHeightTarget = heights[next() % 3];
	ps.jumpTime = next() % 1000;
	ps.viewHeightCurrent = next() % 80;
	ps.leanf = value() * 0.001f;
	ps.bobCycle = next();
	ps.eFlags = next();
	ps.movementDir = next();
	ps.vehicleState.entity = next() % 4 ? 1023 : 1;
	for (int i = 0; i < 3; ++i)
	{
		ps.velocity[i] = value();
		ps.origin[i] = value();
		ps.viewangles[i] = value();
	}
	using Bob = float (MS *)(const playerState_s *, float, float);
	const float cycle = value(), speed = value();
	float a = reinterpret_cast<Bob>(image + rva[0])(&ps, cycle, speed);
	float b = BG_CalculateViewMovement_VerticalBobFactor(&ps, cycle, speed);
	if (memcmp(&a, &b, sizeof(a)))
		return 1;
	a = reinterpret_cast<Bob>(image + rva[1])(&ps, cycle, speed);
	b = BG_CalculateViewMovement_HorizontalBobFactor(&ps, cycle, speed);
	if (memcmp(&a, &b, sizeof(a)))
		return 2;
	using View = void (MS *)(const playerState_s *, vec3_t &, int);
	vec3_t original, copy;
	const int time = next() % 2000;
	reinterpret_cast<View>(image + rva[2])(&ps, original, time);
	BG_GetPlayerViewOrigin(&ps, copy, time);
	if (memcmp(&original, &copy, sizeof(copy)))
		return 3;
	using Link = void (MS *)(const vec3_t &, vec3_t &);
	original = copy = ps.viewangles;
	reinterpret_cast<Link>(image + rva[3])(ps.velocity, original);
	BG_ApplyLinkAngles(ps.velocity, copy);
	if (memcmp(&original, &copy, sizeof(copy)))
		return 4;

	entityState_s left, right;
	memset(&left, 0xA5, sizeof(left));
	left.lerp.apos.trBase = ps.velocity;
	left.number = next();
	left.eventSequence = next() & 255;
	right = left;
	const int snap = next() & 1;
	using Trajectory = void (MS *)(playerState_s *, entityState_s *, int);
	reinterpret_cast<Trajectory>(image + rva[4])(&ps, &left, snap);
	BG_PlayerToEntitySetTrajectory(&ps, &right, snap);
	if (memcmp(&left, &right, sizeof(left)))
		return 5;
	const unsigned char handler = next() & 1;
	const bool callback = next() & 1;
	pmoveHandlers[handler].playerEvent = callback ? Record : nullptr;
	*reinterpret_cast<decltype(&PlayerEvent) *>(image + rva[11] + handler * 0x48 + 8) = callback ? PlayerEvent : nullptr;
	int events[4];
	unsigned parms[4];
	for (int i = 0; i < 4; ++i)
	{
		events[i] = next() % 5 ? next() % 256 : 0;
		parms[i] = next();
	}
	short sequence = next() & 255, previous = (sequence - (next() % 15)) & 255, other = previous;
	count[0] = count[1] = 0;
	using Events = void (MS *)(entityState_s *, unsigned char, short *, short *, int *, unsigned *);
	side = 0;
	reinterpret_cast<Events>(image + rva[5])(&left, handler, &sequence, &previous, events, parms);
	side = 1;
	BG_PlayerToEntityProcessEvents_Internal(&right, handler, &sequence, &other, events, parms);
	if (memcmp(&left, &right, sizeof(left)) || previous != other || count[0] != count[1] ||
	    memcmp(seen[0], seen[1], count[0] * sizeof(int)))
		return 6;
	return 0;
}
