// universal/com_expressions.h: the menu expression evaluator's operand stack (universal/com_expressions_eval.cpp).
// Layout from the server PDB (analysis/CoDMPServer_PC/pdb/types.h), at the x64 offsets the Store build uses
// (GetSelfGamertag 140451730: 0xA8 per list, numOperandLists at 0x2760).
#pragma once
#include "qcommon/qcommon.h"

struct dvar_t;

enum expDataType : int
{
	VAL_INT = 0,
	VAL_FLOAT = 1,
	VAL_STRING = 2,
	VAL_ADDRESS = 3,
	VAL_DVAR = 4,
};

union operandInternalDataUnion
{
	int intVal;
	float floatVal;
	const char *string;
	const dvar_t *dvar;
};

struct Operand
{
	expDataType dataType;
	operandInternalDataUnion internals;
};

struct OperandList
{
	Operand operands[10];
	int operandCount;
};

struct OperandStack
{
	OperandList stack[60];
	int numOperandLists;
};

#ifdef T6_STORE
static_assert(sizeof(Operand) == 0x10 && __builtin_offsetof(Operand, internals) == 8, "Operand (x64)");
static_assert(sizeof(OperandList) == 0xA8 && __builtin_offsetof(OperandList, operandCount) == 0xA0, "OperandList (x64)");
static_assert(__builtin_offsetof(OperandStack, numOperandLists) == 0x2760, "OperandStack (x64)");
#else
static_assert(sizeof(OperandList) == 0x54 && __builtin_offsetof(OperandStack, numOperandLists) == 0x13B0, "OperandStack");
#endif

void GetSelfGamertag(LocalClientNum_t localClientNum, itemDef_s *item, OperandStack *dataStack);
