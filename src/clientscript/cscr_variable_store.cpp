// clientscript/cscr_variable.cpp, Store build (t6mp_msstore; ZM shares the source): the variable pools.
#define T6_SOURCE "clientscript/cscr_variable.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_variable.h"

#include <string.h>

// 00838830  clientscript/cscr_variable.cpp:1031 (Store MP 14050C200, ZM 14050D390)
// The pools and their free lists. Entry 0 of each pool is the list's head: its next is the first free entry, its
// prev the last. The Store made child indices 32 bits and the pool 0x40000 entries, but builds the child free list
// with 16-bit links: entry i's next is (i + 1) & 0xFFFF, so the list runs 0, 1, ..., 0xFFFF and back to the head,
// and the 0x30000 entries above it, marked free, are never handed out. A script instance has 65535 child variables,
// not 262143 (bugs.tsv B0140). The server has no debug pools or object counts to set here; the Store keeps neither.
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
		// bugs.tsv B0140: the links are cut to 16 bits
		child[i].u.f.next = static_cast<unsigned short>(i + 1);
		child[i].u.f.prev = static_cast<unsigned short>(i - 1);
	}
	child[STORE_VARIABLELIST_CHILD_SIZE - 1].u.f.next = 0;
	glob.childVariableValue[0].u.f.prev = static_cast<unsigned short>(STORE_VARIABLELIST_CHILD_SIZE - 1);
	glob.childVariableValue[0].type = 0;
}
#endif
