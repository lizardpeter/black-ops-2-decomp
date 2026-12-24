// clientscript/cscr_vm.cpp, Store build: running threads, notifies and time, errors, and the arguments and returned
// values that cscr_vm_store.cpp hasn't.
#define T6_SOURCE "clientscript/cscr_vm.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_internal_store.h"

#include <ctype.h>
#include <string.h>
#include <windows.h>

#include "bgame/bg_animation_store.h"
#include "scr_const.h"
#include "win32/win_shared.h"

struct scrVmGlob_t
{
	VariableValue eval_stack[2];
	const char *dialog_error_message;
	int loading;
	int starttime;
	unsigned int localVarsStack[2048];
};
static_assert(sizeof(scrVmGlob_t) == 0x2020, "scrVmGlob_t (Store)");
struct scrCompilePub_t
{
	bool script_loading;
	unsigned char unknown1[0x48 - 1];
};
struct function_stack_t
{
	unsigned char *pos;
	VariableValue *top;
	unsigned int localId;
	unsigned int localVarCount;
	VariableValue *startTop;
};
static_assert(sizeof(function_stack_t) == 0x20, "function_stack_t (x64)");
extern scrVmGlob_t gScrVmGlob[SCRIPT_INSTANCE_MAX];
extern scrCompilePub_t gScrCompilePub[SCRIPT_INSTANCE_MAX];
extern function_stack_t gFs[SCRIPT_INSTANCE_MAX];
extern unsigned char g_script_error[SCRIPT_INSTANCE_MAX][33][0x100];  // jmp_bufs
extern int g_script_error_level[SCRIPT_INSTANCE_MAX];
extern unsigned int store_scriptTimeEnd[SCRIPT_INSTANCE_MAX];    // names made up: when the scripts last ran, and
extern unsigned int store_scriptTimeTotal[SCRIPT_INSTANCE_MAX];  // for how long this frame, in milliseconds
extern "C" [[noreturn]] void longjmp(void *env, int value);

void Sys_Error(const char *error, ...);
void RuntimeError(scriptInstance_t inst, unsigned char *pos, unsigned int index, const char *msg,
                  const char *dialogMessage);
dvar_t *Dvar_FindMalleableVar(long hash);
unsigned int VM_Execute(scriptInstance_t inst, unsigned int localId, unsigned long long pos, unsigned int paramcount);
void VM_Resume(scriptInstance_t inst, unsigned int timeId);
void VM_Notify(scriptInstance_t inst, unsigned int notifyListOwnerId, unsigned int stringValue, VariableValue *top);
void VM_SetTime(scriptInstance_t inst);
unsigned short Scr_ExecThread(scriptInstance_t inst, unsigned long long handle, unsigned int paramcount);
void Scr_NotifyId(scriptInstance_t inst, LocalClientNum_t localClientNum, unsigned int id, unsigned int stringValue,
                  unsigned int paramcount);
void Scr_SetStructField(scriptInstance_t inst, unsigned int structId, unsigned int index);
unsigned long long Scr_GetFunc(scriptInstance_t inst, unsigned int index);
scr_anim_s Scr_GetAnim(scriptInstance_t inst, unsigned int index, XAnimTree_s *tree);
scr_animtree_t Scr_GetAnimTree(scriptInstance_t inst, unsigned int index, unsigned int user);
void Scr_GetDvarVector(scriptInstance_t inst, VariableValue *value);
void Scr_AddVectorValue(scriptInstance_t inst, const vec3_t &value);

