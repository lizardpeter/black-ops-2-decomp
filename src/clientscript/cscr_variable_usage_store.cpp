// clientscript/cscr_variable.cpp: thread dump ordering, usage accounting and persistent script values.
#define T6_SOURCE "clientscript/cscr_variable.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_variable_usage_store.h"

// 008385E0  clientscript/cscr_variable.cpp:492 (14050BAA0). Compare full positions, but return
// their difference truncated to 32 bits even on x64 (B0482).
int ThreadInfoCompare(const void *info1, const void *info2)
{
	const auto *a = (const ThreadDebugInfo *)info1;
	const auto *b = (const ThreadDebugInfo *)info2;
	for (int i = 0; i < a->posSize && i < b->posSize; ++i)
		if (a->pos[i] != b->pos[i])
			return (int)((__UINTPTR_TYPE__)a->pos[i] - (__UINTPTR_TYPE__)b->pos[i]);
	return a->posSize - b->posSize;
}

// 0083DF50  clientscript/cscr_variable.cpp:5088 (140511910). One object and two entries per endon.
float Scr_GetEndonUsage(scriptInstance_t inst, unsigned int parentId)
{
	const unsigned int index = FindVariable(inst, gScrVarPub[inst].pauseArrayId, OBJECT_KEY_BASE + parentId);
	if (!index)
		return 0.0f;
	const scrVarGlob_t *g = &gScrVarGlob[inst];
	const unsigned int id = g->childVariableValue[index].u.value;
	float usage = 1.0f;
	for (unsigned int child = g->objectVariableChildren[id].firstChild; child; child = g->childVariableValue[child].nextSibling)
		usage += 2.0f;
	return usage;
}

// 008427C0  clientscript/cscr_variable.cpp:5104 (1405119B0). Count each object once and divide
// its contribution to the parent by the number of references to it.
float Scr_GetObjectUsage(scriptInstance_t inst, bitarray<STORE_VARIABLELIST_PARENT_SIZE> &visitBits, unsigned int parentId)
{
	if (visitBits.testBit(parentId))
		return 0.0f;
	visitBits.setBit(parentId);
	const scrVarGlob_t *g = &gScrVarGlob[inst];
	float usage = 1.0f;
	for (unsigned int id = g->objectVariableChildren[parentId].firstChild; id; id = g->childVariableValue[id].nextSibling)
	{
		float childUsage = 0.0f;
		const ChildVariableValue *child = &g->childVariableValue[id];
		if (child->type == VAR_POINTER)
		{
			const unsigned int objectId = child->u.value;
			const ObjectVariableValue *object = &g->objectVariableValue[objectId];
			const unsigned int type = object->w.typeAndData & VAR_MASK;
			if (type == VAR_OBJECT || type == VAR_ARRAY)
				childUsage = Scr_GetObjectUsage(inst, visitBits, objectId) / (object->u.f.prev + 1.0f);
		}
		usage += childUsage + 1.0f;
	}
	return usage;
}

// 0083E620  clientscript/cscr_variable.cpp:5399 (1405120A0). Only arrays survive as pointers
// in the game variable. Removing a child can change the list, so restart at the first sibling.
int Scr_MakeValuePrimitive(scriptInstance_t inst, unsigned int parentId)
{
	const scrVarGlob_t *g = &gScrVarGlob[inst];
	if ((g->objectVariableValue[parentId].w.typeAndData & VAR_MASK) != VAR_ARRAY)
		return 0;
	unsigned int id = g->objectVariableChildren[parentId].firstChild;
	while (id)
	{
		const ChildVariableValue *entry = &g->childVariableValue[id];
		const unsigned int name = ChildName(entry);
		if ((entry->type == VAR_POINTER && !Scr_MakeValuePrimitive(inst, entry->u.value)) ||
		    (entry->type >= VAR_CODEPOS && entry->type <= VAR_ANIMATION))
		{
			RemoveVariable(inst, parentId, name);
			id = g->objectVariableChildren[parentId].firstChild;
		}
		else
		{
			id = g->childVariableValue[id].nextSibling;
		}
	}
	return 1;
}
#endif
