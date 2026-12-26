// clientscript/cscr_variable.cpp: equality of script operands.
#define T6_SOURCE "clientscript/cscr_variable.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_compare_store.h"

// 00840CE0  clientscript/cscr_variable.cpp:3689 (14050E260). The two references are consumed
// and the first value gets the result. NaN compares equal in the floating paths (B0484).
void Scr_EvalEquality(scriptInstance_t inst, VariableValue *value1, VariableValue *value2)
{
	if (value1->type != value2->type)
		Scr_CastWeakerPair2(inst, value1, value2, value1->type, value2->type);
	bool equal;
	switch (value1->type)
	{
	case VAR_UNDEFINED:
		value1->type = VAR_INTEGER;
		equal = true;
		break;
	case VAR_INTEGER:
	case VAR_ANIMATION:
		value1->type = VAR_INTEGER;
		equal = value1->u.intValue == value2->u.intValue;
		break;
	case VAR_FLOAT:
	{
		value1->type = VAR_INTEGER;
		const float difference = value1->u.floatValue - value2->u.floatValue;
		equal = !(difference >= 0.000001f || difference <= -0.000001f);
		break;
	}
	case VAR_STRING:
	case VAR_ISTRING:
		value1->type = VAR_INTEGER;
		equal = value1->u.stringValue == value2->u.stringValue;
		SL_RemoveRefToString(value1->u.stringValue);
		SL_RemoveRefToString(value2->u.stringValue);
		break;
	case VAR_VECTOR:
		value1->type = VAR_INTEGER;
		equal = true;
		for (int i = 0; i < 3; ++i)
		{
			const float *a = (const float *)Store_ScriptPointer(value1->u.pointerValue);
			const float *b = (const float *)Store_ScriptPointer(value2->u.pointerValue);
			if (a[i] < b[i] || a[i] > b[i])
			{
				equal = false;
				break;
			}
		}
		RemoveRefToVector((const float *)Store_ScriptPointer(value1->u.pointerValue));
		RemoveRefToVector((const float *)Store_ScriptPointer(value2->u.pointerValue));
		break;
	case VAR_POINTER:
	{
		const ObjectVariableValue *objects = gScrVarGlob[inst].objectVariableValue;
		if (((objects[value1->u.pointerValue].w.typeAndData & VAR_MASK) == VAR_ARRAY ||
		     (objects[value2->u.pointerValue].w.typeAndData & VAR_MASK) == VAR_ARRAY) &&
		    !gScrVarPub[inst].evaluate)
		{
			Scr_UnmatchingTypesError(inst, value1, value2);
			return;
		}
		value1->type = VAR_INTEGER;
		equal = value1->u.pointerValue == value2->u.pointerValue;
		Scr_FreeThread(inst, (unsigned short)value1->u.pointerValue);
		Scr_FreeThread(inst, (unsigned short)value2->u.pointerValue);
		break;
	}
	case VAR_FUNCTION:
	{
		value1->type = VAR_INTEGER;
		const void *a = Store_ScriptPointer(value1->u.pointerValue);
		equal = a == Store_ScriptPointer(value2->u.pointerValue);
		break;
	}
	default:
		Scr_UnmatchingTypesError(inst, value1, value2);
		return;
	}
	value1->u.intValue = equal;
}
#endif
