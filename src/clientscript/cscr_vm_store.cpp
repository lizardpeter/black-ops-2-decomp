// clientscript/cscr_vm.cpp, Store build: what script commands read their arguments and return their values through.
#define T6_SOURCE "clientscript/cscr_vm.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_memorytree.h"
#include "clientscript/cscr_stringlist.h"
#include "clientscript/cscr_vm.h"
#include "scr_const.h"
#include "universal/q_shared.h"

#include <string.h>

void Sys_Error(const char *error, ...);
void RemoveRefToValue(scriptInstance_t inst, int type, unsigned int value);
void FreeChildValue(scriptInstance_t inst, ChildVariableValue *value, unsigned int id);

namespace {

// name made up: the argument, or null when the command was given fewer (the caller then reports it)
VariableValue *GetArgument(scriptInstance_t inst, unsigned int index)
{
	return index < gScrVmPub[inst].outparamcount ? gScrVmPub[inst].top - index : nullptr;
}

// name made up: the error every argument function ends with
void MissingArgument(scriptInstance_t inst, unsigned int index)
{
	Scr_Error(inst, va("parameter %d does not exist", index + 1));
}

// 00847450  clientscript/cscr_vm.cpp (inlined, without its asserts): room for one more returned value
VariableValue *IncInParam(scriptInstance_t inst)
{
	Scr_ClearOutParams(inst);
	scrVmPub_t *vm = &gScrVmPub[inst];
	if (vm->top == vm->maxstack)
		Sys_Error("Internal script stack overflow");
	++vm->inparamcount;
	return ++vm->top;
}

} // namespace

// 008443A0  clientscript/cscr_vm.cpp:356 (Store MP 140512F60, with Scr_ShutdownVariables inlined)
void Scr_Shutdown(scriptInstance_t inst)
{
	scrVarPub_t *pub = &gScrVarPub[inst];
	if (!pub->bInited)
		return;
	pub->bInited = false;
	if (pub->tempVariable)
	{
		FreeChildValue(inst, &gScrVarGlob[inst].childVariableValue[pub->tempVariable], pub->tempVariable);
		pub->tempVariable = 0;
	}
	if (pub->gameId)
	{
		FreeChildValue(inst, &gScrVarGlob[inst].childVariableValue[pub->gameId], pub->gameId);
		pub->gameId = 0;
	}
}

// 008445C0  clientscript/cscr_vm.cpp (Store MP 140513100): the arguments go once the command returns something
void Scr_ClearOutParams(scriptInstance_t inst)
{
	scrVmPub_t *vm = &gScrVmPub[inst];
	unsigned int count = vm->outparamcount;
	if (!count)
		return;
	VariableValue *value = vm->top;
	vm->outparamcount = 0;
	vm->top -= count;
	for (; count; --count, --value)
		RemoveRefToValue(inst, value->type, value->u.pointerValue);
}

// 00853700  clientscript/cscr_vm.cpp:495 (Store MP 140513230)
int Scr_GetTeam(scriptInstance_t inst, unsigned int index)
{
	unsigned short team = Scr_GetConstString(inst, index);
	if (team == scr_const.axis)
		return 2;
	if (team == scr_const.allies)
		return 1;
	if (team == scr_const.team3)
		return 3;
	if (team == scr_const.team4)
		return 4;
	if (team == scr_const.team5)
		return 5;
	if (team == scr_const.team6)
		return 6;
	if (team == scr_const.team7)
		return 7;
	if (team == scr_const.team8)
		return 8;
	if (team == scr_const.neutral)
		return 0;
	if (team == scr_const.spectator)
		return 9;
	if (team != scr_const.none && team != scr_const.free)
	{
		Scr_Error(inst, va("'%s' is an illegal team string. Must be allies, axis, team3, team4, team5, team6, team7, "
		                   "team8, none, or spectator.", SL_ConvertToString(team)));
	}
	return 0;
}

// 00847830  clientscript/cscr_vm.cpp (Store MP 14051C970)
int Scr_IsSystemActive(scriptInstance_t inst, unsigned char)
{
	return gScrVarPub[inst].timeArrayId && !gScrVarPub[inst].error_message;
}

