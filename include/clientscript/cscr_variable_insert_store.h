// clientscript/cscr_variable.cpp: persistent game variable and array insertion.
#pragma once
#ifdef T6_STORE
#include "clientscript/cscr_internal_store.h"
ChildVariableValue *AllocChildVariable(scriptInstance_t inst, unsigned int &index);
unsigned int Scr_FindArrayIndex(scriptInstance_t inst, unsigned int parentId, VariableValue *value);
void Scr_AllocGameVariable(scriptInstance_t inst);
void ArrayInsertVariable(scriptInstance_t inst, unsigned int arrayId, unsigned int index, VariableValue *value);
#endif
