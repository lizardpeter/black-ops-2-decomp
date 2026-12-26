// xanim/xanim.cpp, Store build: making animation trees, finding and weighing the animations that play in one, and how
// far an animation moves its model.
#define T6_SOURCE "xanim/xanim.cpp"
#ifdef T6_STORE
#include <string.h>

#include "database/db_registry.h"
#include "qcommon/qcommon.h"
#include "universal/mem_userhunk.h"
#include "universal/q_shared.h"
#include "xanim/xanim_store.h"

struct XAnimRotPos
{
	vec4_t rot;
	float posWeight;
	vec3_t pos;
};
static_assert(sizeof(XAnimRotPos) == 0x20, "XAnimRotPos");
struct alignas(16) XAnimVector  // an __m128
{
	float v[4];
};

T6_STATIC XAnimInfo g_xAnimInfo[] T6_AT("", "g_xAnimInfo");
extern HunkUser *g_ScriptDebugHunk;
const float QUAT_SCALE = 3.051851e-05f;  // 1 / 32767: a rotation's parts are shorts

XAnimParts *XAnimFindData_FastFile(const char *name, void *(*Alloc)(int));
void *Hunk_AllocXAnimTreePrecache(int size);
void XAnimCreate(XAnim_s *anims, unsigned int animIndex, const char *name);
void XAnimBlend(XAnim_s *anims, unsigned int animIndex, const char *name, unsigned int children, unsigned int num,
                unsigned int flags);
void XAnim_CalcDeltaForTime(const XAnimParts *anim, float time, vec2_t &rotDelta, XAnimVector &posDelta);
void XAnim_CalcDelta3DForTime(const XAnimParts *anim, float time, vec4_t &rotDelta, XAnimVector &posDelta);
void XAnimCalcAbsDeltaParts(const XAnimParts *parts, float weightScale, float time, XAnimRotPos *rotPos);
void XAnimGetAbsDelta(const XAnim_s *anims, unsigned int animIndex, vec4_t &rot, vec3_t &trans, float time);
void XAnimClearGoalWeightInternal(XAnimTree_s *tree, unsigned int infoIndex, float blendTime, int forceBlendTime,
                                  int cmdIndex);
void XAnimClearTreeGoalWeightsInternal(XAnimTree_s *tree, unsigned int infoIndex, float blendTime, int forceBlendTime,
                                       int cmdIndex);
unsigned int XAnimAllocInfoIndex(DObj *obj, unsigned int animIndex, int after, int cmdIndex);
unsigned int XAnimRestart(XAnimTree_s *tree, unsigned int infoIndex, float goalTime, int cmdIndex);
int XAnimSetCompleteGoalWeightNode(XAnimTree_s *tree, unsigned int infoIndex, float goalWeight, float goalTime, float rate,
                                   unsigned int notifyName, unsigned int notifyType, int cmdIndex);
int XAnimSetCompleteGoalWeight(DObj *obj, unsigned int animIndex, float goalWeight, float goalTime, float rate,
                               unsigned int notifyName, unsigned int notifyType, int bRestart, int cmdIndex);
void XAnimDisplay(const XAnimTree_s *tree, unsigned int infoIndex, int depth, char *buffer, int bufferSize, int *bufferPos);
int Com_sprintfPos(char *dest, int destSize, int *destPos, const char *fmt, ...);
void DObjDisplayAnimToBuffer(const DObj *obj, const char *header, char *buffer, int bufferSize);

namespace
{
// Hunk_CopyString's kind, inlined: the name kept beside the animation for messages
void SetDebugName(XAnim_s *anims, unsigned int animIndex, const char *name, const char *user)
{
	if (!anims->debugAnimNames)
		return;
	char *copy = (char *)Hunk_UserAlloc(g_ScriptDebugHunk, (int)strlen(name) + 1, 4, user);
	strcpy(copy, name);
	anims->debugAnimNames[animIndex] = copy;
}

// The flags of the blend an animation belongs to, its own when it is one
unsigned short BlendFlags(const XAnimInfo *info)
{
	if (info->animToModel)
		info = &g_xAnimInfo[info->parent];
	return info->animParent.flags;
}
}  // namespace

// 007A88B0  xanim/xanim.cpp:421 (1404A4C50): the allocator is for the other loader
XAnimParts *XAnimFindData_FastFile(const char *name, void *(*)(int))
{
	return (XAnimParts *)DB_FindXAssetHeader((XAssetType)4, name, true, -1).data;  // ASSET_TYPE_XANIMPARTS
}

// 007A8A40  xanim/xanim.cpp:514 (1404A4C70)
void XAnimCreate(XAnim_s *anims, unsigned int animIndex, const char *name)
{
	XAnimParts *parts = XAnimFindData_FastFile(name, Hunk_AllocXAnimTreePrecache);
	XAnimEntry *entry = &anims->entries[animIndex];
	entry->bCreated = 1;
	entry->numAnims = 0;
	entry->parts = parts;
	SetDebugName(anims, animIndex, name, "XAnimCreate");
}

