// P0064. Matrix composition in the bone loop of R_SkinXModelCmd. The Store's only caller uses two
// independent temporaries and a separate output palette. It fills the fourth column after this call.
#define T6_SOURCE "gfx_d3d/r_model_skin.cpp"
#if defined(T6_STORE) && !defined(T6_STORE_SP)
#include <emmintrin.h>
#include <stddef.h>

struct StoreSkinRow
{
	float xyz[3];
	unsigned int padding;
};
struct StoreSkinMatrix
{
	StoreSkinRow axes[3];
	StoreSkinRow origin;
};
static_assert(sizeof(StoreSkinRow) == 16 && offsetof(StoreSkinRow, padding) == 12, "Store skinning row");
static_assert(offsetof(StoreSkinMatrix, origin) == 48 && sizeof(StoreSkinMatrix) == 64, "Store skinning matrix");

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
}
#endif
