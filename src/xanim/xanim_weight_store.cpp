// xanim/xanim.cpp (CoDMPServer_PC: xanim.obj), Store builds.
#ifdef T6_STORE
#define T6_SOURCE "xanim/xanim.cpp"
#include "xanim/xanim_store.h"

T6_STATIC XAnimInfo g_xAnimInfo[] T6_AT("", "g_xAnimInfo");

// 007AAC70  xanim/xanim.cpp:2942: inlined into its callers in the Store builds (BG_PlayerAnimation 14060D24E)
float XAnimGetWeight(const XAnimTree_s *tree, unsigned int animIndex)
{
	const unsigned int infoIndex = XAnimGetInfoIndex(tree, animIndex);
	return infoIndex ? g_xAnimInfo[infoIndex].state.weight : 0.0f;
}
#endif
