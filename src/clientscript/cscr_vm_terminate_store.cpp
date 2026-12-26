// clientscript/cscr_vm.cpp: termination by thread id for running, timed and notified threads.
#define T6_SOURCE "clientscript/cscr_vm.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_stack_store.h"

extern unsigned char g_EndPos;

namespace
{
VariableStackBuffer *GetSavedStack(scriptInstance_t inst, unsigned int parent, unsigned int name)
{
	return (VariableStackBuffer *)Store_ScriptPointer(FindObject(inst, parent, name));
}

// 008457C0, inlined. Stop at the boundary of this thread even if another is running above it.
void Scr_TerminateRunningThread(scriptInstance_t inst, unsigned int localId)
{
	function_frame_t *frames = gScrVmPub[inst].function_frame_start;
	const ObjectVariableValue *objects = gScrVarGlob[inst].objectVariableValue;
	int first = gScrVmPub[inst].function_count;
	int last = first;
	while (frames[first].fs.localId != localId)
	{
		const unsigned int id = frames[first--].fs.localId;
		if (!id || (objects[id].w.typeAndData & VAR_MASK) != VAR_CHILD_THREAD ||
		    !(objects[id].w.typeAndData >> VAR_NAME_LOW_SHIFT))
			last = first;
	}
	for (; last >= first; --last)
		frames[last].fs.pos = &g_EndPos;
}
}  // namespace

// 00845C40  clientscript/cscr_vm.cpp:4515 (14051AAC0)
void Scr_TerminateWaittillThread(scriptInstance_t inst, unsigned int localId, unsigned int startLocalId)
{
	const ObjectVariableValue *root = &gScrVarGlob[inst].objectVariableValue[startLocalId];
	const unsigned int name = (unsigned short)(root->w.typeAndData >> VAR_NAME_LOW_SHIFT);
	VariableStackBuffer *stack;
	if (name)
	{
		const unsigned int selfKey = OBJECT_KEY_BASE + root->u.f.next;
		const unsigned int threadKey = OBJECT_KEY_BASE + startLocalId;
		const unsigned int pauseId = FindObject(inst, gScrVarPub[inst].pauseArrayId, selfKey);
		const unsigned int owner = FindObject(inst, pauseId, threadKey);
		const unsigned int list = FindObject(inst, owner, NOTIFY_LIST_NAME);
		const unsigned int nameList = FindObject(inst, list, name);
		stack = GetSavedStack(inst, nameList, threadKey);
		VM_CancelNotifyInternal(inst, owner, startLocalId, list, nameList, name);
		RemoveVariable(inst, pauseId, threadKey);
		if (!gScrVarGlob[inst].objectVariableValue[pauseId].u.f.next)
			RemoveVariable(inst, gScrVarPub[inst].pauseArrayId, selfKey);
	}
	else
	{
		stack = GetSavedStack(inst, startLocalId, THREAD_STACK_NAME);
		RemoveVariable(inst, startLocalId, THREAD_STACK_NAME);
	}
	VM_TerminateStack(inst, localId, startLocalId, stack);
}

// 00845F70  clientscript/cscr_vm.cpp:4612 (14051AD00)
void Scr_TerminateThread(scriptInstance_t inst, unsigned int localId)
{
	ObjectVariableValue *objects = gScrVarGlob[inst].objectVariableValue;
	unsigned int startLocalId = localId;
	while ((objects[startLocalId].w.typeAndData & VAR_MASK) == VAR_CHILD_THREAD)
		startLocalId = objects[startLocalId].w.typeAndData >> VAR_NAME_LOW_SHIFT;
	ObjectVariableValue *root = &objects[startLocalId];
	switch (root->w.typeAndData & VAR_MASK)
	{
	case VAR_THREAD:
		Scr_TerminateRunningThread(inst, localId);
		break;
	case VAR_NOTIFY_THREAD:
		Scr_TerminateWaittillThread(inst, localId, startLocalId);
		break;
	case VAR_TIME_THREAD:
	{
		const unsigned int waitTime = root->w.typeAndData >> VAR_NAME_LOW_SHIFT;
		SetObjectType(root, VAR_THREAD);
		const scrVarPub_t *var = &gScrVarPub[inst];
		const unsigned int timeId = FindObject(inst, var->timeArrayId, waitTime);
		const unsigned int key = OBJECT_KEY_BASE + startLocalId;
		auto *stack = GetSavedStack(inst, timeId, key);
		RemoveVariable(inst, timeId, key);
		if (!gScrVarGlob[inst].objectVariableValue[timeId].u.f.next && waitTime != var->time)
			RemoveVariable(inst, var->timeArrayId, waitTime);
		VM_TerminateStack(inst, localId, startLocalId, stack);
		break;
	}
	}
}
#endif
