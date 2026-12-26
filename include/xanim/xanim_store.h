// xanim/: playing animations, Store x64 layout; only the fields reconstructed code uses.
#pragma once
#include "t6_static.h"

struct XAnimParts
{
	const char *name;
	unsigned char unknown8[0x14 - 8];
	bool bLoop;
	bool bDelta;    // it moves the model: along the ground and around its up axis, or
	bool bDelta3D;  // any way
	unsigned char unknown17;
	// streamedFileSize ..
};
static_assert(__builtin_offsetof(XAnimParts, bDelta3D) == 0x16, "XAnimParts.bDelta3D (Store)");  // 1404A5516

struct XAnimParent
{
	unsigned short flags;
	unsigned short children;
};

// An animation tree as it is made: each entry an animation or, with numAnims, a blend of the ones from children on
struct XAnimEntry
{
	unsigned short bCreated;
	unsigned short numAnims;
	unsigned short firstParamIxPlusOne;
	unsigned short paramCount;
	unsigned short parent;
	union
	{
		XAnimParts *parts;
		XAnimParent animParent;
	};
};
static_assert(sizeof(XAnimEntry) == 0x18 && __builtin_offsetof(XAnimEntry, parts) == 0x10, "XAnimEntry (Store)");
struct XAnim_s
{
	const char *debugName;
	unsigned int size;
	unsigned int paramSize;
	void *params;  // XAnimParam
	const char **debugAnimNames;
	XAnimEntry entries[1];
};
static_assert(__builtin_offsetof(XAnim_s, entries) == 0x20, "XAnim_s (Store)");

struct XAnimTree_s
{
	XAnim_s *anims;
	unsigned short children;  // its first XAnimInfo, 0 for none
	short inst;
};
static_assert(sizeof(XAnimTree_s) == 0x10, "XAnimTree_s (Store)");

struct DObj
{
	XAnimTree_s *tree;
	unsigned char unknown8[0xd - 8];
	unsigned char numModels;
	unsigned char unknownE[0x88 - 0xe];
	struct XModel **models;
};
static_assert(sizeof(DObj) == 0x90 && __builtin_offsetof(DObj, numModels) == 0xd &&
              __builtin_offsetof(DObj, models) == 0x88, "DObj (Store)");

struct XAnimState
{
	float currentAnimTime;
	float oldTime;
	short cycleCount;
	short oldCycleCount;
	float goalTime;
	float goalWeight;
	float weight;
	float rate;
	bool instantWeightChange;
};
static_assert(sizeof(XAnimState) == 0x20, "XAnimState");

// One animation of a tree, playing or not
struct XAnimInfo
{
	unsigned short notifyChild;
	short notifyIndex;
	unsigned short notifyName;
	unsigned short notifyType;
	unsigned short prev;
	unsigned short next;
	unsigned short children;
	unsigned short parent;
	unsigned short animIndex;
	unsigned short animToModel;  // 0 for a blend
	union
	{
		XAnimParts *parts;
		XAnimParent animParent;
	};
	XAnimState state;
	unsigned char unknown40[0x50 - 0x40];  // streamedParts, streamedAnimToModel
};
static_assert(__builtin_offsetof(XAnimInfo, state.weight) == 0x34, "XAnimInfo.state.weight (Store)");
static_assert(sizeof(XAnimInfo) == 0x50, "XAnimInfo (Store)");  // 14060D250

unsigned int XAnimGetInfoIndex(const XAnimTree_s *tree, unsigned int animIndex);  // 0: not in the tree
float XAnimGetWeight(const XAnimTree_s *tree, unsigned int animIndex);
