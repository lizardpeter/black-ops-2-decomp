// clientscript/cscr_variable.cpp, Store build, enhanced: the variable pools.
#define T6_SOURCE "clientscript/cscr_variable.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_variable.h"

#include <string.h>

// src: Store MP 14050C200, ZM 14050D390 Scr_InitVariables, with the child free list's links kept at 32 bits
// P0048 (B0140): the original cut each child entry's links to 16 bits, so its free list ended at entry 0xFFFF and the
// 0x30000 entries above it, allocated and marked free, were never used: a script instance ran out ("exceeded
// maximum number of child server script variables") at 65535 child variables. Every other user of child indices in
// the Store build already takes them at 32 bits (AllocChildVariable, the free paths, the hash buckets, the sibling
// lists), so the list now runs through all 262143 entries. Objects keep their 16-bit links: there are 0x8000.
void Scr_InitVariables(scriptInstance_t inst)
{
	scrVarGlob_t &glob = gScrVarGlob[inst];
	glob.objectVariableValue = static_cast<ObjectVariableValue *>(
		Scr_AllocVariablePool(STORE_VARIABLELIST_PARENT_SIZE * sizeof(ObjectVariableValue), 0x80));
	glob.objectVariableChildren = static_cast<ObjectVariableChildren *>(
		Scr_AllocVariablePool(STORE_VARIABLELIST_PARENT_SIZE * sizeof(ObjectVariableChildren), 0x80));
	glob.childVariableBucket = static_cast<unsigned int *>(
		Scr_AllocVariablePool(STORE_VARIABLELIST_CHILD_BUCKETS * sizeof(unsigned int), 0x80));
	glob.childVariableValue = static_cast<ChildVariableValue *>(
		Scr_AllocVariablePool(STORE_VARIABLELIST_CHILD_SIZE * sizeof(ChildVariableValue), 0x80));
	memset(glob.childVariableBucket, 0, STORE_VARIABLELIST_CHILD_BUCKETS * sizeof(unsigned int));
	gScrVarPub[inst].saveIdMap = static_cast<unsigned short *>(
		Scr_AllocVariablePool(STORE_VARIABLELIST_PARENT_SIZE * sizeof(unsigned short), 4));
	gScrVarPub[inst].saveIdMapRev = static_cast<unsigned short *>(
		Scr_AllocVariablePool(STORE_VARIABLELIST_PARENT_SIZE * sizeof(unsigned short), 4));

	ObjectVariableValue *object = glob.objectVariableValue;
	for(unsigned int i = 0; i < STORE_VARIABLELIST_PARENT_SIZE; ++i)
	{
		object[i].w.typeAndData = VAR_FREE;
		object[i].u.f.next = static_cast<unsigned short>(i + 1);
		object[i].u.f.prev = static_cast<unsigned short>(i - 1);
		glob.objectVariableChildren[i].firstChild = 0;
		glob.objectVariableChildren[i].lastChild = 0;
	}
	object[STORE_VARIABLELIST_PARENT_SIZE - 1].u.f.next = 0;
	glob.objectVariableValue[0].u.f.prev = STORE_VARIABLELIST_PARENT_SIZE - 1;

	ChildVariableValue *child = glob.childVariableValue;
	for(unsigned int i = 0; i < STORE_VARIABLELIST_CHILD_SIZE; ++i)
	{
		child[i].type = VAR_FREE;
		child[i].u.f.next = i + 1;
		child[i].u.f.prev = i - 1;
	}
	child[STORE_VARIABLELIST_CHILD_SIZE - 1].u.f.next = 0;
	glob.childVariableValue[0].u.f.prev = STORE_VARIABLELIST_CHILD_SIZE - 1;
	glob.childVariableValue[0].type = 0;
}
#endif
