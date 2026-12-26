// Store cone visibility. Preserve the comparison direction and rounding at each separating plane.
#define T6_SOURCE "universal/com_math.cpp"
#ifdef T6_STORE
#include "universal/q_shared.h"
#include <immintrin.h>
#include <math.h>

namespace {

inline __m128 LoadPoint(const vec3_t &p)
{
	// The next float may belong to another allocation.
	return _mm_setr_ps(p.x, p.y, p.z, 0.0f);
}

inline __m128 AbsXYZ(__m128 v)
{
	return _mm_andnot_ps(_mm_set1_ps(-0.0f), v);
}

inline float DotXYZ(__m128 a, __m128 b)
{
	const __m128 p = _mm_mul_ps(a, b);
	const __m128 xy = _mm_add_ss(p, _mm_shuffle_ps(p, p, 0x55));
	return _mm_cvtss_f32(_mm_add_ss(xy, _mm_movehl_ps(p, p)));
}

inline float Root(float x)
{
	return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(x)));
}

inline __m128 Radial(__m128 delta, __m128 dir, float along)
{
	return _mm_add_ps(_mm_mul_ps(dir, _mm_set1_ps(-along)), delta);
}

inline bool OutsideCone(__m128 delta, __m128 dir, float cosine, __m128 extent)
{
	// The Store chooses +extent for either sign of zero and -extent for unordered directions.
	const __m128 flip = _mm_andnot_ps(_mm_cmpge_ps(dir, _mm_setzero_ps()), _mm_set1_ps(-0.0f));
	const __m128 corner = _mm_sub_ps(delta, _mm_xor_ps(extent, flip));
	const float along = DotXYZ(corner, dir);
	if (along >= 0.0f)
		return true;
	const __m128 radial = Radial(corner, dir, along);
	const float radialSq = DotXYZ(radial, radial);
	const float cosSq = cosine * cosine, sinSq = 1.0f - cosSq;
	if (!(cosSq * radialSq > along * along * sinSq))
		return false;

	const float scale = cosine / Root(sinSq * radialSq);
	const __m128 normal = _mm_add_ps(_mm_mul_ps(_mm_set1_ps(scale), radial), dir);
	const __m128 support = AbsXYZ(_mm_mul_ps(normal, extent));
	// Do not sum support first. Touching boxes depend on the three rounded subtractions.
	const __m128 dx = _mm_sub_ss(_mm_set_ss(DotXYZ(normal, delta)), support);
	const __m128 dy = _mm_sub_ss(dx, _mm_shuffle_ps(support, support, 0x55));
	return _mm_cvtss_f32(_mm_sub_ss(dy, _mm_movehl_ps(support, support))) >= 0.0f;
}

} // namespace

bool CullBoxFromCone(const vec3_t &origin, const vec3_t &direction, float cosine,
                     const vec3_t &center, const vec3_t &halfSize)
{
	return OutsideCone(_mm_sub_ps(LoadPoint(center), LoadPoint(origin)), LoadPoint(direction), cosine, LoadPoint(halfSize));
}

bool CullBoxFromConicSectionOfSphere(const vec3_t &origin, const vec3_t &direction, float cosine, float radius,
                                    const vec3_t &center, const vec3_t &halfSize)
{
	const __m128 delta = _mm_sub_ps(LoadPoint(center), LoadPoint(origin));
	const __m128 extent = LoadPoint(halfSize);
	const __m128 gap = _mm_max_ps(_mm_sub_ps(AbsXYZ(delta), extent), _mm_setzero_ps());
	float influence = radius;
	if (cosine > 1.0e-6)
	{
#ifdef __AVX2__
		influence = _mm_cvtss_f32(_mm_ceil_ss(_mm_setzero_ps(), _mm_set_ss(radius / cosine)));
#else
		influence = -floorf(-(radius / cosine));
#endif
	}
	if (DotXYZ(gap, gap) > influence * influence)
		return true;
	return OutsideCone(delta, LoadPoint(direction), cosine, extent);
}

bool CullSphereFromCone(const vec3_t &origin, const vec3_t &direction, float cosine,
                        const vec3_t &center, float radius)
{
	const __m128 delta = _mm_sub_ps(LoadPoint(center), LoadPoint(origin));
	const __m128 dir = LoadPoint(direction);
	const float along = DotXYZ(dir, delta);
	if (along >= radius)
		return true;
	const __m128 radial = Radial(delta, dir, along);
	const float cosSq = cosine * cosine;
	const float separation = Root(1.0f - cosSq) * along - radius;
	return DotXYZ(radial, radial) * cosSq >= separation * separation;
}
#endif
