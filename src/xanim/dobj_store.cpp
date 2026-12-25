// xanim/dobj.cpp, dobj_utils.cpp, xmodel_utils.cpp and xanim.cpp (CoDMPServer_PC: dobj.obj, ...), the Store build's
// functions: questions about models and their animations.
#ifdef T6_STORE
#define T6_SOURCE "xanim/dobj.cpp"

#include "gfx_d3d/r_store_local.h"
#include "qcommon/qcommon.h"
#include "t6_static.h"
#include "xanim/xanim_store.h"

struct PhysGeomList  // up to what is read here
{
	unsigned char unknown0[0x10];
	int contents;
};
struct Collmap
{
	PhysGeomList *geomList;
};

// An entity's models as one (0x90 bytes, the server PDB's)
struct DObj
{
	XAnimTree_s *tree;
	unsigned short duplicateParts;
	unsigned short entnum;
	unsigned char duplicatePartsSize;
	unsigned char numModels;
	unsigned char numBones;
	unsigned int ignoreCollision;
	volatile int locked;
	unsigned char skel[0x60 - 0x18];  // DSkel
	float radius;
	unsigned int hidePartBits[5];
	char localClientIndex;
	unsigned char flags;
	unsigned char numRootAdjustMats;
	unsigned char *ikState;
	XModel **models;
};
static_assert(sizeof(DObj) == 0x90 && __builtin_offsetof(DObj, models) == 0x88, "DObj (Store)");

bool DB_IsXAssetDefault(int type, const char *name);
enum { ASSET_TYPE_XANIMPARTS = 4 };

// 007C0890  xanim/xmodel_utils.cpp:522 (inlined)
static inline int XModelGetContents(const XModel *model)
{
	int contents = model->contents;
	for (int i = 0; i < model->numCollmaps; ++i)
	{
		if (const PhysGeomList *geomList = model->collmaps[i].geomList)
			contents |= geomList->contents;
	}
	return contents;
}

// 007A2450  xanim/dobj.cpp:2299 (1404A2A50)
int DObjGetContents(const DObj *obj)
{
	int contents = 0;
	for (int i = 0; i < obj->numModels; ++i)
		contents |= XModelGetContents(obj->models[i]);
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

// 007C0460  xanim/xmodel_utils.cpp:294 (1404B0D00): how far the last level of detail that has a distance is seen
float XModelGetLodOutDist(const XModel *model)
{
	int lod = model->numLods - 1;
	while (lod > 0 && !(model->lodInfo[lod].dist > 0.0f))
		--lod;
	return model->lodInfo[lod].dist;
}

// 007AB040  xanim/xanim.cpp:3197 (1404A7670): an animation's name in its tree
const char *XAnimGetAnimDebugName(const XAnim_s *anims, unsigned int animIndex)
{
	const XAnimEntry &entry = anims->entries[animIndex];
	if (!anims->debugAnimNames)
		return entry.numAnims ? va("%i", animIndex) : entry.parts->name;
	const char *name = anims->debugAnimNames[animIndex];
	if (!entry.numAnims && DB_IsXAssetDefault(ASSET_TYPE_XANIMPARTS, entry.parts->name))
		return va("^3%s (missing)", name);
	return name;
}
#endif
