// clientscript/cscr_variable.cpp, Store build: 32-bit handles for x64 pointers and script value references.
#define T6_SOURCE "clientscript/cscr_variable.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_internal_store.h"
#include "clientscript/cscr_pointer_store.h"

namespace
{
// Lower bound in the Store's ordered pointer map, retaining the insertion position on a miss.
StoreScriptPointerNode *FindPointer(const void *key, StoreScriptInsertPosition &pos)
{
	StoreScriptPointerNode *bound = store_scriptPointerMap.head;
	StoreScriptPointerNode *node = bound->parent;
	pos = {node, 0};
	while (!node->nil)
	{
		pos.parent = node;
		pos.left = (__UINTPTR_TYPE__)node->key >= (__UINTPTR_TYPE__)key;
		if (pos.left)
		{
			bound = node;
			node = node->left;
		}
		else
			node = node->right;
	}
	return bound;
}
}  // namespace

// Store only (MP 140465D00, ZM 1404669F0, name made up). Append each new pointer to the vector,
// then insert its index into the reverse map. A hit returns the existing handle under the same lock.
unsigned int Store_ScriptPointerIndex(const void *pointer)
{
	if (int error = _Mtx_lock(&store_scriptPointersMutex))
		std::_Throw_C_error(error);
	StoreScriptInsertPosition pos;
	StoreScriptPointerNode *node = FindPointer(pointer, pos);
	unsigned int index;
	if (!node->nil && node != store_scriptPointerMap.head && pointer == node->key)
		index = node->index;
	else
	{
		index = (unsigned int)(store_scriptPointersEnd - store_scriptPointers);
		if (store_scriptPointersEnd == store_scriptPointersCapacity)
			Store_GrowScriptPointers(node, store_scriptPointersEnd, &pointer);
		else
			*store_scriptPointersEnd++ = const_cast<void *>(pointer);

		node = FindPointer(pointer, pos);
		if (node->nil || (__UINTPTR_TYPE__)pointer < (__UINTPTR_TYPE__)node->key)
		{
			if (store_scriptPointerMap.size == 0x555555555555555ull)
				HttpThrowTreeSize();
			node = static_cast<StoreScriptPointerNode *>(::operator new(sizeof(StoreScriptPointerNode)));
			node->key = pointer;
			node->index = 0;
			node->left = node->parent = node->right = store_scriptPointerMap.head;
			node->color = node->nil = 0;
			XCurlInsertNode(&store_scriptPointerMap, &pos, node);
		}
		node->index = index;
	}
	_Mtx_unlock(&store_scriptPointersMutex);
	return index;
}

// Server 0048AE40 (Store MP 140129A70, ZM 14012C3A0). The two halves of the script value are
// separate arguments in the Store. Only dynamically allocated vectors own a count.
// The 16-bit object and vector counts wrap. Overflow on a string carries into its user bits (bugs.tsv B0468).
void AddRefToValue(scriptInstance_t inst, int type, unsigned int value)
{
	switch (type)
	{
	case VAR_POINTER:
		AddRefToObject(inst, value);
		break;
	case VAR_STRING:
	case VAR_ISTRING:
		SL_AddRefToString(value);
		break;
	case VAR_VECTOR:
	{
		auto *vector = (RefVector *)((char *)Store_ScriptPointer(value) - __builtin_offsetof(RefVector, vec));
		if (!vector->isPrecompiled)
			++vector->refCount;
		break;
	}
	}
}
#endif
