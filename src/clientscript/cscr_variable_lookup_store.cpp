// clientscript/cscr_variable.cpp, Store build: child lookup, insertion and entity handles.
#define T6_SOURCE "clientscript/cscr_variable.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_internal_store.h"

namespace
{
// 00838C50  FindVariableIndexInternal2, inlined. A hit below the head moves to the front of its
// bucket. Only the hash chain moves; the parent's order is kept in the sibling links.
unsigned int FindVariableIndexInternal2(scriptInstance_t inst, unsigned int *bucket, unsigned int k)
{
	const unsigned int first = *bucket;
	if (!first)
		return 0;
	ChildVariableValue *entries = gScrVarGlob[inst].childVariableValue;
	ChildVariableValue *prev = &entries[first];
	if (prev->k == k)
	{
		__builtin_prefetch(&entries[prev->prevSibling]);
		return first;
	}
	while (unsigned int index = prev->next)
	{
		ChildVariableValue *entry = &entries[index];
		if (entry->k == k)
		{
			prev->next = entry->next;
			entry->next = first;
			*bucket = index;
			return index;
		}
		prev = entry;
	}
	return 0;
}
}  // namespace

// 00838E20  clientscript/cscr_variable.cpp:1230 (Store MP 14050C380, ZM 14050D510)
unsigned int FindVariable(scriptInstance_t inst, unsigned int parentId, unsigned int name)
{
	return FindVariableIndexInternal2(inst, VariableBucket(inst, parentId, name), VariableMatch(parentId, name));
}

// 00839710  clientscript/cscr_variable.cpp:1575 (Store MP 14050C750, ZM 14050D8E0)
unsigned int GetNewVariableIndexReverseInternal(scriptInstance_t inst, unsigned int parentId, unsigned int name)
{
	const unsigned int index = GetNewVariableIndexInternal3(inst, parentId, name, VariableBucket(inst, parentId, name),
	                                                       VariableMatch(parentId, name));
	const scrVarGlob_t &glob = gScrVarGlob[inst];
	ObjectVariableChildren &children = glob.objectVariableChildren[parentId];
	ChildVariableValue &entry = glob.childVariableValue[index];
	const unsigned int prev = children.lastChild;
	children.lastChild = index;
	entry.nextSibling = 0;
	entry.prevSibling = prev;
	if (prev)
		glob.childVariableValue[prev].nextSibling = index;
	else
	{
		children.firstChild = index;
		glob.objectVariableValue[parentId].w.typeAndData |= VAR_HAS_CHILDREN;
	}
	return index;
}

// 00839830  clientscript/cscr_variable.cpp:1601 (Store MP 14050C830, ZM 14050D9C0)
unsigned int GetVariable(scriptInstance_t inst, unsigned int parentId, unsigned int name)
{
	unsigned int *bucket = VariableBucket(inst, parentId, name);
	const unsigned int k = VariableMatch(parentId, name);
	if (unsigned int index = FindVariableIndexInternal2(inst, bucket, k))
		return index;
	return GetNewVariableIndexInternal2(inst, parentId, name, bucket, k);
}

// 0083CC70  clientscript/cscr_variable.cpp:4383 (Store MP 140510420, ZM 1405115B0)
unsigned int FindEntityId(scriptInstance_t inst, int entnum, unsigned int classnum, LocalClientNum_t localClientNum)
{
	if (localClientNum && inst == SCRIPTINSTANCE_CLIENT)
		entnum += localClientNum * ENTITIES_PER_CLIENT;
	unsigned int index = FindVariable(inst, gScrClassMap[inst][classnum].entArrayId, ArrayName(entnum));
	return index ? gScrVarGlob[inst].childVariableValue[index].u.value : 0;
}
#endif