namespace
{
// As in cscr_vm_store.cpp
VariableValue *GetArgument(scriptInstance_t inst, unsigned int index)
{
	return index < gScrVmPub[inst].outparamcount ? gScrVmPub[inst].top - index : nullptr;
}
void MissingArgument(scriptInstance_t inst, unsigned int index)
{
	Scr_Error(inst, va("parameter %d does not exist", index + 1));
}
VariableValue *IncInParam(scriptInstance_t inst)
{
	Scr_ClearOutParams(inst);
	scrVmPub_t *vm = &gScrVmPub[inst];
	if (vm->top == vm->maxstack)
		Sys_Error("Internal script stack overflow");
	++vm->inparamcount;
	return ++vm->top;
}

// An argument of the wrong kind that is dropped before the error (Scr_GetAnim and Scr_GetAnimTree)
void BadArgument(scriptInstance_t inst, unsigned int index, VariableValue *value, const char *error)
{
	gScrVarPub[inst].error_message = error;
	ClearValue(inst, value);
	gScrVarPub[inst].error_index = index + 1;
	Scr_ErrorInternal(inst);
}

bool IsNotFinite(float f)
{
	unsigned int bits;
	memcpy(&bits, &f, sizeof(bits));
	return (bits & 0x7F800000) == 0x7F800000;
}
}  // namespace

// 00844410  clientscript/cscr_vm.cpp:373 (140513010): out of the running script, or an error that ends the game. While
// a value is evaluated or a script compiled, only a terminal one is reported.
void Scr_ErrorInternal(scriptInstance_t inst)
{
	if (gScrVarPub[inst].evaluate || gScrCompilePub[inst].script_loading)
	{
		if (!gScrVmPub[inst].terminal_error)
			return;
	}
	else
	{
		if (gScrVarPub[inst].developer && gScrVmGlob[inst].loading)
			gScrVmPub[inst].terminal_error = true;
		if (!gScrVmPub[inst].terminal_error && (gScrVmPub[inst].function_count || gScrVmPub[inst].debugCode))
			longjmp(g_script_error[inst][g_script_error_level[inst]], -1);
	}
	RuntimeError(inst, gFs[inst].pos, 0, gScrVarPub[inst].error_message, "Terminal script error");
}

// 008487F0  clientscript/cscr_vm.cpp:544 (140513370)
void Scr_AddTeam(scriptInstance_t inst, int team)
{
	switch (team)
	{
	case 0:
		Scr_AddConstString(inst, scr_const.free);
		break;
	case 1:
		Scr_AddConstString(inst, scr_const.allies);
		break;
	case 2:
		Scr_AddConstString(inst, scr_const.axis);
		break;
	case 3:
		Scr_AddConstString(inst, scr_const.team3);
		break;
	case 4:
		Scr_AddConstString(inst, scr_const.team4);
		break;
	case 5:
		Scr_AddConstString(inst, scr_const.team5);
		break;
	case 6:
		Scr_AddConstString(inst, scr_const.team6);
		break;
	case 7:
		Scr_AddConstString(inst, scr_const.team7);
		break;
	case 8:
		Scr_AddConstString(inst, scr_const.team8);
		break;
	case 9:
		Scr_AddConstString(inst, scr_const.spectator);
		break;
	default:
		Scr_Error(inst, va("Unhandled team name %i.\n", team));
		IncInParam(inst)->type = VAR_UNDEFINED;  // Scr_AddUndefined
		break;
	}
}

// 00848C20  clientscript/cscr_vm.cpp:683 (1405138A0): the dvar's value takes its name's place. The
// last two errors are the server's scripts' even in a client's.
void Scr_GetDvarVector(scriptInstance_t inst, VariableValue *value)
{
	if (value->type != VAR_INTEGER && value->type != VAR_HASH && value->type != VAR_STRING)
		Scr_Error(inst, va("getdvar* expecting string or hash, given %s", var_typename[value->type]));
	const dvar_t *dvar;
	if (value->type == VAR_INTEGER || value->type == VAR_HASH)
	{
		dvar = Dvar_FindMalleableVar((long)value->u.intValue);
	}
	else
	{
		dvar = Dvar_FindVar(SL_ConvertToString(value->u.stringValue));
		RemoveRefToValue(inst, value->type, value->u.pointerValue);
	}
	if (!dvar)
		Scr_Error(SCRIPTINSTANCE_SERVER, "Invalid Dvar passed GetDvarVector3D");
	vec3_t vec;
	if (dvar->type == DVAR_TYPE_FLOAT_3)
	{
		vec.v[0] = dvar->current.vector[0];
		vec.v[1] = dvar->current.vector[1];
		vec.v[2] = dvar->current.vector[2];
	}
	else
	{
		Scr_Error(SCRIPTINSTANCE_SERVER, "dvar is not a 3d vector, but GetDvarVector3D has been called on it");
	}
	value->type = VAR_VECTOR;
	value->u.pointerValue = Scr_AllocVector(vec.v);
}

