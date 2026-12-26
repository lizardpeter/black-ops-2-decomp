// clientscript/cscr_variable.cpp: mixed operand types and strict ordering in the Store interpreter.
#define T6_SOURCE "clientscript/cscr_variable.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_compare_store.h"

// 00840900  clientscript/cscr_variable.cpp:3450 (14050DBE0)
void Scr_CastWeakerPair2(scriptInstance_t inst, VariableValue *value1, VariableValue *value2, int type1, int type2)
{
	if (type1 == VAR_FLOAT && type2 == VAR_INTEGER)
	{
		value2->u.floatValue = (float)value2->u.intValue;
		value2->type = VAR_FLOAT;
	}
	else if (type1 == VAR_INTEGER && type2 == VAR_FLOAT)
	{
		value1->u.floatValue = (float)value1->u.intValue;
		value1->type = VAR_FLOAT;
	}
	else if ((type1 == VAR_VECTOR && (type2 == VAR_INTEGER || type2 == VAR_FLOAT)) ||
	         (type2 == VAR_VECTOR && (type1 == VAR_INTEGER || type1 == VAR_FLOAT)))
	{
		VariableValue *scalar = type1 == VAR_VECTOR ? value2 : value1;
		const float number = scalar->type == VAR_INTEGER ? (float)scalar->u.intValue : scalar->u.floatValue;
		const float vec[3] = {number, number, number};
		scalar->u.pointerValue = Scr_AllocVector(vec);
		scalar->type = VAR_VECTOR;
	}
	else
	{
		Scr_UnmatchingTypesError(inst, value1, value2);
	}
}

namespace
{
void Compare(scriptInstance_t inst, VariableValue *left, VariableValue *right, bool greater)
{
	if (left->type != right->type)
		Scr_CastWeakerPair2(inst, left, right, left->type, right->type);
	switch (left->type)
	{
	case VAR_INTEGER:
		left->u.intValue = greater ? left->u.intValue > right->u.intValue : left->u.intValue < right->u.intValue;
		break;
	case VAR_FLOAT:
		// comiss/setb includes unordered operands for both directions (B0483).
		left->type = VAR_INTEGER;
		left->u.intValue = greater ? !(left->u.floatValue <= right->u.floatValue) :
		                            !(left->u.floatValue >= right->u.floatValue);
		break;
	case VAR_STRING:
	case VAR_ISTRING:
	{
		left->type = VAR_INTEGER;
		const int cmp = I_strcmp(SL_ConvertToString(left->u.stringValue), SL_ConvertToString(right->u.stringValue));
		SL_RemoveRefToString(left->u.stringValue);
		SL_RemoveRefToString(right->u.stringValue);
		left->u.intValue = greater ? cmp > 0 : cmp < 0;
		break;
	}
	default:
		Scr_UnmatchingTypesError(inst, left, right);
		break;
	}
}
}  // namespace

// 00840F60  clientscript/cscr_variable.cpp:3767 (14050E7B0)
void Scr_EvalLess(scriptInstance_t inst, VariableValue *value1, VariableValue *value2)
{
	Compare(inst, value1, value2, false);
}

// 008410D0  clientscript/cscr_variable.cpp:3813 (14050E9C0)
void Scr_EvalGreater(scriptInstance_t inst, VariableValue *value1, VariableValue *value2)
{
	Compare(inst, value1, value2, true);
}
#endif
