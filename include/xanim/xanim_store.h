// xanim/: playing animations, Store x64 layout; only the fields reconstructed code uses.
#pragma once
#include "t6_static.h"

struct XAnimTree_s;

// One animation of a tree, playing or not
struct XAnimInfo
{
	unsigned char unknown0[0x34];  // notifyChild .. state.goalWeight
	float weight;                  // state.weight
	unsigned char unknown38[0x50 - 0x38];
};
static_assert(sizeof(XAnimInfo) == 0x50, "XAnimInfo (Store)");  // 14060D250

unsigned int XAnimGetInfoIndex(const XAnimTree_s *tree, unsigned int animIndex);  // 0: not in the tree
float XAnimGetWeight(const XAnimTree_s *tree, unsigned int animIndex);
