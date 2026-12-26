// clientscript/cscr_variable.cpp, Store build: unlink children from the hash table and sibling list.
#define T6_SOURCE "clientscript/cscr_variable.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_internal_store.h"

// Server 0048AEA0 (Store MP 140129C40, ZM 14012C570): the pointer overload reads the whole value.
void RemoveRefToValue(scriptInstance_t inst, VariableValue *value)
{
	RemoveRefToValue(inst, value->type, value->u.pointerValue);
}

namespace
{
unsigned int ChildName(const ChildVariableValue *entry)
{
	return (unsigned int)(unsigned short)entry->k << VAR_NAME_LOW_SHIFT | entry->name_lo;
}

VariableValue Scr_GetArrayIndexValue(unsigned int name)
{
	VariableValue key;
	if (name < 0x10000)
	{
		key.type = VAR_STRING;
		key.u.stringValue = name;
	}
	else if (name < 0x18000)
	{
		key.type = VAR_POINTER;
		key.u.pointerValue = name - 0x10000;
	}
	else
	{
		key.type = VAR_INTEGER;
		key.u.intValue = (int)name - MAX_ARRAYINDEX;
	}
	return key;
}
}  // namespace

// 00839940  clientscript/cscr_variable.cpp:1629 (Store MP 14050C920, ZM 14050DAB0)
void FreeChildValuePart1(scriptInstance_t inst, ChildVariableValue *entry, unsigned int index,
                         ObjectVariableValue *parent)
{
	if ((parent->w.typeAndData & VAR_MASK) == VAR_ARRAY)
	{
		--parent->u.f.next;
		VariableValue key = Scr_GetArrayIndexValue(ChildName(entry));
		RemoveRefToValue(inst, &key);
	}
	unsigned int *link = VariableBucket(inst, entry->k >> 16, ChildName(entry));
	// The server asserts that it hasn't reached the end of the chain here (bugs.tsv B0467).
	while (*link != index)
		link = &gScrVarGlob[inst].childVariableValue[*link].next;
	*link = entry->next;
}

// 00839C70  clientscript/cscr_variable.cpp:1771 (Store MP 14050CAB0, ZM 14050DC40)
void RemoveVariableValue(scriptInstance_t inst, unsigned int parentId, unsigned int index)
{
	const scrVarGlob_t &glob = gScrVarGlob[inst];
	ChildVariableValue *entry = &glob.childVariableValue[index];
	FreeChildValuePart1(inst, entry, index, &glob.objectVariableValue[parentId]);
	const unsigned int next = entry->nextSibling;
	const unsigned int prev = entry->prevSibling;
	if (next)
		glob.childVariableValue[next].prevSibling = prev;
	else
		glob.objectVariableChildren[parentId].lastChild = prev;
	if (prev)
		glob.childVariableValue[prev].nextSibling = next;
	else
	{
		glob.objectVariableChildren[parentId].firstChild = next;
		if (!next)
			glob.objectVariableValue[parentId].w.typeAndData &= ~VAR_HAS_CHILDREN;
	}
	FreeChildValue(inst, entry, index);
}

// 00839DE0  clientscript/cscr_variable.cpp:1797 (Store MP 14050CBB0, ZM 14050DD40)
void ClearObjectInternal(scriptInstance_t inst, unsigned int parentId)
{
	const scrVarGlob_t &glob = gScrVarGlob[inst];
	ObjectVariableValue *parent = &glob.objectVariableValue[parentId];
	ObjectVariableChildren &children = glob.objectVariableChildren[parentId];
	unsigned int index = children.firstChild;
	if (!index)
		return;
	children.firstChild = children.lastChild = 0;
	parent->w.typeAndData &= ~VAR_HAS_CHILDREN;
	do
	{
		ChildVariableValue *entry = &glob.childVariableValue[index];
		const unsigned int next = entry->nextSibling;
		FreeChildValuePart1(inst, entry, index, parent);
		FreeChildValue(inst, entry, index);
		index = next;
	} while (index);
}

// 0083FD80  clientscript/cscr_variable.cpp:1840 (Store MP 14050CCA0, ZM 14050DE30)
void ClearObject(scriptInstance_t inst, unsigned int parentId)
{
	AddRefToObject(inst, parentId);
	ClearObjectInternal(inst, parentId);

	// RemoveRefToEmptyObject, inlined. Releasing the children may have dropped a reference to their parent.
	ObjectVariableValue *objects = gScrVarGlob[inst].objectVariableValue;
	ObjectVariableValue &parent = objects[parentId];
	if (parent.u.f.prev)
	{
		--parent.u.f.prev;
		return;
	}
	parent.w.typeAndData = VAR_FREE;
	const unsigned short next = objects[0].u.f.next;
	parent.u.f.next = next;
	parent.u.f.prev = 0;
	objects[next].u.f.prev = (unsigned short)parentId;
	objects[0].u.f.next = (unsigned short)parentId;
}
#endif
