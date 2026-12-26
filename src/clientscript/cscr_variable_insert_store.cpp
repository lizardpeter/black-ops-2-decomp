// clientscript/cscr_variable.cpp: the persistent game array and insertion into numeric arrays.
#define T6_SOURCE "clientscript/cscr_variable.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_variable_insert_store.h"

// 0083E8C0  clientscript/cscr_variable.cpp:5458 (1405121E0)
void Scr_AllocGameVariable(scriptInstance_t inst)
{
	if (gScrVarPub[inst].gameId)
		return;
	unsigned int id;
	ChildVariableValue *entry = AllocChildVariable(inst, id);
	entry->type = VAR_UNDEFINED;
	entry->k &= 0xFFFF;
	gScrVarPub[inst].gameId = id;
	unsigned int arrayId;
	ObjectVariableValue *array = AllocVariable(inst, arrayId);
	array->w.typeAndData = VAR_ARRAY;
	array->u.f.prev = array->u.f.next = 0;
	entry = &gScrVarGlob[inst].childVariableValue[id];
	RemoveRefToValue(inst, entry->type, entry->u.value);
	entry->u.value = arrayId;
	entry->type = VAR_POINTER;
}

// 0083F370  clientscript/cscr_variable.cpp:5692 (140512290). The new highest key is linked
// first. Move each value to that of the preceding sibling until reaching the insertion point.
void ArrayInsertVariable(scriptInstance_t inst, unsigned int arrayId, unsigned int index, VariableValue *value)
{
	const scrVarGlob_t *g = &gScrVarGlob[inst];
	const unsigned int size = g->objectVariableValue[arrayId].u.f.next;
	AddRefToValue(inst, value->type, value->u.pointerValue);
	const unsigned int name = ArrayName(size);
	unsigned int id = GetNewVariableIndexInternal2(inst, arrayId, name, VariableBucket(inst, arrayId, name),
	                                             VariableMatch(arrayId, name));
	if (index >= size)
	{
		g->childVariableValue[id].type = (unsigned char)value->type;
		g->childVariableValue[id].u.value = value->u.pointerValue;
		return;
	}
	g->childVariableValue[id].u.value = 0;
	g->childVariableValue[id].type = VAR_UNDEFINED;
	VariableValue key;
	key.type = VAR_INTEGER;
	key.u.pointerValue = index;
	const unsigned int target = Scr_FindArrayIndex(inst, arrayId, &key);
	while (id != target)
	{
		ChildVariableValue *entry = &g->childVariableValue[id];
		ChildVariableValue *next = &g->childVariableValue[entry->nextSibling];
		entry->type = next->type;
		entry->u = next->u;
		next->type = VAR_UNDEFINED;
		id = entry->nextSibling;
	}
	const VariableValue replacement = *value;
	ChildVariableValue *entry = &g->childVariableValue[id];
	RemoveRefToValue(inst, entry->type, entry->u.value);
	entry->type = (unsigned char)replacement.type;
	entry->u.value = replacement.u.pointerValue;
}
#endif