// 00846BC0  clientscript/cscr_vm.cpp:4966 (14051B6E0). The value under the arguments is marked while they are read. The
// local client isn't used.
void Scr_NotifyId(scriptInstance_t inst, LocalClientNum_t, unsigned int id, unsigned int stringValue,
                  unsigned int paramcount)
{
	Scr_ClearOutParams(inst);
	scrVmPub_t *vm = &gScrVmPub[inst];
	VariableValue *startTop = vm->top - paramcount;
	const unsigned int ct = vm->inparamcount - paramcount;
	if (id)
	{
		const int type = startTop->type;
		startTop->type = VAR_PRECODEPOS;
		vm->inparamcount = 0;
		VM_Notify(inst, id, stringValue, vm->top);
		startTop->type = type;
	}
	while (vm->top != startTop)
	{
		RemoveRefToValue(inst, vm->top->type, vm->top->u.pointerValue);
		--vm->top;
	}
	vm->inparamcount = ct;
}

// 00851A40  clientscript/cscr_vm.cpp:5412 (14051C0E0): runs a function of the level's until it first waits or ends
unsigned short Scr_ExecThread(scriptInstance_t inst, unsigned long long handle, unsigned int paramcount)
{
	if (!gScrVmPub[inst].function_count)
		gScrVmGlob[inst].starttime = Sys_Milliseconds();
	const unsigned int levelId = gScrVarPub[inst].levelId;
	AddRefToObject(inst, levelId);
	unsigned int threadId;
	ObjectVariableValue *thread = AllocVariable(inst, threadId);  // AllocThread
	thread->w.typeAndData = VAR_THREAD;
	thread->u.f.prev = 0;
	thread->u.f.next = (unsigned short)levelId;
	const unsigned int id = VM_Execute(inst, threadId, handle, paramcount);
	scrVmPub_t *vm = &gScrVmPub[inst];
	RemoveRefToValue(inst, vm->top->type, vm->top->u.pointerValue);
	vm->top->type = VAR_UNDEFINED;
	--vm->top;
	--vm->inparamcount;
	return (unsigned short)id;
}

// 00847540  clientscript/cscr_vm.cpp:5629 (14050D080). The Store has RemoveRefToObject here, which this only calls: an
// object nothing refers to any more is freed, and an entity's with no variables leaves its class's array.
void Scr_FreeThread(scriptInstance_t inst, unsigned short handle)
{
	const unsigned int id = handle;
	ObjectVariableValue *entry = &gScrVarGlob[inst].objectVariableValue[id];
	if (entry->u.f.prev == 0)
	{
		if (entry->w.typeAndData & VAR_HAS_CHILDREN)
			ClearObject(inst, id);
		// FreeVariable
		ObjectVariableValue *variables = gScrVarGlob[inst].objectVariableValue;
		entry->w.typeAndData = VAR_FREE;
		const unsigned short newIndex = variables[0].u.f.next;
		entry->u.f.next = newIndex;
		entry->u.f.prev = 0;
		variables[newIndex].u.f.prev = (unsigned short)id;
		variables[0].u.f.next = (unsigned short)id;
		return;
	}
	if (--entry->u.f.prev)
		return;
	const unsigned int typeAndData = entry->w.typeAndData;
	if ((typeAndData & VAR_MASK) != VAR_ENTITY || (typeAndData & VAR_HAS_CHILDREN))
		return;
	entry->w.typeAndData = (typeAndData & ~(unsigned int)VAR_MASK) | VAR_DEAD_ENTITY;
	const unsigned int entArrayId = gScrClassMap[inst][typeAndData >> VAR_NAME_LOW_SHIFT].entArrayId;
	int entnum = entry->u.f.next & 0x3FFF;
	if (inst == SCRIPTINSTANCE_CLIENT && entry->u.f.next > 0x3FFF)
		entnum += (entry->u.f.next >> 14) * ENTITIES_PER_CLIENT;
	RemoveVariableValue(inst, entArrayId, FindVariable(inst, entArrayId, ArrayName(entnum)));  // RemoveArrayVariable
}

