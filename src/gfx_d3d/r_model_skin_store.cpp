// Store bone transforms. See B0155 and B0156 for the vectorized replacements in the enhanced build.
#define T6_SOURCE "gfx_d3d/r_model_skin.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_model_skin_store.h"

// 140241470 and 1402415D0. The transWeight factor is applied before the cross products.
static void MakeSkinMatrix(const StoreAnimTransform &src, StoreSkinMatrix &dst, bool inverse)
{
	const float x = src.quat[0], y = src.quat[1], z = src.quat[2], w = src.quat[3];
	const float sx = x * src.transWeight, sy = y * src.transWeight, sz = z * src.transWeight;
	const float rotation[3][3] = {
	    {1.0f - (sz * z + sy * y), sz * w + y * sx, z * sx - sy * w},
	    {y * sx - sz * w, 1.0f - (sz * z + sx * x), z * sy + sx * w},
	    {sy * w + z * sx, z * sy - sx * w, 1.0f - (sy * y + sx * x)}};
	for (int i = 0; i < 3; ++i)
	{
		for (int j = 0; j < 3; ++j)
			dst.axes[i].xyz[j] = inverse ? rotation[j][i] : rotation[i][j];
		dst.axes[i].padding = 0;
	}
	const float *t = src.translation;
	for (int i = 0; i < 3; ++i)
		dst.origin.xyz[i] = inverse ? -(rotation[i][1] * t[1] + rotation[i][0] * t[0] + rotation[i][2] * t[2]) : t[i];
	dst.origin.padding = 0x3F800000;  // homogeneous coordinate 1.0f
}

extern "C" void Store_QuatToSkinMatrix(const StoreAnimTransform *src, StoreSkinMatrix *dst)
{
	MakeSkinMatrix(*src, *dst, false);
}

extern "C" void Store_QuatToInverseSkinMatrix(const StoreAnimTransform *src, StoreSkinMatrix *dst)
{
	MakeSkinMatrix(*src, *dst, true);
}

// 140778D90: the caller writes the fourth column. The origin rounds the last two terms together.
extern "C" void Store_ComposeSkinMatrix(const StoreSkinMatrix *base, const StoreSkinMatrix *pose, StoreSkinMatrix *out)
{
	for (int i = 0; i < 3; ++i)
	{
		const float *v = base->axes[i].xyz;
		for (int j = 0; j < 3; ++j)
			out->axes[i].xyz[j] = v[0] * pose->axes[0].xyz[j] + v[1] * pose->axes[1].xyz[j] + v[2] * pose->axes[2].xyz[j];
	}
	const float *t = base->origin.xyz;
	for (int j = 0; j < 3; ++j)
		out->origin.xyz[j] = (t[1] * pose->axes[1].xyz[j] + t[0] * pose->axes[0].xyz[j]) +
		                     (t[2] * pose->axes[2].xyz[j] + pose->origin.xyz[j]);
}
#endif
