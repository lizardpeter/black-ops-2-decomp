// clientscript/cscr_variable.cpp: operand coercion and comparisons.
#pragma once
#ifdef T6_STORE
#include "clientscript/cscr_internal_store.h"

void Scr_UnmatchingTypesError(scriptInstance_t inst, VariableValue *value1, VariableValue *value2);
void Scr_CastWeakerPair2(scriptInstance_t inst, VariableValue *value1, VariableValue *value2, int type1, int type2);
void Scr_EvalLess(scriptInstance_t inst, VariableValue *value1, VariableValue *value2);
void Scr_EvalGreater(scriptInstance_t inst, VariableValue *value1, VariableValue *value2);
void Scr_EvalEquality(scriptInstance_t inst, VariableValue *value1, VariableValue *value2);
#endif
