// Swept bounds for PM_trace. Store MP 140541020, ZM 1405421A0, SP 1400AA680.
#define T6_SOURCE "physics/phys_main.cpp"
#ifdef T6_STORE
#include "bgame/bg_collision_store.h"
#include <immintrin.h>

namespace {
inline __m128 Point(const vec3_t &point)
{
	const __m128 xy = _mm_castsi128_ps(_mm_loadl_epi64(reinterpret_cast<const __m128i *>(point.v)));
	return _mm_movelh_ps(xy, _mm_load_ss(&point.z));
}
} // namespace

template <>
void colgeom_visitor_inlined_t<300>::update(const vec3_t &start, const vec3_t &end, const vec3_t &mins,
                                            const vec3_t &maxs, int mask)
{
	const __m128 upper = Point(maxs);
	const __m128 center = _mm_mul_ps(_mm_add_ps(upper, Point(mins)), _mm_set1_ps(0.5f));
	const __m128 half = _mm_sub_ps(upper, center);
	const __m128 from = _mm_add_ps(center, Point(start));
	const __m128 to = _mm_add_ps(center, Point(end));
	// MINPS/MAXPS select their second operand on ties and unordered inputs.
	// The Store keeps the start in both cases and rounds the margin separately.
	const __m128 low = _mm_sub_ps(_mm_sub_ps(_mm_min_ps(to, from), half), _mm_set1_ps(1.0f));
	const __m128 high = _mm_add_ps(_mm_add_ps(_mm_max_ps(to, from), half), _mm_set1_ps(1.0f));
	vec3_t mn, mx;
	__builtin_memcpy(&mn, &low, sizeof(mn));
	__builtin_memcpy(&mx, &high, sizeof(mx));
	const vec3_t expand = {{70.0f, 70.0f, 20.0f}};
	update(mn, mx, mask, expand);
}
#endif
