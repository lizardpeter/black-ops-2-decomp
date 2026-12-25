// universal/com_math.cpp (CoDMPServer_PC: com_math.obj)
#include "universal/com_math.h"

#include "universal/q_shared.h"

#include <math.h>

// 00761340
signed char ClampChar(int i)
{
	if (i < -128)
		return -128;
	if (i > 127)
		return 127;
	return i;
}

// 00761360
short ClampShort(int i)
{
	if (i < -32768)
		return -32768;
	if (i > 32767)
		return 32767;
	return i;
}

#ifdef T6_STORE
// com_math.cpp (inlined in the Store build; the server's, 00764390, folded with AngleSubtract, is x87 and stays the
// exe's): the difference between two angles in degrees, wrapped to [-180, 180). The Store's copy (CL_CreateCmd
// 140194E20) works in floats, with floorf inlined.
float AngleDelta(float a1, float a2)
{
	float d = (a1 - a2) * (1.0f / 360.0f);
	return (d - floorf(d + 0.5f)) * 360.0f;
}

// 0041D770  universal/com_math.h (1400BF610): makes v a unit vector (a null one stays) and returns its length
float Vec3Normalize(vec3_t &v)
{
	float length = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
	float scale = 1.0f / (length > -0.0f ? length : 1.0f);
	v.x *= scale;
	v.y *= scale;
	v.z *= scale;
	return length;
}

// AngleNormalize180 (com_math.h, inlined): an angle wrapped to [-180, 180)
static float AngleNormalize180(float angle)
{
	return AngleDelta(angle, 0.0f);
}

// 00760F90  universal/com_math.cpp:574 (140460B20): cur turned towards tgt the short way, by the difference * rate *
// deltaTime; tgt itself when that is no nearer or almost nothing is left
float DiffTrackAngle(float tgt, float cur, float rate, float deltaTime)
{
	while (tgt - cur > 180.0f)
		tgt -= 360.0f;
	while (tgt - cur < -180.0f)
		tgt += 360.0f;
	float difference = tgt - cur;
	float step = difference * rate * deltaTime;
	if (fabsf(difference) > 0.001f && fabsf(step) <= fabsf(difference))
		tgt = step + cur;
	return AngleNormalize180(tgt);
}

// 007617B0  universal/com_math.cpp:1036 (140461020): the pitch and yaw of a direction, 0 to 360
void vectoangles(const vec3_t &vec, vec3_t &angles)
{
	float yaw;
	float pitch;
	if (vec.y == 0.0f && vec.x == 0.0f)
	{
		yaw = 0.0f;
		pitch = -vec.z < 0.0f ? 270.0f : 90.0f;
	}
	else
	{
		yaw = atan2f(vec.y, vec.x) * 57.295776f;
		yaw += yaw < 0.0f ? 360.0f : 0.0f;
		pitch = atan2f(vec.z, sqrtf(vec.x * vec.x + vec.y * vec.y)) * -57.295776f;
		pitch += pitch < 0.0f ? 360.0f : 0.0f;
	}
	angles.x = pitch;
	angles.y = yaw;
	angles.z = 0.0f;
}

// 00764070  universal/com_math.cpp (140462BB0)
void AnglesSubtract(const vec3_t &v1, const vec3_t &v2, vec3_t &v3)
{
	v3.x = AngleDelta(v1.x, v2.x);
	v3.y = AngleDelta(v1.y, v2.y);
	v3.z = AngleDelta(v1.z, v2.z);
}

// 007642F0  universal/com_math.cpp (140462CC0): an angle wrapped to [0, 360)
float AngleNormalize360(float angle)
{
	float scaled = angle * (1.0f / 360.0f);
	float result = (scaled - floorf(scaled)) * 360.0f;
	return result - 360.0f >= 0.0f ? result - 360.0f : result;
}
#endif
