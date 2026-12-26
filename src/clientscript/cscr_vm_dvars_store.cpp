// clientscript/cscr_vm.cpp, Store build: truth testing and the VM's typed getdvar operations.
#define T6_SOURCE "clientscript/cscr_vm.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_internal_store.h"

#include <stdlib.h>

dvar_t *Dvar_FindMalleableVar(long hash);

// 00848980  clientscript/cscr_vm.cpp:596 (Store MP 140513540, ZM 1405146D0)
int Scr_IsTrue(scriptInstance_t inst, VariableValue *value)
{
	const int type = value->type;
	if (type == VAR_INTEGER)
		return value->u.intValue != 0;
	if (type == VAR_FLOAT)
	{
		const float x = value->u.floatValue;
		return x > 0 || x < 0;  // bugs.tsv B0479: unordered is false too
	}
	ClearValue(inst, value);
	Scr_Error(inst, va("cannot cast %s to bool", var_typename[type]));
	return 0;
}

namespace
{
bool DvarByHash(scriptInstance_t inst, VariableValue *value)
{
	if (value->type != VAR_INTEGER && value->type != VAR_HASH && value->type != VAR_STRING)
		Scr_Error(inst, va("getdvar* expecting string or hash, given %s", var_typename[value->type]));
	return value->type == VAR_INTEGER || value->type == VAR_HASH;
}

const dvar_t *NamedDvar(const VariableValue *value)
{
	return Dvar_FindVar(SL_ConvertToString(value->u.stringValue));
}

float ColorChannel(const dvar_t *dvar, int channel)
{
	unsigned char color[4];
	if (dvar->type == DVAR_TYPE_COLOR)
		memcpy(color, dvar->current.color, sizeof(color));
	else
		Dvar_StringToColor(dvar->current.string, color);
	return color[channel] * (1.0f / 255.0f);
}

void GetDvarColor(scriptInstance_t inst, VariableValue *value, int channel)
{
	float result;
	if (DvarByHash(inst, value))
	{
		const dvar_t *dvar = Dvar_FindMalleableVar((long)value->u.intValue);
		result = dvar ? ColorChannel(dvar, channel) : 1.0f;
	}
	else
	{
		result = ColorChannel(NamedDvar(value), channel);  // bugs.tsv B0480: no missing-name check
		RemoveRefToValue(inst, value->type, value->u.pointerValue);
	}
	value->u.floatValue = result;
	value->type = VAR_FLOAT;
}
}  // namespace

// 00848AF0  clientscript/cscr_vm.cpp:642 (Store MP 140513600, ZM 140514790)
void Scr_GetDvarInt(scriptInstance_t inst, VariableValue *value)
{
	int result;
	if (DvarByHash(inst, value))
		result = Dvar_GetInt(Dvar_FindMalleableVar((long)value->u.intValue));
	else
	{
		result = atoi(Dvar_GetVariantString(NamedDvar(value)));
		RemoveRefToValue(inst, value->type, value->u.pointerValue);
	}
	value->u.intValue = result;
	value->type = VAR_INTEGER;
}

// 00848B80  clientscript/cscr_vm.cpp:663 (Store MP 140513740, ZM 1405148D0)
void Scr_GetDvarFloat(scriptInstance_t inst, VariableValue *value)
{
	float result;
	if (DvarByHash(inst, value))
		result = Dvar_GetFloat(Dvar_FindMalleableVar((long)value->u.intValue));
	else
	{
		result = (float)atof(Dvar_GetVariantString(NamedDvar(value)));
		RemoveRefToValue(inst, value->type, value->u.pointerValue);
	}
	value->u.floatValue = result;
	value->type = VAR_FLOAT;
}

// 00848D70  clientscript/cscr_vm.cpp:721 (Store MP 140513A50, ZM 140514BE0)
void Scr_GetDvarColorRed(scriptInstance_t inst, VariableValue *value)
{
	GetDvarColor(inst, value, 0);
}

// 00848E10  clientscript/cscr_vm.cpp:741 (Store MP 140513BD0, ZM 140514D60)
void Scr_GetDvarColorGreen(scriptInstance_t inst, VariableValue *value)
{
	GetDvarColor(inst, value, 1);
}

// 00848EB0  clientscript/cscr_vm.cpp:761 (Store MP 140513D50, ZM 140514EE0)
void Scr_GetDvarColorBlue(scriptInstance_t inst, VariableValue *value)
{
	GetDvarColor(inst, value, 2);
}

// 00848F50  clientscript/cscr_vm.cpp:781 (Store MP 140513ED0, ZM 140515060)
void Scr_GetDvarColorAlpha(scriptInstance_t inst, VariableValue *value)
{
	GetDvarColor(inst, value, 3);
}
#endif
