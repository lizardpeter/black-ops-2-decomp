// xanim/xmodel.cpp, Store builds.
#define T6_SOURCE "xanim/xmodel.cpp"
#ifdef T6_STORE
#include "database/db_registry.h"
#include "xanim/xmodel_store.h"

// 007B9680 (1404AF740). XModelPrecache_FastFile inlined. The allocators are for the other loader.
XModel *XModelPrecache(const char *name, void *(*)(int), void *(*)(int))
{
	return (XModel *)DB_FindXAssetHeader(ASSET_TYPE_XMODEL, name, true, -1).data;
}

// 007C0460 xanim/xmodel_utils.cpp:294 (1404B0D00). Start with the last level, backing up over nonpositive distances.
// B0413: assumes the model has at least one level.
float XModelGetLodOutDist(const XModel *model)
{
	int lod = model->numLods - 1;
	while (lod > 0 && model->lodInfo[lod].dist <= 0.0f)
		--lod;
	return model->lodInfo[lod].dist;
}
#endif
