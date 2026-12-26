// clientscript/cscr_variable.cpp, Store build: script array key lookup and iteration.
#define T6_SOURCE "clientscript/cscr_variable.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_array_store.h"

void Sys_Error(const char *error, ...);

// 0083CFC0  clientscript/cscr_variable.cpp:4488 (Store MP 1405107A0, ZM 140511930)
unsigned int Scr_FindArrayIndex2(scriptInstance_t inst, unsigned int parentId, VariableValue *value)
{
	if (value->type == VAR_INTEGER)
	{
		if (value->u.pointerValue + 0x7E8000u <= 0xFE7FFFu)
			return FindVariable(inst, parentId, ArrayName(value->u.intValue));
		Scr_ParamError(inst, 1, va("array index %d out of range", value->u.intValue));
	}
	else if (value->type == VAR_STRING)
		return FindVariable(inst, parentId, value->u.stringValue);
	else
		Scr_ParamError(inst, 1, va("%s is not an array index", var_typename[value->type]));
	return 0;
}

// 0083D140  clientscript/cscr_variable.cpp:4825 (Store MP 140511290, ZM 140512420)
void Scr_AddArrayKeys(scriptInstance_t inst, unsigned int parentId)
{
	Scr_MakeArray(inst);
	const scrVarGlob_t &g = gScrVarGlob[inst];
	for (unsigned int id = g.objectVariableChildren[parentId].firstChild; id; id = g.childVariableValue[id].nextSibling)
	{
		const VariableValue key = Scr_GetArrayIndexValue(ChildName(&g.childVariableValue[id]));
		if (key.type == VAR_STRING)
			Scr_AddConstString(inst, key.u.stringValue);
		else if (key.type == VAR_INTEGER)
			Scr_AddInt(inst, key.u.intValue);
		Scr_AddArray(inst);  // bugs.tsv B0478: even for a pointer key, with no value pushed
	}
}

namespace
{
void PushKey(scriptInstance_t inst, unsigned int id)
{
	if (!id)
		return;
	const VariableValue key = Scr_GetArrayIndexValue(ChildName(&gScrVarGlob[inst].childVariableValue[id]));
	Scr_ClearOutParams(inst);
	scrVmPub_t &vm = gScrVmPub[inst];
	if (vm.top == vm.maxstack)
		Sys_Error("Internal script stack overflow");
	++vm.inparamcount;
	++vm.top;
	AddRefToValue(inst, key.type, key.u.pointerValue);
	*vm.top = key;
}

unsigned int FindKey(scriptInstance_t inst, unsigned int parentId, VariableValue *value)
{
	const unsigned int id = Scr_FindArrayIndex2(inst, parentId, value);
	if (!id)
		Scr_ParamError(inst, 1, "not an array key");
	return id;
}
}  // namespace

// New entries are prepended. Iteration starts with the oldest entry, at the tail of the sibling list.
// 0083D4D0  clientscript/cscr_variable.cpp:4896 (Store MP 140511450, ZM 1405125E0)
void Scr_AddFirstArrayKey(scriptInstance_t inst, unsigned int parentId)
{
	PushKey(inst, gScrVarGlob[inst].objectVariableChildren[parentId].lastChild);
}

// 0083D5C0  clientscript/cscr_variable.cpp:4913 (Store MP 140511560, ZM 1405126F0)
void Scr_AddNextArrayKey(scriptInstance_t inst, unsigned int parentId, VariableValue *value)
{
	const unsigned int index = FindKey(inst, parentId, value);
	PushKey(inst, gScrVarGlob[inst].childVariableValue[index].prevSibling);
}

// 0083D6D0  clientscript/cscr_variable.cpp:4933 (Store MP 1405116B0, ZM 140512840)
void Scr_AddLastArrayKey(scriptInstance_t inst, unsigned int parentId)
{
	PushKey(inst, gScrVarGlob[inst].objectVariableChildren[parentId].firstChild);
}

// 0083D7C0  clientscript/cscr_variable.cpp:4950 (Store MP 1405117C0, ZM 140512950)
void Scr_AddPrevArrayKey(scriptInstance_t inst, unsigned int parentId, VariableValue *value)
{
	const unsigned int index = FindKey(inst, parentId, value);
	PushKey(inst, gScrVarGlob[inst].childVariableValue[index].nextSibling);
}
#endif