// 00852170  clientscript/cscr_vm.cpp:5690 (14051E460): the threads that waited for this time go on
void VM_SetTime(scriptInstance_t inst)
{
	if (gScrVmPub[inst].block_execution)
		return;
	const unsigned int start = timeGetTime();
	if (gScrVarPub[inst].timeArrayId)
	{
		const unsigned int id = FindVariable(inst, gScrVarPub[inst].timeArrayId, gScrVarPub[inst].time);
		if (id)
		{
			VM_Resume(inst, gScrVarGlob[inst].childVariableValue[id].u.value);
			// SafeRemoveVariable
			const unsigned int parentId = gScrVarPub[inst].timeArrayId;
			const unsigned int index = FindVariable(inst, parentId, gScrVarPub[inst].time);
			if (index)
				RemoveVariableValue(inst, parentId, index);
		}
	}
	store_scriptTimeEnd[inst] = timeGetTime();
	store_scriptTimeTotal[inst] += timeGetTime() - start;
}

// 008527E0  clientscript/cscr_vm.cpp:5923 (14051CA80). Eight bytes are read where a value has four: an animation's
// index and tree, and the next value's type above them.
scr_anim_s Scr_GetAnim(scriptInstance_t inst, unsigned int index, XAnimTree_s *)
{
	scr_anim_s anim;
	if (VariableValue *value = GetArgument(inst, index))
	{
		if (value->type == VAR_ANIMATION)
		{
			memcpy(&anim, &value->u, sizeof(anim));
			return anim;
		}
		BadArgument(inst, index, value, va("type %s is not an anim", var_typename[value->type]));
	}
	MissingArgument(inst, index);
	anim.linkPointer = nullptr;
	return anim;
}

// 008528C0  clientscript/cscr_vm.cpp:5959 (14051CB90)
scr_animtree_t Scr_GetAnimTree(scriptInstance_t inst, unsigned int index, unsigned int user)
{
	if (VariableValue *value = GetArgument(inst, index))
	{
		const char *error;
		if (value->type == VAR_INTEGER)
		{
			const unsigned int treeIndex = value->u.pointerValue;
			if (treeIndex <= gScrAnimPub[inst].xanim_num[user] && gScrAnimPub[inst].xanim_lookup[user][treeIndex].anims)
				return gScrAnimPub[inst].xanim_lookup[user][treeIndex];
			error = "bad anim tree";
		}
		else
		{
			error = va("type %s is not an animtree", var_typename[value->type]);
		}
		BadArgument(inst, index, value, error);
	}
	MissingArgument(inst, index);
	return gScrAnimPub[inst].xanim_lookup[user][0];
}

// 00852BD0  clientscript/cscr_vm.cpp:6039 (14051CE90): the argument becomes its lower-case string. Its length isn't
// checked against the buffer's (the server asserts).
unsigned int Scr_GetConstLowercaseString(scriptInstance_t inst, unsigned int index)
{
	if (VariableValue *value = GetArgument(inst, index))
	{
		if (Scr_CastString(inst, value))
		{
			char str[8192];
			const unsigned int stringValue = value->u.stringValue;
			const char *string = SL_ConvertToString(stringValue);
			for (int i = 0;; ++i)
			{
				str[i] = (char)tolower(string[i]);
				if (!string[i])
					break;
			}
			value->u.stringValue = SL_GetString(str);
			SL_RemoveRefToString(stringValue);
			return value->u.stringValue;
		}
		gScrVarPub[inst].error_index = index + 1;
		Scr_ErrorInternal(inst);
	}
	MissingArgument(inst, index);
	return 0;
}

// 00852F90  clientscript/cscr_vm.cpp:6141 (14051D0D0)
void Scr_GetVector(scriptInstance_t inst, unsigned int index, vec3_t &vectorValue)
{
	if (VariableValue *value = GetArgument(inst, index))
	{
		if (value->type == VAR_VECTOR)
		{
			const float *vec = (const float *)Store_ScriptPointer(value->u.pointerValue);
			vectorValue.v[0] = vec[0];
			vectorValue.v[1] = vec[1];
			vectorValue.v[2] = vec[2];
			return;
		}
		gScrVarPub[inst].error_index = index + 1;
		Scr_Error(inst, va("type %s is not a vector", var_typename[value->type]));
	}
	MissingArgument(inst, index);
}

