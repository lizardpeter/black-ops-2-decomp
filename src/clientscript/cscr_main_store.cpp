// clientscript/cscr_main.cpp, Store build: generic script field access.
#define T6_SOURCE "clientscript/cscr_main.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_main_store.h"
#include "clientscript/cscr_stringlist.h"
#include "universal/q_shared.h"
#include "xanim/xmodel_store.h"

void Sys_Error(const char *error, ...);

namespace
{
// 00847450  clientscript/cscr_vm.cpp, inlined in the field getters
VariableValue *IncInParam(scriptInstance_t inst)
{
	Scr_ClearOutParams(inst);
	scrVmPub_t &vm = gScrVmPub[inst];
	if (vm.top == vm.maxstack)
		Sys_Error("Internal script stack overflow");
	++vm.inparamcount;
	return ++vm.top;
}
}  // namespace

// 0082DF20  clientscript/cscr_main.cpp:544 (Store MP 140504F70, ZM 140506100)
void Scr_GetGenericField(scriptInstance_t inst, unsigned char *b, fieldtype_t type, int ofs, unsigned int whichbits)
{
	switch (type)
	{
	case F_INT:
		Scr_AddInt(inst, *(int *)(b + ofs));
		break;
	case F_SHORT:
		Scr_AddInt(inst, *(short *)(b + ofs));
		break;
	case F_BYTE:
		Scr_AddInt(inst, b[ofs]);
		break;
	case F_FLOAT:
		Scr_AddFloat(inst, *(float *)(b + ofs));
		break;
	case F_LSTRING:
		Scr_AddString(inst, *(const char **)(b + ofs));
		break;
	case F_STRING:
		if (unsigned short value = *(unsigned short *)(b + ofs))
			Scr_AddConstString(inst, value);
		break;
	case F_VECTOR:
		Scr_AddVector(inst, *(vec3_t *)(b + ofs));
		break;
	case F_VECTORHACK:
	{
		vec3_t value{};
		value.y = *(float *)(b + ofs);
		Scr_AddVector(inst, value);
		break;
	}
	case F_XMODEL:
		if (const XModel *model = *(XModel **)(b + ofs))
			Scr_AddString(inst, model->name);
		else
			IncInParam(inst)->type = VAR_UNDEFINED;
		break;
	case F_BITFLAG:
		Scr_AddInt(inst, (*(unsigned int *)(b + ofs) & whichbits) != 0);
		break;
	case F_FX:
		if (const FxEffectDef *effect = *(FxEffectDef **)(b + ofs))
			Scr_AddString(inst, effect->name);
		else
		{
			IncInParam(inst)->type = VAR_STRING;
			gScrVmPub[inst].top->u.stringValue = SL_GetStringOfSize("", 0, 1);
		}
		break;
	default:
		break;
	}
}

// 0082DA10  clientscript/cscr_main.cpp:614 (Store MP 140505280, ZM 140506410)
void Scr_SetGenericField(scriptInstance_t inst, unsigned char *b, fieldtype_t type, int ofs, unsigned int whichbits)
{
	switch (type)
	{
	case F_INT:
		*(int *)(b + ofs) = Scr_GetInt(inst, 0);
		break;
	// These two read the server stack even for client fields (bugs.tsv B0469).
	case F_SHORT:
		*(short *)(b + ofs) = (short)Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
		break;
	case F_BYTE:
		b[ofs] = (unsigned char)Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
		break;
	case F_FLOAT:
		*(float *)(b + ofs) = Scr_GetFloat(inst, 0);
		break;
	case F_STRING:
	{
		const scrVmPub_t &vm = gScrVmPub[inst];
		unsigned int id = vm.outparamcount && vm.top->type == VAR_UNDEFINED ? 0 : Scr_GetConstString(inst, 0);
		Scr_SetString((unsigned short *)(b + ofs), id);
		break;
	}
	case F_VECTOR:
	case F_VECTORHACK:
	{
		vec3_t value;
		Scr_GetVector(inst, 0, value);
		if (type == F_VECTOR)
			*(vec3_t *)(b + ofs) = value;
		else
			*(float *)(b + ofs) = value.y;
		break;
	}
	case F_BITFLAG:
		if (Scr_GetInt(inst, 0))
			*(unsigned int *)(b + ofs) |= whichbits;
		else
			*(unsigned int *)(b + ofs) &= ~whichbits;
		break;
	default:
		break;
	}
}
#endif
