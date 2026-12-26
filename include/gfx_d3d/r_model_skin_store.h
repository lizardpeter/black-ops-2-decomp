#pragma once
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

// Store MP 140241470 / 1402415D0. The fourth translation word is the quaternion multiplier.
struct StoreAnimTransform
{
	float quat[4];
	float translation[3];
	float transWeight;
};
static_assert(sizeof(StoreAnimTransform) == 32 && offsetof(StoreAnimTransform, transWeight) == 28, "Store pose");

extern "C" void Store_QuatToSkinMatrix(const StoreAnimTransform *src, StoreSkinMatrix *dst);
extern "C" void Store_QuatToInverseSkinMatrix(const StoreAnimTransform *src, StoreSkinMatrix *dst);
extern "C" void Store_ComposeSkinMatrix(const StoreSkinMatrix *base, const StoreSkinMatrix *pose, StoreSkinMatrix *out);
