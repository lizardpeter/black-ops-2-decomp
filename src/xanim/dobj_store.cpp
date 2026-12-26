// xanim/dobj.cpp, Store builds.
#define T6_SOURCE "xanim/dobj.cpp"
#ifdef T6_STORE
#include "xanim/xmodel_store.h"
#include "xanim/xanim_store.h"

// 007A2450  xanim/dobj.cpp:2299 (1404A2A50), with XModelGetContents inlined.
int DObjGetContents(const DObj *obj)
{
	int contents = 0;
	for (unsigned int i = 0; i < obj->numModels; ++i)
	{
		const XModel *model = obj->models[i];
		contents |= model->contents;
		for (unsigned int j = 0; j < model->numCollmaps; ++j)
		{
			const PhysGeomList *list = model->collmaps[j].geomList;
			if (list)
				contents |= list->contents;
		}
	}
	return contents;
}
#endif
