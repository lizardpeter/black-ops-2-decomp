// Store-only index from script pointers back to the handles in VariableValue. Names made up.
// The table itself starts at store_scriptPointers (cscr_internal_store.h).
#pragma once
#ifdef T6_STORE
struct StoreScriptPointerNode
{
	StoreScriptPointerNode *left, *parent, *right;
	unsigned char color, nil;
	const void *key;
	unsigned int index;
};
struct StoreScriptPointerMap
{
	StoreScriptPointerNode *head;
	__SIZE_TYPE__ size;
};
struct StoreScriptInsertPosition
{
	StoreScriptPointerNode *parent;
	unsigned int left;
};
static_assert(sizeof(StoreScriptPointerNode) == 0x30, "pointer map node");
static_assert(__builtin_offsetof(StoreScriptPointerNode, nil) == 0x19, "pointer map sentinel");
static_assert(__builtin_offsetof(StoreScriptPointerNode, key) == 0x20, "pointer map key");
static_assert(__builtin_offsetof(StoreScriptPointerNode, index) == 0x28, "pointer map handle");
static_assert(sizeof(StoreScriptPointerMap) == 0x10 && sizeof(StoreScriptInsertPosition) == 0x10, "pointer map");

extern StoreScriptPointerMap store_scriptPointerMap;
extern void **store_scriptPointersEnd;
extern void **store_scriptPointersCapacity;
extern "C" void Store_GrowScriptPointers(StoreScriptPointerNode *bound, void **end, const void **value);

// The tree insertion and size exception helpers are shared with win_http_client.cpp, despite their names.
extern "C" [[noreturn]] void HttpThrowTreeSize();
extern "C" void XCurlInsertNode(StoreScriptPointerMap *tree, const StoreScriptInsertPosition *pos,
                                StoreScriptPointerNode *node);
#endif
