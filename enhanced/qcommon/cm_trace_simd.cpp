// Enhanced Store brush sweep. MP 140386BA0, Zombies 140386F70. Only the fields used here are mapped.
#define T6_SOURCE "qcommon/cm_trace.cpp"
#ifdef T6_STORE
#include "../simd_planes.h"
#include <stddef.h>

struct SweepPlane { float normal[3], dist; };
struct SweepSide { const SweepPlane *plane; unsigned cflags, sflags; };
struct SweepBrush
{
	float mins[3];
	unsigned contents;
	float maxs[3];
	unsigned numsides;
	const SweepSide *sides;
	unsigned axialCflags[6], axialSflags[6];
};
struct SweepWork
{
	unsigned char unknown[112];
	float size[4], start[4], end[4], invDelta[4], unused[4];
	float radius, offset;
};
struct SweepResult
{
	float normal[3], unused, fraction;
	unsigned surfaceFlags, contents;
	unsigned char other[14], allsolid, startsolid, walkable;
};
static_assert(sizeof(SweepSide) == 16 && offsetof(SweepSide, sflags) == 12, "brush side");
static_assert(offsetof(SweepBrush, numsides) == 28 && offsetof(SweepBrush, sides) == 32 &&
              offsetof(SweepBrush, axialCflags) == 40 && offsetof(SweepBrush, axialSflags) == 64, "brush");
static_assert(offsetof(SweepWork, size) == 112 && offsetof(SweepWork, start) == 128 &&
              offsetof(SweepWork, end) == 144 && offsetof(SweepWork, invDelta) == 160 &&
              offsetof(SweepWork, radius) == 192 && offsetof(SweepWork, offset) == 196, "trace inputs");
static_assert(offsetof(SweepResult, fraction) == 16 && offsetof(SweepResult, contents) == 24 &&
              offsetof(SweepResult, allsolid) == 42 && offsetof(SweepResult, walkable) == 44, "trace outputs");