// 00852700  clientscript/cscr_vm.cpp (Store MP 14051C9A0)
int Scr_GetInt(scriptInstance_t inst, unsigned int index)
{
	if (VariableValue *value = GetArgument(inst, index))
	{
		if (value->type == VAR_INTEGER)
			return value->u.intValue;
		gScrVarPub[inst].error_index = index + 1;
		Scr_Error(inst, va("type %s is not an int", var_typename[value->type]));
	}
	MissingArgument(inst, index);
	return 0;
}

// 00852A20  clientscript/cscr_vm.cpp (Store MP 14051CCE0)
float Scr_GetFloat(scriptInstance_t inst, unsigned int index)
{
	if (VariableValue *value = GetArgument(inst, index))
	{
		if (value->type == VAR_FLOAT)
			return value->u.floatValue;
		if (value->type == VAR_INTEGER)
			return static_cast<float>(value->u.intValue);
		gScrVarPub[inst].error_index = index + 1;
		Scr_Error(inst, va("type %s is not a float", var_typename[value->type]));
	}
	MissingArgument(inst, index);
	return 0.0f;
}

// 00852AF0  clientscript/cscr_vm.cpp (Store MP 14051CDD0)
unsigned int Scr_GetConstString(scriptInstance_t inst, unsigned int index)
{
	if (VariableValue *value = GetArgument(inst, index))
	{
		if (Scr_CastString(inst, value))
			return value->u.stringValue;
		gScrVarPub[inst].error_index = index + 1;
		Scr_ErrorInternal(inst);
	}
	MissingArgument(inst, index);
	return 0;
}

// 00852E90  clientscript/cscr_vm.cpp (Store MP 14051D030): compiled for the server's scripts alone, whatever inst says
unsigned int Scr_GetConstIString(scriptInstance_t, unsigned int index)
{
	if (VariableValue *value = GetArgument(SCRIPTINSTANCE_SERVER, index))
	{
		if (value->type == VAR_ISTRING)
			return value->u.stringValue;
		gScrVarPub[SCRIPTINSTANCE_SERVER].error_index = index + 1;
		Scr_Error(SCRIPTINSTANCE_SERVER, va("type %s is not a localized string", var_typename[value->type]));
	}
	MissingArgument(SCRIPTINSTANCE_SERVER, index);
	return 0;
}

// 008532B0  clientscript/cscr_vm.cpp (Store MP 14051D490)
unsigned int Scr_GetObject(scriptInstance_t inst, unsigned int index)
{
	if (VariableValue *value = GetArgument(inst, index))
	{
		if (value->type == VAR_POINTER)
			return value->u.pointerValue;
		gScrVarPub[inst].error_index = index + 1;
		Scr_Error(inst, va("type %s is not an object", var_typename[value->type]));
	}
	MissingArgument(inst, index);
	return 0;
}

// 00853410  clientscript/cscr_vm.cpp (Store MP 14051D570)
const char *Scr_GetTypeName(scriptInstance_t inst, unsigned int index)
{
	if (VariableValue *value = GetArgument(inst, index))
		return var_typename[value->type];
	MissingArgument(inst, index);
	return nullptr;
}

// 008534A0  clientscript/cscr_vm.cpp (Store MP 14051D600): it doesn't say which argument was wrong
int Scr_GetPointerType(scriptInstance_t inst, unsigned int index)
{
	if (VariableValue *value = GetArgument(inst, index))
	{
		if (value->type == VAR_POINTER)
			return gScrVarGlob[inst].objectVariableValue[value->u.pointerValue].w.typeAndData & VAR_MASK;
		Scr_Error(inst, va("type %s is not an object", var_typename[value->type]));
	}
	MissingArgument(inst, index);
	return 0;
}

// 008478E0  clientscript/cscr_vm.cpp (Store MP 14051D6E0)
void Scr_AddInt(scriptInstance_t inst, int value)
{
	IncInParam(inst)->type = VAR_INTEGER;
	gScrVmPub[inst].top->u.intValue = value;
}

// 008479D0  clientscript/cscr_vm.cpp (Store MP 14051D750, with AddRefToObject inlined)
void Scr_AddObject(scriptInstance_t inst, unsigned int id)
{
	IncInParam(inst)->type = VAR_POINTER;
	gScrVmPub[inst].top->u.pointerValue = id;
	++gScrVarGlob[inst].objectVariableValue[id].u.f.prev;
}

