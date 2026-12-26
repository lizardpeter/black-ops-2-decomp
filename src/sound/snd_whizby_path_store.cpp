// sound/snd_public_async.cpp, Store. Clip a bullet segment to the listener's sphere.
#ifdef T6_STORE
#include "sound/snd_whizby_store.h"
#include <math.h>

static float SegmentFraction(float t)
{
	if (t >= 1.0f)
		return 1.0f;
	return t > 0.0f ? t : 0.0f;
}

// 008C2210:1530 / 14056D1D0 / 14056E530 / 1404F7440
bool SND_WhizbyPath(const vec3_t &p1, const vec3_t &p2, const vec3_t &p3, float r, vec3_t &start, vec3_t &end)
{
	const float x = p1.x - p2.x, y = p1.y - p2.y, z = p1.z - p2.z;
	const float a = y * y + x * x + z * z;
	const float bx = (p1.x - p3.x) * (p2.x - p1.x);
	const float by = (p1.y - p3.y) * (p2.y - p1.y);
	const float bz = (p1.z - p3.z) * (p2.z - p1.z);
	// Preserve the two partial sums. Rewriting b as twice a dot product can change the rounded intersections.
	const float b = (by + bx + by) + (bz + bz + bx);
	const float centerSq = p3.z * p3.z + p3.y * p3.y + p3.x * p3.x;
	const float sourceSq = p1.z * p1.z + p1.y * p1.y + p1.x * p1.x;
	const float twiceDot = (p3.y + p3.y) * p1.y + (p3.x + p3.x) * p1.x + (p3.z + p3.z) * p1.z;
	const float c = centerSq + sourceSq - twiceDot - r * r;
	const float discriminant = b * b - c * a * 4.0f;
	if (!(discriminant > 0.0f))
		return false;
	const float root = sqrtf(discriminant);
	const float scale = 0.5f / a;
	const float first = SegmentFraction((-b - root) * scale);
	const float second = SegmentFraction((root - b) * scale);
	if (first == second)
		return false;
	const float enter = first < second ? first : second;
	const float leave = first < second ? second : first;
	for (int i = 0; i < 3; ++i)
		start[i] = (p2[i] - p1[i]) * enter + p1[i];
	for (int i = 0; i < 3; ++i)
		end[i] = (p2[i] - p1[i]) * leave + p1[i];
	return true;
}
#endif
