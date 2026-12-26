// Script array keys shared by child removal and script enumeration.
#pragma once
#ifdef T6_STORE
#include "clientscript/cscr_internal_store.h"

inline unsigned int ChildName(const ChildVariableValue *entry)
{
	return (unsigned int)(unsigned short)entry->k << VAR_NAME_LOW_SHIFT | entry->name_lo;
}

inline VariableValue Scr_GetArrayIndexValue(unsigned int name)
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

unsigned int Scr_FindArrayIndex2(scriptInstance_t inst, unsigned int parentId, VariableValue *value);
void Scr_AddArrayKeys(scriptInstance_t inst, unsigned int parentId);
void Scr_AddFirstArrayKey(scriptInstance_t inst, unsigned int parentId);
void Scr_AddNextArrayKey(scriptInstance_t inst, unsigned int parentId, VariableValue *value);
void Scr_AddLastArrayKey(scriptInstance_t inst, unsigned int parentId);
void Scr_AddPrevArrayKey(scriptInstance_t inst, unsigned int parentId, VariableValue *value);
#endif