// 00847BB0  clientscript/cscr_vm.cpp (Store MP 14051D7E0)
void Scr_AddString(scriptInstance_t inst, const char *value)
{
	IncInParam(inst)->type = VAR_STRING;
	unsigned int string = SL_GetStringOfSize(value, 0, static_cast<unsigned int>(strlen(value)) + 1);
	gScrVmPub[inst].top->u.stringValue = string;
}

// 00847C20  clientscript/cscr_vm.cpp (Store MP 14051D870)
void Scr_AddIString(scriptInstance_t inst, const char *value)
{
	IncInParam(inst)->type = VAR_ISTRING;
	unsigned int string = SL_GetStringOfSize(value, 0, static_cast<unsigned int>(strlen(value)) + 1);
	gScrVmPub[inst].top->u.stringValue = string;
}

// 00847C90  clientscript/cscr_vm.cpp (Store MP 14051D900)
void Scr_AddConstString(scriptInstance_t inst, unsigned int value)
{
	IncInParam(inst)->type = VAR_STRING;
	gScrVmPub[inst].top->u.stringValue = value;
	SL_AddRefToString(value);
}

// 00847DA0  clientscript/cscr_vm.cpp (Store MP 14051DB20, with Scr_AllocArray inlined)
void Scr_MakeArray(scriptInstance_t inst)
{
	IncInParam(inst)->type = VAR_POINTER;
	unsigned int id;
	ObjectVariableValue *object = AllocVariable(inst, id);
	object->w.typeAndData = VAR_ARRAY;
	object->u.f.prev = 0;
	object->u.f.next = 0;
	gScrVmPub[inst].top->u.pointerValue = id;
}

// name made up: takes the value on top of the stack off it, into the array now on top, under a key
static void AddToArray(scriptInstance_t inst, unsigned int key)
{
	unsigned int parentId = gScrVmPub[inst].top->u.pointerValue;
	unsigned int *bucket = &gScrVarGlob[inst].childVariableBucket[(key + 101 * parentId) &
	                                                              (STORE_VARIABLELIST_CHILD_BUCKETS - 1)];
	unsigned int id = GetNewVariableIndexInternal2(inst, parentId, key, bucket, (parentId << 16) | (key >> 8));
	VariableValue value = gScrVmPub[inst].top[1];
	ChildVariableValue *child = &gScrVarGlob[inst].childVariableValue[id];
	child->type = static_cast<unsigned char>(value.type);
	child->u.value = value.u.pointerValue;
}

// 00847DE0  clientscript/cscr_vm.cpp (Store MP 14051DBA0): the next numbered element
void Scr_AddArray(scriptInstance_t inst)
{
	--gScrVmPub[inst].inparamcount;
	--gScrVmPub[inst].top;
	unsigned int parentId = gScrVmPub[inst].top->u.pointerValue;
	AddToArray(inst, (gScrVarGlob[inst].objectVariableValue[parentId].u.f.next + MAX_ARRAYINDEX) & 0xFFFFFF);
}

// 00847EC0  clientscript/cscr_vm.cpp (Store MP 14051DC60)
void Scr_AddArrayStringIndexed(scriptInstance_t inst, unsigned int stringValue)
{
	--gScrVmPub[inst].inparamcount;
	--gScrVmPub[inst].top;
	AddToArray(inst, stringValue);
}

// Store MP 14051DD10 (part of Scr_Error 00847F70): the first error stands until it is reported. error_message then
// points at one buffer both instances share, cut to 1023 characters.
void Scr_SetErrorMessage(scriptInstance_t inst, const char *error)
{
	if (gScrVarPub[inst].error_message)
		return;
	if (error)
	{
		for (int i = 0; i < 0x400; ++i)
		{
			scr_errorMessage[i] = error[i];
			if (!error[i])
				break;
		}
		scr_errorMessage[0x3FF] = 0;
	}
	else
	{
		scr_errorMessage[0] = 0;
	}
	gScrVarPub[inst].error_message = scr_errorMessage;
}
#endif
