// clientscript/cscr_vm.cpp: resume the current time bucket in the Store VM.
#define T6_SOURCE "clientscript/cscr_vm.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_stack_store.h"

#include <windows.h>

#include "win32/win_shared.h"

extern unsigned int store_scriptTimeEnd[SCRIPT_INSTANCE_MAX];  // name made up, see cscr_vm_internal_store.cpp

// 00851280  clientscript/cscr_vm.cpp:5185 (14051BAC0). Positive waitTime is measured in milliseconds
// from the previous VM_SetTime. Remaining time is checked again on the next script tick.
void VM_Resume(scriptInstance_t inst, unsigned int timeId)
{
	scrVmPub_t *vm = &gScrVmPub[inst];
	scrVarGlob_t *g = &gScrVarGlob[inst];
	scrVarPub_t *var = &gScrVarPub[inst];
	gScrVmGlob[inst].starttime = Sys_Milliseconds();
	gThreadCount[inst] = 0;
	AddRefToObject(inst, timeId);
	gFs[inst].startTop = vm->stack;
	while (const unsigned int first = g->objectVariableChildren[timeId].firstChild)
	{
		const ChildVariableValue *entry = &g->childVariableValue[first];
		const unsigned int name = ChildName(entry);
		const unsigned int startLocalId = name - OBJECT_KEY_BASE;
		auto *stack = (VariableStackBuffer *)Store_ScriptPointer(entry->u.value);
		RemoveVariable(inst, timeId, name);
		if (stack->waitTime > 0)
			stack->waitTime = (int)((unsigned int)stack->waitTime + store_scriptTimeEnd[inst] - timeGetTime());
		if (stack->waitTime <= 0)
		{
			VM_UnarchiveStack(inst, startLocalId, stack);
			const unsigned int id = VM_Execute(inst);
			Scr_FreeThread(inst, (unsigned short)id);
			RemoveRefToValue(inst, vm->stack[1].type, vm->stack[1].u.pointerValue);
		}
		else
		{
			const unsigned int nextTime = (var->time + 1) & 0xFFFFFF;
			const unsigned int nextId = GetArray(inst, GetVariable(inst, var->timeArrayId, nextTime));
			const unsigned int id = GetNewVariableIndexInternal2(inst, nextId, name, VariableBucket(inst, nextId, name),
			                                                     VariableMatch(nextId, name));
			const unsigned int pointer = Store_ScriptPointerIndex(stack);
			ChildVariableValue *child = &g->childVariableValue[id];
			child->type = VAR_STACK;
			child->u.value = pointer;
			ObjectVariableValue *thread = &g->objectVariableValue[startLocalId];
			thread->w.typeAndData = (thread->w.typeAndData & VAR_HAS_CHILDREN) | nextTime << VAR_NAME_LOW_SHIFT |
			                        VAR_TIME_THREAD;
		}
	}
	Scr_FreeThread(inst, (unsigned short)timeId);
	ChildVariableValue *temp = &g->childVariableValue[var->tempVariable];
	RemoveRefToValue(inst, temp->type, temp->u.value);
	temp->type = VAR_UNDEFINED;
	vm->top = vm->stack;
}
#endif