// 007A8B50  xanim/xanim.cpp:561 (1404A4D20): of the blends an additive one (flag 0x10) is in, none may be additive too
void XAnimBlend(XAnim_s *anims, unsigned int animIndex, const char *name, unsigned int children, unsigned int num,
                unsigned int flags)
{
	XAnimEntry *entry = &anims->entries[animIndex];
	entry->numAnims = (unsigned short)num;
	entry->animParent.flags = (unsigned short)flags;
	entry->animParent.children = (unsigned short)children;
	for (unsigned int i = 0; i < num; ++i)
		anims->entries[entry->animParent.children + i].parent = (unsigned short)animIndex;
	if (num && entry->numAnims && (entry->animParent.flags & 0x10))
	{
		for (unsigned int parent = entry->parent; parent; parent = anims->entries[parent].parent)
		{
			if (anims->entries[parent].numAnims && (anims->entries[parent].animParent.flags & 0x10))
				Com_Error(ERR_DROP, "\x15" "Do not nest additives");
		}
	}
	SetDebugName(anims, animIndex, name, "XAnimBlend");
}

// 007AD090  xanim/xanim.cpp:1121 (1404A54E0): adds the animation's movement up to a time, weighed
void XAnimCalcAbsDeltaParts(const XAnimParts *parts, float weightScale, float time, XAnimRotPos *rotPos)
{
	XAnimVector posDelta;
	const float scale = weightScale * QUAT_SCALE;
	float z, w;
	if (parts->bDelta)
	{
		vec2_t rotDelta;
		XAnim_CalcDeltaForTime(parts, time, rotDelta, posDelta);
		z = rotDelta.v[0];
		w = rotDelta.v[1];
	}
	else if (parts->bDelta3D)
	{
		vec4_t rotDelta;
		XAnim_CalcDelta3DForTime(parts, time, rotDelta, posDelta);
		rotPos->rot.v[0] = rotDelta.v[0] * scale + rotPos->rot.v[0];
		rotPos->rot.v[1] = rotDelta.v[1] * scale + rotPos->rot.v[1];
		z = rotDelta.v[2];
		w = rotDelta.v[3];
	}
	else
	{
		return;
	}
	rotPos->rot.v[2] = z * scale + rotPos->rot.v[2];
	rotPos->rot.v[3] = w * scale + rotPos->rot.v[3];
	rotPos->posWeight = weightScale + rotPos->posWeight;
	rotPos->pos.v[0] = weightScale * posDelta.v[0] + rotPos->pos.v[0];
	rotPos->pos.v[1] = weightScale * posDelta.v[1] + rotPos->pos.v[1];
	rotPos->pos.v[2] = weightScale * posDelta.v[2] + rotPos->pos.v[2];
}

// 007AAB20  xanim/xanim.cpp:2910 (1404A7530, XAnimGetInfoIndex_r inlined): looks through the tree, no deeper than 16.
// Of neighbours of one number only the first is looked into.
unsigned int XAnimGetInfoIndex(const XAnimTree_s *tree, unsigned int animIndex)
{
	const XAnimInfo *info[16];
	unsigned int index[16];
	unsigned int prevAnimIndex[17];
	unsigned int infoIndex = tree->children;
	if (!infoIndex)
		return 0;
	int depth = 0;
	info[0] = &g_xAnimInfo[infoIndex];
	index[0] = infoIndex;
	prevAnimIndex[0] = 0;
	while (info[depth]->animIndex != animIndex)
	{
		infoIndex = info[depth]->children;
		for (;;)
		{
			while (infoIndex && g_xAnimInfo[infoIndex].animIndex == prevAnimIndex[depth])
				infoIndex = g_xAnimInfo[infoIndex].next;
			if (infoIndex)
				break;
			if (--depth < 0)
				return 0;
			infoIndex = g_xAnimInfo[index[depth + 1]].next;
		}
		prevAnimIndex[depth] = g_xAnimInfo[infoIndex].animIndex;
		++depth;
		info[depth] = &g_xAnimInfo[infoIndex];
		index[depth] = infoIndex;
		prevAnimIndex[depth] = 0;
	}
	return index[depth];
}

bool DB_IsXAssetDefault(XAssetType type, const char *name);

// 007AB040  xanim/xanim.cpp:3197 (1404A7670). A blend has no asset name to fall back on.
const char *XAnimGetAnimDebugName(const XAnim_s *anims, unsigned int animIndex)
{
	const XAnimEntry *entry = &anims->entries[animIndex];
	if (!anims->debugAnimNames)
		return entry->numAnims ? va("%i", (int)animIndex) : entry->parts->name;
	const char *name = anims->debugAnimNames[animIndex];
	if (!entry->numAnims && DB_IsXAssetDefault(ASSET_TYPE_XANIMPARTS, entry->parts->name))
		return va("^3%s (missing)", name);
	return name;
}

