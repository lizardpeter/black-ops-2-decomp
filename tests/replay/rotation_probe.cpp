// Run the compiled axis conversions with the original's packed trigonometry, and its atan2f with the host's.
#include "universal/q_shared.h"
#include "gfx_d3d/r_model_skin_store.h"
#include <cmath>
#include <cstring>
#include <xmmintrin.h>

void AnglesToAxis(const vec3_t &angles, vec3_t *const axis);
void AxisToAngles(const vec3_t *const axis, vec3_t &angles);
void AxisToQuat(const vec3_t *const mat, vec4_t &out);

#define MS __attribute__((ms_abi))
static unsigned char *image;
static const unsigned *rvas;

extern "C" __m128 Store_SinCosPair(float yaw, float pitch)
{
	return ((__m128 (MS *)(float, float))(image + rvas[6]))(yaw, pitch);
}

extern "C" __m128 __libm_sse2_sincosf_(float angle)
{
	return ((__m128 (MS *)(float))(image + rvas[7]))(angle);
}

extern "C" MS float HostAtan(float y, float x)
{
	return atan2f(y, x);
}

extern "C" int RunRotation(unsigned char *base, const unsigned *addresses, unsigned seed)
{
	image = base;
	rvas = addresses;
	unsigned state = seed;
	auto sample = [&]() {
		state = state * 1664525u + 1013904223u;
		return (int)state / 2147483648.0f;
	};
	vec3_t angles, axis[3], ref[3];
	for (int j = 0; j < 3; ++j)
		angles[j] = seed < 64 ? 90.0f * ((seed >> (2 * j)) & 3) : 720.0f * sample();
	((void (MS *)(const vec3_t &, vec3_t *))(image + rvas[0]))(angles, ref);
	AnglesToAxis(angles, axis);
	if (memcmp(axis, ref, sizeof(axis)))
		return 1;

	// Exactly diagonal rotations exercise all four quaternion candidates. Also test non-orthogonal bases.
	if (seed < 4)
	{
		memset(axis, 0, sizeof(axis));
		for (unsigned j = 0; j < 3; ++j)
			axis[j][j] = seed == 0 || j == seed - 1 ? 1.0f : -1.0f;
	}
	else if (seed == 4)
		memset(axis, 0, sizeof(axis));
	else if (seed & 1)
		for (auto &row : axis)
			for (float &v : row.v)
				v = sample();
	vec3_t expected;
	((void (MS *)(const vec3_t *, vec3_t &))(image + rvas[1]))(axis, expected);
	AxisToAngles(axis, angles);
	if (memcmp(&angles, &expected, sizeof(angles)))
		return 2;
	vec4_t quat, original;
	((void (MS *)(const vec3_t *, vec4_t &))(image + rvas[2]))(axis, original);
	AxisToQuat(axis, quat);
	if (memcmp(&quat, &original, sizeof(quat)))
		return 3;

	StoreAnimTransform pose;
	for (float &v : pose.quat)
		v = sample();
	for (float &v : pose.translation)
		v = sample() * 4096.0f;
	pose.transWeight = seed % 4 == 0 ? 2.0f : seed % 4 == 1 ? 0.0f : sample() * 8.0f;
	StoreSkinMatrix forward, inverse, result, want;
	using Convert = void (MS *)(const StoreAnimTransform *, StoreSkinMatrix *);
	((Convert)(image + rvas[3]))(&pose, &want);
	Store_QuatToSkinMatrix(&pose, &forward);
	if (memcmp(&forward, &want, sizeof(want)))
		return 4;
	((Convert)(image + rvas[4]))(&pose, &want);
	Store_QuatToInverseSkinMatrix(&pose, &inverse);
	if (memcmp(&inverse, &want, sizeof(want)))
		return 5;
	memset(&want, 0xA5, sizeof(want));
	result = want;
	using Compose = void (MS *)(const StoreSkinMatrix *, const StoreSkinMatrix *, StoreSkinMatrix *);
	((Compose)(image + rvas[5]))(&inverse, &forward, &want);
	Store_ComposeSkinMatrix(&inverse, &forward, &result);
	return memcmp(&result, &want, sizeof(want)) ? 6 : 0;
}
