// universal/com_expressions_eval.cpp, Store build: what the expression functions share. The server keeps these helpers
// out of line; the Store inlines all but GetOperandList, GetTempString and the two reporters.
#pragma once
#ifdef T6_STORE
#include <stdlib.h>

#include "client/client.h"
#include "t6_static.h"
#include "ui/ui_shared.h"
#include "universal/com_expressions.h"
#include "universal/q_shared.h"

// A compiled expression: constants to push and functions to call, up to an RPN_END
enum
{
	RPN_CONSTANT = 0,
	RPN_CMD_IDX = 1,  // data.intVal: which function, turned into RPN_CMD when it first runs
	RPN_CMD = 2,
	RPN_END = 3,
};
typedef void (*OperatorFunction)(LocalClientNum_t localClientNum, itemDef_s *item, OperandStack *dataStack);
union expressionRpnDataUnion
{
	Operand constant;
	OperatorFunction cmd;
	int cmdIdx;
};
struct expressionRpn
{
	int type;
	expressionRpnDataUnion data;
};
static_assert(sizeof(expressionRpn) == 0x18 && __builtin_offsetof(expressionRpn, data) == 8, "expressionRpn (Store)");

void Expression_Error(const char *str, ...);
void Expression_Warn(const char *str, ...);
bool GetOperandList(OperandStack *dataStack, OperandList *list);
char *GetTempString();

// 00747AA0  com_expressions_eval.cpp:172 (without its address argument, which nothing here uses). An empty stack is
// left with one list on it, and a list of any other length stays: the function's result goes on top of it.
static inline bool GetOperand(OperandStack *dataStack, Operand *data)
{
	if (dataStack->numOperandLists < 1)
	{
		Expression_Error(" Invalid operation - missing parameter inside function or parenthesis\n");
		dataStack->numOperandLists = 1;
		dataStack->stack[0].operandCount = 1;
		*data = dataStack->stack[0].operands[0];
		data->dataType = VAL_INT;
		data->internals.intVal = 0;
		return false;
	}
	const OperandList *list = &dataStack->stack[dataStack->numOperandLists - 1];
	if (list->operandCount != 1)
	{
		Expression_Error(" Invalid operand count - expected to find one operand but instead found %i\n",
		                 list->operandCount);
		data->dataType = VAL_INT;
		data->internals.intVal = 0;
		return false;
	}
	*data = list->operands[0];
	--dataStack->numOperandLists;
	return true;
}

// 00742860  com_expressions_eval.cpp:243, inlined: one result, whole (its padding with it)
static inline void AddOperandToStack(OperandStack *dataStack, const Operand *data)
{
	dataStack->stack[dataStack->numOperandLists].operands[0] = *data;
	dataStack->stack[dataStack->numOperandLists].operandCount = 1;
	dataStack->stack[dataStack->numOperandLists].operands[1].dataType = VAL_INT;
	++dataStack->numOperandLists;
}

// 00742B40  com_expressions_eval.cpp:406, inlined
static inline int GetSourceInt(const Operand *source)
{
	if (source->dataType == VAL_FLOAT)
		return (int)source->internals.floatVal;
	if (source->dataType == VAL_INT)
		return source->internals.intVal;
	return atoi(source->internals.string);
}

// 00742AE0  com_expressions_eval.cpp:395, inlined
static inline float GetSourceFloat(const Operand *source)
{
	if (source->dataType == VAL_FLOAT)
		return source->internals.floatVal;
	if (source->dataType == VAL_INT)
		return (float)source->internals.intVal;
	return (float)atof(source->internals.string);
}

// 00742900  com_expressions_eval.cpp:302, inlined: a number as text, in the next temporary buffer
static inline const char *GetSourceString(const Operand *operand)
{
	if (operand->dataType == VAL_STRING)
		return operand->internals.string;
	char *result = GetTempString();
	if (operand->dataType == VAL_INT)
		I_itoa(operand->internals.intVal, result, 0x100);  // the Store's doesn't read the size
	else if (operand->dataType == VAL_FLOAT)
		Com_sprintf(result, 0x100, "%f", (double)operand->internals.floatVal);
	return result;
}

// 007429B0  com_expressions_eval.cpp:329, inlined
static inline void StringCopyZ(char *dest, const char *src, int destsize)
{
	if (!dest)
		return;
	char *end = dest + destsize - 1;
	if (src)
		for (; *src && dest != end; ++src)
			*dest++ = *src;
	*dest = 0;
}

// 00742C00  com_expressions_eval.cpp:427, inlined
static inline const char *GetNameForValueType(expDataType valueType)
{
	switch (valueType)
	{
	case VAL_INT:
		return "Int";
	case VAL_FLOAT:
		return "Float";
	case VAL_STRING:
		return "String";
	default:
		return "";
	}
}
#endif