// 00853080  clientscript/cscr_vm.cpp:6160 (14051D200)
unsigned long long Scr_GetFunc(scriptInstance_t inst, unsigned int index)
{
	if (VariableValue *value = GetArgument(inst, index))
	{
		if (value->type == VAR_FUNCTION)
			return (unsigned long long)Store_ScriptPointer(value->u.pointerValue);
		gScrVarPub[inst].error_index = index + 1;
		Scr_Error(inst, va("type %s is not a function", var_typename[value->type]));
	}
	MissingArgument(inst, index);
	return 0;
}

// 00853160  clientscript/cscr_vm.cpp:6179 (14051D310)
scr_entref_t Scr_GetEntityRef(scriptInstance_t inst, unsigned int index)
{
	scr_entref_t entref;
	if (VariableValue *value = GetArgument(inst, index))
	{
		if (value->type == VAR_POINTER)
		{
			const ObjectVariableValue *object = &gScrVarGlob[inst].objectVariableValue[value->u.pointerValue];
			const unsigned int typeAndData = object->w.typeAndData;
			if ((typeAndData & VAR_MASK) == VAR_ENTITY)
			{
				entref.entnum = object->u.f.next & 0x3FFF;
				entref.classnum = (unsigned short)(typeAndData >> VAR_NAME_LOW_SHIFT);
				entref.client = object->u.f.next >> 14;
				return entref;
			}
			gScrVarPub[inst].error_index = index + 1;
			Scr_Error(inst, va("type %s is not an entity", var_typename[typeAndData & VAR_MASK]));
		}
		gScrVarPub[inst].error_index = index + 1;
		Scr_Error(inst, va("type %s is not an entity", var_typename[value->type]));
	}
	MissingArgument(inst, index);
	entref.entnum = 0;
	entref.classnum = 0;
	return entref;
}

// 14051D980  clientscript/cscr_vm.cpp (name made up: what the server's Scr_AddVector does once its numbers are good)
void Scr_AddVectorValue(scriptInstance_t inst, const vec3_t &value)
{
	IncInParam(inst)->type = VAR_VECTOR;
	const unsigned int vectorValue = Scr_AllocVector(value.v);
	gScrVmPub[inst].top->u.pointerValue = vectorValue;
}

// 00847CF0  clientscript/cscr_vm.cpp:6390 (14051DA40): infinities and NaNs become 0
void Scr_AddVector(scriptInstance_t inst, const vec3_t &value)
{
	if (!IsNotFinite(value.v[0]) && !IsNotFinite(value.v[1]) && !IsNotFinite(value.v[2]))
	{
		Scr_AddVectorValue(inst, value);
		return;
	}
	vec3_t finite;
	for (int i = 0; i < 3; ++i)
		finite.v[i] = IsNotFinite(value.v[i]) ? 0.0f : value.v[i];
	Scr_AddVectorValue(inst, finite);
}

// 008484E0  clientscript/cscr_vm.cpp:6590 (14051E3A0): the value on top of the stack goes into the field
void Scr_SetStructField(scriptInstance_t inst, unsigned int structId, unsigned int index)
{
	const unsigned int id = Scr_GetVariableFieldIndex(inst, structId, index);
	scrVmPub_t *vm = &gScrVmPub[inst];
	vm->inparamcount = 0;
	if (id)
	{
		ChildVariableValue *entry = &gScrVarGlob[inst].childVariableValue[id];
		const VariableValue value = *vm->top;
		RemoveRefToValue(inst, entry->type, entry->u.value);  // SetVariableValue
		entry->type = (unsigned char)value.type;
		entry->u.value = value.u.pointerValue;
	}
	else
	{
		SetVariableEntityFieldValue(inst, gScrVarPub[inst].entId, gScrVarPub[inst].entFieldName, vm->top);
	}
	--vm->top;
}
#endif
