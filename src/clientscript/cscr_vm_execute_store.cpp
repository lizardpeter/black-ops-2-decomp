// clientscript/cscr_vm.cpp: VM entry, the thread's result and script system objects, Store revision.
#define T6_SOURCE "clientscript/cscr_vm.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_vm_internal_store.h"
#include "win32/win_shared.h"

namespace
{
unsigned int AllocThread(scriptInstance_t inst, unsigned int self)
{
	unsigned int id;
	ObjectVariableValue *entry = AllocVariable(inst, id);
	entry->w.typeAndData = VAR_THREAD;
	entry->u.f.prev = 0;
	entry->u.f.next = (unsigned short)self;
	return id;
}

unsigned int AllocObject(scriptInstance_t inst)
{
	unsigned int id;
	ObjectVariableValue *entry = AllocVariable(inst, id);
	entry->w.typeAndData = VAR_OBJECT;
	entry->u.f.prev = 0;
	return id;
}
}  // namespace

// 008516D0  clientscript/cscr_vm.cpp:5299 (14051BE40). This overload saves the active thread across
// a call into the interpreter. Nested calls get an extra frame separating them from the caller.
unsigned int VM_Execute(scriptInstance_t inst, unsigned int localId, unsigned long long pos, unsigned int paramcount)
{
	Scr_ClearOutParams(inst);
	scrVmPub_t *vm = &gScrVmPub[inst];
	VariableValue *startTop = vm->top - paramcount;
	const unsigned int ct = vm->inparamcount - paramcount;
	if (vm->function_count >= 30)
	{
		Scr_KillThread(inst, localId);
		vm->inparamcount = ct + 1;
		// The overflow path pops the count *below* the arguments (B0481).
		for (unsigned int i = 0; i < ct; ++i)
		{
			RemoveRefToValue(inst, vm->top->type, vm->top->u.pointerValue);
			--vm->top;
		}
		(++vm->top)->type = VAR_UNDEFINED;
		RuntimeError(inst, (unsigned char *)pos, 0, "script stack overflow (too many embedded function calls)", nullptr);
		return localId;
	}

	function_stack_t &fs = gFs[inst];
	const function_stack_t saved = fs;
	fs.localId = localId;
	fs.startTop = startTop;
	const int threadCount = gThreadCount[inst];
	if (vm->function_count)
	{
		++vm->function_count;
		(++vm->function_frame)->fs.localId = 0;
	}
	gThreadCount[inst] = 0;
	vm->function_frame->fs.pos = (unsigned char *)pos;
	++vm->function_count;
	(++vm->function_frame)->fs.localId = localId;
	const int type = startTop->type;
	startTop->type = VAR_PRECODEPOS;
	vm->inparamcount = 0;
	fs.localVarCount = 0;
	fs.top = vm->top;
	fs.pos = (unsigned char *)pos;
	const unsigned int result = VM_Execute(inst);
	fs = saved;
	startTop->type = type;
	vm->top = startTop + 1;
	vm->inparamcount = ct + 1;
	gThreadCount[inst] = threadCount;

	ChildVariableValue *temp = &gScrVarGlob[inst].childVariableValue[gScrVarPub[inst].tempVariable];
	RemoveRefToValue(inst, temp->type, temp->u.value);
	temp->type = VAR_UNDEFINED;
	if (vm->function_count)
	{
		--vm->function_count;
		--vm->function_frame;
	}
	return result;
}

// 00851C10  clientscript/cscr_vm.cpp:5469 (14051C200). Store always uses the entity class.
unsigned short Scr_ExecEntThreadNum(scriptInstance_t inst, int entnum, unsigned int, unsigned long long handle,
                                    unsigned int paramcount, LocalClientNum_t localClientNum)
{
	scrVmPub_t *vm = &gScrVmPub[inst];
	if (!vm->function_count)
		gScrVmGlob[inst].starttime = Sys_Milliseconds();
	const unsigned int self = Scr_GetEntityId(inst, entnum, 0, localClientNum);
	AddRefToObject(inst, self);
	const unsigned int id = VM_Execute(inst, AllocThread(inst, self), handle, paramcount);
	ClearValue(inst, vm->top);
	--vm->top;
	--vm->inparamcount;
	return (unsigned short)id;
}

// 00851DF0  clientscript/cscr_vm.cpp:5528 (14051C330). Keep the return value as an outgoing parameter.
void Scr_AddExecThread(scriptInstance_t inst, unsigned long long handle, unsigned int paramcount)
{
	scrVmPub_t *vm = &gScrVmPub[inst];
	if (!vm->function_count)
		gScrVmGlob[inst].starttime = Sys_Milliseconds();
	AddRefToObject(inst, gScrVarPub[inst].levelId);
	const unsigned int id = VM_Execute(inst, AllocThread(inst, gScrVarPub[inst].levelId), handle, paramcount);
	Scr_FreeThread(inst, (unsigned short)id);
	++vm->outparamcount;
	--vm->inparamcount;
}

// 00847600  clientscript/cscr_vm.cpp:5713 (14051C430)
void Scr_InitSystem(scriptInstance_t inst, int)
{
	scrVarPub_t *var = &gScrVarPub[inst];
	var->timeArrayId = AllocObject(inst);
	unsigned int id;
	ObjectVariableValue *array = AllocVariable(inst, id);
	array->w.typeAndData = VAR_ARRAY;
	array->u.f.prev = array->u.f.next = 0;
	var->pauseArrayId = id;
	var->levelId = AllocObject(inst);
	var->animId = AllocObject(inst);
	g_script_error_level[inst] = -1;
	var->time = 0;
}
#endif
