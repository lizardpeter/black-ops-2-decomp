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

// 007A7F30  xanim/dobj_utils.cpp:1193 (1404A4850): a bone's number by its name, in all models or one. index is where it
// was last (255 when there is none) and is tried first, and it gets the bone's.
int DObjGetBoneIndex(const DObj *obj, unsigned int name, unsigned char *index, int modelNum)
{
	unsigned int boneIndex = *index;
	if (boneIndex == 255)
		return 0;
	if (boneIndex < obj->numBones)
	{
		for (int i = 0; i < obj->numModels; ++i)
		{
			const XModel *model = obj->models[i];
			if (boneIndex < model->numBones)
			{
				if (name == model->boneNames[boneIndex])
					return 1;
				break;
			}
			boneIndex -= model->numBones;
		}
	}
	unsigned char baseBone = 0;
	for (int i = 0; i < obj->numModels; ++i)
	{
		const XModel *model = obj->models[i];
		if (modelNum == -1 || modelNum == i)
		{
			for (unsigned int bone = 0; bone < model->numBones; ++bone)
			{
				if (name == model->boneNames[bone])
				{
					*index = (unsigned char)(baseBone + bone);
					return 1;
				}
			}
		}
		baseBone += model->numBones;
	}
	*index = 255;
	return 0;
}
#endif
