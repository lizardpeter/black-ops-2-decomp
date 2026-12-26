// Store MP 1404633E0 / 1404622D0, ZM 1404640D0 / 140462FC0,
// Campaign 1403F2C00 / 1403F1AF0.
#define T6_SOURCE "universal/com_math.cpp"
#ifdef T6_STORE
#include "universal/q_shared.h"
#include <immintrin.h>
#include <math.h>

namespace {
// Keep the Store's two pairs of rounded products. Slerp adds y before x.
template<bool yFirst>
inline __m128 DotPairs(__m128 a, __m128 b)
{
	const __m128 products = _mm_mul_ps(b, a);
	const __m128 pairs = _mm_add_ps(products, _mm_shuffle_ps(products, products, 0xb1));
	const __m128 xy = yFirst ? _mm_shuffle_ps(pairs, pairs, 0x55) : pairs;
	return _mm_add_ss(xy, _mm_movehl_ps(pairs, pairs));
}
} // namespace

void QuatLerp(const vec4_t &qa, const vec4_t &qb, float frac, vec4_t &out)
{
	__m128 a = _mm_loadu_ps(qa.v);
	const __m128 b = _mm_loadu_ps(qb.v);
	const __m128 dot = DotPairs<false>(a, b);
	const __m128 negative = _mm_cmpnle_ss(_mm_setzero_ps(), dot);
	const __m128 mask = _mm_shuffle_ps(negative, negative, 0);
	const __m128 end = _mm_xor_ps(b, _mm_and_ps(mask, _mm_set1_ps(-0.0f)));
	// B0497. The original writes -qb to out before reading qa again.
	if (&qa == &out)
		a = _mm_or_ps(_mm_and_ps(mask, end), _mm_andnot_ps(mask, a));
	const __m128 delta = _mm_mul_ps(_mm_sub_ps(end, a), _mm_set1_ps(frac));
	_mm_storeu_ps(out.v, _mm_add_ps(delta, a));
}

void QuatSlerp(const vec4_t &from, const vec4_t &to, float frac, vec4_t &result)
{
	const __m128 a = _mm_loadu_ps(from.v), b = _mm_loadu_ps(to.v);
	const float dot = _mm_cvtss_f32(DotPairs<true>(a, b));
	const float cosine = fabsf(dot);
	float scaleFrom = 1.0f - frac;
	// B0508. Keep the cutoff, scalar trig calls and lack of normalization.
	if (cosine <= 0.95f)
	{
		const float angle = acosf(cosine);
		const float invSin = 1.0f / sinf(angle);
		scaleFrom = sinf(scaleFrom * angle) * invSin;
		frac = sinf(angle * frac) * invSin;
	}
	const __m128 start = _mm_mul_ps(a, _mm_set1_ps(scaleFrom));
	const __m128 end = _mm_mul_ps(b, _mm_set1_ps(frac));
	_mm_storeu_ps(result.v, dot < 0.0f ? _mm_sub_ps(start, end) : _mm_add_ps(start, end));
}
#endif