// 007AEF40  xanim/xanim.cpp:3526 (1404A7D00). The size given isn't used: it is always taken to be 2048.
void DObjDisplayAnimToBuffer(const DObj *obj, const char *header, char *buffer, int)
{
	const XAnimTree_s *tree = obj->tree;
	if (!tree)
	{
		Com_sprintf(buffer, 2048, "%sNO TREE\n\n", header);
		return;
	}
	if (!tree->children)
	{
		Com_sprintf(buffer, 2048, "%sNO TREE CHILDREN\n\n", header);
		return;
	}
	int bufferPos = 0;
	Com_sprintfPos(buffer, 2048, &bufferPos, "%s", header);
	XAnimDisplay(tree, tree->children, 0, buffer, 2048, &bufferPos);
	Com_sprintfPos(buffer, 2048, &bufferPos, "\n");
}

// 007AF620  xanim/xanim.cpp:3857 (1404A7FD0): nothing for a blend
void XAnimGetAbsDelta(const XAnim_s *anims, unsigned int animIndex, vec4_t &rot, vec3_t &trans, float time)
{
	const XAnimEntry *entry = &anims->entries[animIndex];
	if (entry->numAnims)
	{
		rot.v[0] = 0.0f;
		rot.v[1] = 0.0f;
		rot.v[2] = 0.0f;
		rot.v[3] = 1.0f;
		trans.v[0] = 0.0f;
		trans.v[1] = 0.0f;
		trans.v[2] = 0.0f;
		return;
	}
	XAnimRotPos rotPos;
	memset(&rotPos, 0, sizeof(rotPos));
	XAnimCalcAbsDeltaParts(entry->parts, 1.0f, time, &rotPos);
	const float *q = rotPos.rot.v;
	const float lengthSq = (q[3] * q[3] + q[2] * q[2]) + (q[0] * q[0] + q[1] * q[1]);
	if (lengthSq < 0.0f || lengthSq > 0.0f)  // != 0, compiled so that a NaN counts as 0
	{
		rot.v[0] = q[0];
		rot.v[1] = q[1];
		rot.v[2] = q[2];
		rot.v[3] = q[3];
	}
	else
	{
		rot.v[0] = 0.0f;
		rot.v[1] = 0.0f;
		rot.v[2] = 0.0f;
		rot.v[3] = 1.0f;
	}
	trans.v[0] = rotPos.pos.v[0];
	trans.v[1] = rotPos.pos.v[1];
	trans.v[2] = rotPos.pos.v[2];
}

// 007ABB50  xanim/xanim.cpp:4283 (1404A85F0): the children in blends of the same kind (flag 0x40) go with it
void XAnimClearTreeGoalWeightsInternal(XAnimTree_s *tree, unsigned int infoIndex, float blendTime, int forceBlendTime,
                                       int cmdIndex)
{
	XAnimClearGoalWeightInternal(tree, infoIndex, blendTime, forceBlendTime, cmdIndex);
	const int flags = BlendFlags(&g_xAnimInfo[infoIndex]) & 0x40;
	unsigned int prevAnimIndex = 0;
	unsigned int childIndex = g_xAnimInfo[infoIndex].children;
	while (childIndex)
	{
		const XAnimInfo *child = &g_xAnimInfo[childIndex];
		if ((BlendFlags(child) & 0x40) == flags)
			XAnimClearTreeGoalWeightsInternal(tree, childIndex, blendTime, forceBlendTime && prevAnimIndex != child->animIndex,
			                                  cmdIndex);
		prevAnimIndex = child->animIndex;
		childIndex = child->next;
	}
}

// 007B0890  xanim/xanim.cpp:5469 (1404A9600)
int XAnimSetCompleteGoalWeight(DObj *obj, unsigned int animIndex, float goalWeight, float goalTime, float rate,
                               unsigned int notifyName, unsigned int notifyType, int bRestart, int cmdIndex)
{
	if (!(goalWeight >= 0.001f))  // < 0.001, compiled so that a NaN counts as less
		goalWeight = 0.0f;
	XAnimTree_s *tree = obj->tree;
	unsigned int infoIndex = XAnimGetInfoIndex(tree, animIndex);
	if (!infoIndex)
	{
		infoIndex = XAnimAllocInfoIndex(obj, animIndex, 0, cmdIndex);
		XAnimInfo *info = &g_xAnimInfo[infoIndex];
		memset(&info->state, 0, sizeof(info->state));  // XAnimInitTime
		info->notifyIndex = -1;
		info->notifyName = 0;
		info->notifyChild = 0;
		info->notifyType = 0;
	}
	else if (bRestart)
	{
		infoIndex = XAnimRestart(tree, infoIndex, goalTime, cmdIndex);
	}
	return XAnimSetCompleteGoalWeightNode(tree, infoIndex, goalWeight, goalTime, rate, notifyName, notifyType, cmdIndex);
}
#endif
