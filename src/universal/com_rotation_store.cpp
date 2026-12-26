// Store axis conversions from com_math.cpp and com_math_anglevectors.cpp.
#define T6_SOURCE "universal/com_math.cpp"
#ifdef T6_STORE
#include "universal/q_shared.h"
#include <math.h>
#include <xmmintrin.h>

void vectoangles(const vec3_t &vec, vec3_t &angles);
extern "C" __m128 __libm_sse2_sincosf_(float angle);
extern "C" __m128 Store_SinCosPair(float yaw, float pitch);  // name made up, CRT's packed sine of four angles

// 007684D0 (140464D00): the CRT returns sin(yaw), cos(yaw), sin(pitch), cos(pitch) together.
void AnglesToAxis(const vec3_t &angles, vec3_t *const axis)
{
	const float radians = 0.017453292f;
	float pair[4], roll[4];
	_mm_storeu_ps(pair, Store_SinCosPair(angles.y * radians, angles.x * radians));
	const float sy = pair[0], cy = pair[1], sp = pair[2], cp = pair[3];
	axis[0].x = cp * cy;
	axis[0].y = cp * sy;
	axis[0].z = -sp;
	_mm_storeu_ps(roll, __libm_sse2_sincosf_(angles.z * radians));
	const float sr = roll[0], cr = roll[1];
	axis[1].x = sr * sp * cy - cr * sy;
	axis[1].y = sr * sp * sy + cr * cy;
	axis[1].z = sr * cp;
	axis[2].x = cr * sp * cy + sr * sy;
	axis[2].y = cr * sp * sy - sr * cy;
	axis[2].z = cr * cp;
}

// 00764A20 (140462D70): undo yaw and pitch on the left vector to recover roll.
void AxisToAngles(const vec3_t *const axis, vec3_t &angles)
{
	vectoangles(axis[0], angles);
	float pair[4];
	_mm_storeu_ps(pair, Store_SinCosPair(angles.y * -0.017453292f, angles.x * -0.017453292f));
	const vec3_t &left = axis[1];
	const float x = pair[1] * left.x - pair[0] * left.y;
	const float y = pair[1] * left.y + pair[0] * left.x;
	const float horizontal = left.z * pair[2] + x * pair[3];
	const float vertical = left.z * pair[3] - x * pair[2];
	if (!(y < 0.0f || y > 0.0f) && !(horizontal < 0.0f || horizontal > 0.0f))
	{
		angles.z = vertical > 0.0f ? 90.0f : -90.0f;
		return;
	}
	const float roll = atan2f(vertical, sqrtf(horizontal * horizontal + y * y)) * -57.295776f;
	angles.z = y >= 0.0f ? -roll : (roll >= 0.0f ? roll - 180.0f : roll + 180.0f);
}

// 00765CA0 (140463190): use the first candidate with squared length at least one, in W, Z, X, Y order.
// Each pair of squares is summed separately before normalization.
void AxisToQuat(const vec3_t *const mat, vec4_t &out)
{
	const vec3_t &a = mat[0], &b = mat[1], &c = mat[2];
	float x = b.z - c.y, y = c.x - a.z, z = a.y - b.x, w = (a.x + b.y) + (c.z + 1.0f);
	float lengthSq = (w * w + z * z) + (x * x + y * y);
	if (!(lengthSq >= 1.0f))
	{
		const float dx = x, dy = y;
		w = z;
		x = a.z + c.x;
		y = c.y + b.z;
		z = c.z - b.y - a.x + 1.0f;
		lengthSq = (z * z + w * w) + (x * x + y * y);
		if (!(lengthSq >= 1.0f))
		{
			const float yz = y;
			w = dx;
			z = x;
			x = a.x - b.y - c.z + 1.0f;
			y = b.x + a.y;
			lengthSq = (x * x + y * y) + (w * w + z * z);
			if (!(lengthSq >= 1.0f))
			{
				w = dy;
				x = y;
				y = b.y - a.x - c.z + 1.0f;
				z = yz;
				lengthSq = (y * y + x * x) + (z * z + w * w);
			}
		}
	}
	const float scale = 1.0f / sqrtf(lengthSq);
	out.x = x * scale;
	out.y = y * scale;
	out.z = z * scale;
	out.w = w * scale;
}
#endif
