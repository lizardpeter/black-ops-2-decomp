// P0072. Matrix composition in the bone loop of R_SkinXModelCmd. The Store's only caller uses two
// independent temporaries and a separate output palette. It fills the fourth column after this call.
#define T6_SOURCE "gfx_d3d/r_model_skin.cpp"
#ifdef T6_STORE
#include <immintrin.h>
#include "gfx_d3d/r_model_skin_store.h"

namespace {

inline __m128 XYZ(const StoreSkinRow &row)
{
	// The fourth component of the input can be uninitialised. Never feed it to an FP operation.
	__m128 value;
	__builtin_memcpy(&value, &row, sizeof(value));
	return _mm_and_ps(value, _mm_castsi128_ps(_mm_set_epi32(0, -1, -1, -1)));
}

inline void WriteXYZ(StoreSkinRow &row, __m128 value)
{
	_mm_storel_epi64(reinterpret_cast<__m128i *>(row.xyz), _mm_castps_si128(value));
	_mm_store_ss(row.xyz + 2, _mm_shuffle_ps(value, value, _MM_SHUFFLE(2, 2, 2, 2)));
}

} // namespace

extern "C" void Store_ComposeSkinMatrix(const StoreSkinMatrix *base, const StoreSkinMatrix *pose, StoreSkinMatrix *out)
{
#ifdef __AVX2__
	// Each 128-bit half carries one row. The fourth input word is never
	// selected and the partial stores leave the caller's fourth words intact.
	auto duplicate = [](const StoreSkinRow &row) {
		const __m128 v = XYZ(row);
		return _mm256_set_m128(v, v);
	};
	const __m256 x = duplicate(pose->axes[0]);
	const __m256 y = duplicate(pose->axes[1]);
	const __m256 z = duplicate(pose->axes[2]);
	auto pair = [&](unsigned offset, bool translate) {
		__m256 v;
		__builtin_memcpy(&v, reinterpret_cast<const unsigned char *>(base) + offset, sizeof(v));
		const __m256 xy = _mm256_add_ps(_mm256_mul_ps(_mm256_permute_ps(v, 0x00), x),
		                                _mm256_mul_ps(_mm256_permute_ps(v, 0x55), y));
		__m256 last = _mm256_mul_ps(_mm256_permute_ps(v, 0xaa), z);
		if (translate)
		{
			// Add translation only to the origin. Adding +0 to the third
			// axis would change a negative zero before the final sum.
			const __m128 t = _mm_add_ps(_mm256_extractf128_ps(last, 1), XYZ(pose->origin));
			last = _mm256_insertf128_ps(last, t, 1);
		}
		return _mm256_add_ps(xy, last);
	};
	const __m256 ab = pair(0, false), ct = pair(sizeof(__m256), true);
	WriteXYZ(out->axes[0], _mm256_castps256_ps128(ab));
	WriteXYZ(out->axes[1], _mm256_extractf128_ps(ab, 1));
	WriteXYZ(out->axes[2], _mm256_castps256_ps128(ct));
	WriteXYZ(out->origin, _mm256_extractf128_ps(ct, 1));
#else
	const __m128 x = XYZ(pose->axes[0]), y = XYZ(pose->axes[1]), z = XYZ(pose->axes[2]);
	for (unsigned i = 0; i < 3; ++i)
	{
		const float *v = base->axes[i].xyz;
		const __m128 xy = _mm_add_ps(_mm_mul_ps(_mm_set1_ps(v[0]), x), _mm_mul_ps(_mm_set1_ps(v[1]), y));
		WriteXYZ(out->axes[i], _mm_add_ps(xy, _mm_mul_ps(_mm_set1_ps(v[2]), z)));
	}
	// Store rounds (x + y) and (z + translation) independently before the last addition.
	const float *v = base->origin.xyz;
	const __m128 xy = _mm_add_ps(_mm_mul_ps(_mm_set1_ps(v[0]), x), _mm_mul_ps(_mm_set1_ps(v[1]), y));
	const __m128 translated = _mm_add_ps(_mm_mul_ps(_mm_set1_ps(v[2]), z), XYZ(pose->origin));
	WriteXYZ(out->origin, _mm_add_ps(xy, translated));
#endif
}

namespace {

template<bool inverse>
inline void MakeSkinMatrix(const StoreAnimTransform &src, StoreSkinMatrix &dst)
{
	const __m128 q = _mm_loadu_ps(src.quat);
	const __m128 weighted = _mm_mul_ps(q, _mm_set1_ps(src.transWeight));
	const __m128 squares = _mm_mul_ps(weighted, q);
	const __m128 diag = _mm_sub_ps(_mm_set1_ps(1.0f), _mm_add_ps(
		__builtin_shufflevector(squares, squares, 2, 2, 1, 0), __builtin_shufflevector(squares, squares, 1, 0, 0, 1)));
	// xy, yz, xz. Store scales the first factor before multiplying the second.
	const __m128 cross = _mm_mul_ps(__builtin_shufflevector(weighted, weighted, 0, 1, 0, 1),
	                               __builtin_shufflevector(q, q, 1, 2, 2, 1));
	const __m128 spin = _mm_mul_ps(__builtin_shufflevector(weighted, weighted, 2, 0, 1, 0), _mm_set1_ps(src.quat[3]));
	const __m128 plus = _mm_add_ps(cross, spin), minus = _mm_sub_ps(cross, spin);
	const __m128 upper = inverse ? minus : plus, lower = inverse ? plus : minus;
	const __m128 xyz = _mm_castsi128_ps(_mm_set_epi32(0, -1, -1, -1));
	const __m128 x = _mm_and_ps(xyz, __builtin_shufflevector(_mm_unpacklo_ps(diag, upper), lower, 0, 1, 6, 7));
	const __m128 y = _mm_and_ps(xyz, __builtin_shufflevector(__builtin_shufflevector(lower, diag, 0, 5, 0, 0), upper, 0, 1, 5, 7));
	const __m128 z = _mm_and_ps(xyz, __builtin_shufflevector(__builtin_shufflevector(upper, lower, 2, 5, 0, 0), diag, 0, 1, 6, 7));
	__m128 t;
	if (inverse)
	{
		const __m128 xy = _mm_add_ps(_mm_mul_ps(y, _mm_set1_ps(src.translation[1])), _mm_mul_ps(x, _mm_set1_ps(src.translation[0])));
		t = _mm_xor_ps(_mm_add_ps(xy, _mm_mul_ps(z, _mm_set1_ps(src.translation[2]))), _mm_set1_ps(-0.0f));
	}
	else
		__builtin_memcpy(&t, reinterpret_cast<const unsigned char *>(&src) + offsetof(StoreAnimTransform, translation), 16);
	t = _mm_or_ps(_mm_and_ps(t, xyz), _mm_set_ps(1, 0, 0, 0));
	__builtin_memcpy(&dst.axes[0], &x, 16);
	__builtin_memcpy(&dst.axes[1], &y, 16);
	__builtin_memcpy(&dst.axes[2], &z, 16);
	__builtin_memcpy(&dst.origin, &t, 16);
}

} // namespace

extern "C" void Store_QuatToSkinMatrix(const StoreAnimTransform *src, StoreSkinMatrix *dst)
{
	MakeSkinMatrix<false>(*src, *dst);
}

extern "C" void Store_QuatToInverseSkinMatrix(const StoreAnimTransform *src, StoreSkinMatrix *dst)
{
	MakeSkinMatrix<true>(*src, *dst);
}
#endif