namespace {
constexpr float epsilon = 0.125f;

inline __m128 Bounds(const void *p)
{
	__m128 v;
	__builtin_memcpy(&v, p, 16);
	return _mm_and_ps(v, _mm_castsi128_ps(_mm_set_epi32(0, -1, -1, -1)));
}

struct Interval
{
	float enter, leave;
	bool inside;
	int face;
	const SweepSide *side;
};

// The three axes can be tested together. Resolve the crossing faces in Store order to keep ties,
// the incoming fraction limit, and the choice of normal when a sweep starts within epsilon.
template<bool upper>
inline bool ClipAxes(const SweepWork &w, const SweepBrush &brush, Interval &hit)
{
	const __m128 bound = Bounds(upper ? static_cast<const void *>(&brush.maxs) : static_cast<const void *>(&brush));
	const __m128 sign = _mm_set1_ps(upper ? 0.0f : -0.0f);
	const __m128 extent = Bounds(w.size);
	const __m128 a = _mm_sub_ps(_mm_xor_ps(_mm_sub_ps(Bounds(w.start), bound), sign), extent);
	const __m128 b = _mm_sub_ps(_mm_xor_ps(_mm_sub_ps(Bounds(w.end), bound), sign), extent);
	const __m128 entering = _mm_cmpgt_ps(a, _mm_setzero_ps());
	const __m128 outside = _mm_cmpgt_ps(b, _mm_setzero_ps());
	const __m128 bias = _mm_set1_ps(epsilon);
	if (_mm_movemask_ps(_mm_and_ps(entering, _mm_cmpge_ps(b, _mm_min_ps(a, bias)))))
		return false;
	unsigned in = _mm_movemask_ps(entering), out = _mm_movemask_ps(outside);
	unsigned mask = in | out;
	if (!mask)
		return true;
	if (out)
		hit.inside = false;
	const __m128 delta = _mm_sub_ps(a, _mm_and_ps(entering, bias));
	alignas(16) float times[4];
	_mm_store_ps(times, _mm_xor_ps(_mm_mul_ps(delta, Bounds(w.invDelta)), sign));
	while (mask)
	{
		const unsigned i = __builtin_ctz(mask);
		const float t = times[i];
		if (in & (1u << i))
		{
			if (t >= hit.leave)
				return false;
			if (t > hit.enter || hit.face < 0)
			{
				hit.face = (upper ? 3 : 0) + i;
				if (t > hit.enter)
					hit.enter = t;
			}
		}
		else
		{
			if (!(t > hit.enter))
				return false;
			if (t - hit.leave < 0)
				hit.leave = t;
		}
		mask &= mask - 1;
	}
	return true;
}

// Resolve crossings in Store order, including the comparison before division.
inline bool ClipOne(const SweepSide &side, float a, float b, Interval &hit)
{
	if (b > 0)
		hit.inside = false;
	if (a > 0)
	{
		if (b >= (a > epsilon ? epsilon : a))
			return false;
		if (a - epsilon > (a - b) * hit.enter)
		{
			hit.enter = (a - epsilon) / (a - b);
			if (hit.enter >= hit.leave)
				return false;
			hit.side = &side;
		}
		else if (hit.face < 0 && !hit.side)
			hit.side = &side;
	}
	else if (b > 0 && a > (a - b) * hit.leave)
	{
		hit.leave = a / (a - b);
		if (hit.enter >= hit.leave)
			return false;
	}
	return true;
}

__attribute__((target("avx2"))) inline __m256 Distance8(__m256 x, __m256 y, __m256 z, __m256 limit, const float *v)
{
	const __m256 xy = _mm256_add_ps(_mm256_mul_ps(x, _mm256_set1_ps(v[0])), _mm256_mul_ps(y, _mm256_set1_ps(v[1])));
	return _mm256_sub_ps(_mm256_add_ps(xy, _mm256_mul_ps(z, _mm256_set1_ps(v[2]))), limit);
}

__attribute__((target("avx2"))) bool ClipGroups(const SweepWork &w, const SweepSide *sides, unsigned count, Interval &hit)
{
	for (unsigned i = 0; i < count; i += 8)
	{
		__m256 x, y, z, d;
		LoadPlanes8([&](unsigned j) { return sides[i + j].plane; }, x, y, z, d);
		const __m256 offset = _mm256_andnot_ps(_mm256_set1_ps(-0.0f), _mm256_mul_ps(z, _mm256_set1_ps(w.offset)));
		const __m256 limit = _mm256_add_ps(offset, _mm256_add_ps(_mm256_set1_ps(w.radius), d));
		const __m256 a = Distance8(x, y, z, limit, w.start), b = Distance8(x, y, z, limit, w.end);
		const __m256 outside = _mm256_or_ps(_mm256_cmp_ps(a, _mm256_setzero_ps(), _CMP_GT_OQ),
		                                    _mm256_cmp_ps(b, _mm256_setzero_ps(), _CMP_GT_OQ));
		unsigned mask = _mm256_movemask_ps(outside);
		if (!mask)
			continue;
		alignas(32) float start[8], end[8];
		_mm256_store_ps(start, a);
		_mm256_store_ps(end, b);
		while (mask)
		{
			const unsigned j = __builtin_ctz(mask);
			if (!ClipOne(sides[i + j], start[j], end[j], hit))
				return false;
			mask &= mask - 1;
		}
	}
	return true;
}

// Four remaining angled faces fit in one transpose. Keep the axial
// early-outs and resolve active lanes in the same order as the scalar tail.
#ifdef __AVX2__
inline bool ClipFour(const SweepWork &w, const SweepSide *sides, Interval &hit)
{
	__m128 x, y, z, d;
	__builtin_memcpy(&x, sides[0].plane, 16);
	__builtin_memcpy(&y, sides[1].plane, 16);
	__builtin_memcpy(&z, sides[2].plane, 16);
	__builtin_memcpy(&d, sides[3].plane, 16);
	_MM_TRANSPOSE4_PS(x, y, z, d);
	const __m128 offset = _mm_andnot_ps(_mm_set1_ps(-0.0f), _mm_mul_ps(z, _mm_set1_ps(w.offset)));
	const __m128 limit = _mm_add_ps(offset, _mm_add_ps(_mm_set1_ps(w.radius), d));
	auto distance = [&](const float *v) {
		const __m128 xy = _mm_add_ps(_mm_mul_ps(x, _mm_set1_ps(v[0])), _mm_mul_ps(y, _mm_set1_ps(v[1])));
		return _mm_sub_ps(_mm_add_ps(xy, _mm_mul_ps(z, _mm_set1_ps(v[2]))), limit);
	};
	const __m128 a = distance(w.start), b = distance(w.end);
	unsigned mask = _mm_movemask_ps(_mm_or_ps(_mm_cmpgt_ps(a, _mm_setzero_ps()), _mm_cmpgt_ps(b, _mm_setzero_ps())));
	if (!mask)
		return true;
	alignas(16) float start[4], end[4];
	_mm_store_ps(start, a);
	_mm_store_ps(end, b);
	while (mask)
	{
		const unsigned j = __builtin_ctz(mask);
		if (!ClipOne(sides[j], start[j], end[j], hit))
			return false;
		mask &= mask - 1;
	}
	return true;
}
#endif

inline bool ClipSides(const SweepWork &w, const SweepBrush &brush, Interval &hit)
{
	unsigned i = 0;
	if (brush.numsides >= 8 && UseAVX2())
	{
		i = brush.numsides & ~7u;
		if (!ClipGroups(w, brush.sides, i, hit))
			return false;
#ifdef __AVX2__
		// Short brushes keep their first-face early reject. Only batch tails
		// after all the full groups have survived.
		if (brush.numsides - i >= 4)
		{
			if (!ClipFour(w, brush.sides + i, hit))
				return false;
			i += 4;
		}
#endif
	}
	for (; i < brush.numsides; ++i)
	{
		const SweepSide &side = brush.sides[i];
		const SweepPlane &p = *side.plane;
		const float limit = __builtin_fabsf(p.normal[2] * w.offset) + (w.radius + p.dist);
		auto distance = [&](const float *v) {
			return (p.normal[0] * v[0] + p.normal[1] * v[1] + p.normal[2] * v[2]) - limit;
		};
		if (!ClipOne(side, distance(w.start), distance(w.end), hit))
			return false;
	}
	return true;
}
} // namespace

extern "C" void Store_TraceThroughBrush(const SweepWork *work, const SweepBrush *brush, SweepResult *result)
{
	Interval hit = {0, result->fraction, true, -1, nullptr};
	if (!ClipAxes<false>(*work, *brush, hit) || !ClipAxes<true>(*work, *brush, hit) ||
	    !ClipSides(*work, *brush, hit))
		return;
	if (!hit.side && hit.face < 0)
	{
		result->startsolid = 1;
		if (hit.inside)
		{
			result->allsolid = 1;
			result->fraction = 0;
		}
		result->surfaceFlags = brush->axialSflags[5];
		result->contents = brush->axialCflags[5];
		return;
	}
	result->fraction = hit.enter;
	result->contents = brush->contents;
	result->walkable = 0;
	if (hit.side)
	{
		__builtin_memcpy(result->normal, hit.side->plane->normal, 12);
		result->surfaceFlags = hit.side->sflags;
	}
	else
	{
		result->normal[0] = result->normal[1] = result->normal[2] = 0;
		result->normal[hit.face % 3] = hit.face < 3 ? -1.0f : 1.0f;
		result->surfaceFlags = brush->axialSflags[hit.face];
	}
}
#endif
