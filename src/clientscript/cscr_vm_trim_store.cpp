// clientscript/cscr_vm.cpp: unwind a packed thread and discard or reschedule what remains.
#define T6_SOURCE "clientscript/cscr_vm.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_stack_store.h"
#include "clientscript/cscr_memorytree_store.h"

extern unsigned char gServerScriptStubFunction[];
extern unsigned char gClientScriptStubFunction[];

namespace
{
void ReleaseThread(scriptInstance_t inst, unsigned int localId)
{
	Scr_KillThread(inst, localId);
	Scr_FreeThread(inst, (unsigned short)localId);
}
void StoreStack(scriptInstance_t inst, unsigned int parentId, unsigned int name, VariableStackBuffer *stack)
{
	const unsigned int id = GetNewVariableIndexInternal2(inst, parentId, name, VariableBucket(inst, parentId, name),
	                                                    VariableMatch(parentId, name));
	const unsigned int handle = Store_ScriptPointerIndex(stack);
	ChildVariableValue *entry = &gScrVarGlob[inst].childVariableValue[id];
	entry->type = VAR_STACK;
	entry->u.value = handle;
}
}  // namespace

// 008450F0  clientscript/cscr_vm.cpp:4120 (14051A540). When the terminated thread has a caller,
// replace the call by an undefined result and schedule the caller at the current script time.
void VM_TerminateStack(scriptInstance_t inst, unsigned int endLocalId, unsigned int startLocalId,
                       VariableStackBuffer *stackValue)
{
	unsigned int localId = stackValue->localId;
	int size = stackValue->size;
	while (size)
	{
		unsigned char *buf = stackValue->buf + 5 * --size;
		unsigned int value;
		memcpy(&value, buf + 1, sizeof(value));
		if (*buf != VAR_CODEPOS)
		{
			RemoveRefToValue(inst, *buf, value);
			continue;
		}
		const unsigned int parentId = gScrVarGlob[inst].objectVariableValue[localId].w.typeAndData >> VAR_NAME_LOW_SHIFT;
		ReleaseThread(inst, localId);
		if (localId == endLocalId)
		{
			*buf = VAR_UNDEFINED;
			ObjectVariableValue *root = &gScrVarGlob[inst].objectVariableValue[startLocalId];
			const scrVarPub_t *var = &gScrVarPub[inst];
			root->w.typeAndData = var->time << VAR_NAME_LOW_SHIFT | (root->w.typeAndData & VAR_HAS_CHILDREN) |
			                      VAR_TIME_THREAD;
			stackValue->pos = (unsigned char *)Store_ScriptPointer(value);
			stackValue->size = (unsigned short)(size + 1);
			stackValue->localId = parentId;
			const unsigned int timeId = GetArray(inst, GetVariable(inst, var->timeArrayId, var->time));
			StoreStack(inst, timeId, OBJECT_KEY_BASE + startLocalId, stackValue);
			return;
		}
		localId = parentId;
	}
	ReleaseThread(inst, localId);
	MT_Free(stackValue, stackValue->bufLen);
}

// 008455B0  clientscript/cscr_vm.cpp:4296 (14051A740). Keep the first paused frame and its
// parents. A stack already attached to the root by an endon stays there.
void VM_TrimStack(scriptInstance_t inst, unsigned int startLocalId, VariableStackBuffer *stackValue, bool fromEndon)
{
	unsigned int localId = stackValue->localId;
	int size = stackValue->size;
	while (size)
	{
		const unsigned char *buf = stackValue->buf + 5 * --size;
		if (*buf != VAR_CODEPOS)
		{
			unsigned int value;
			memcpy(&value, buf + 1, sizeof(value));
			RemoveRefToValue(inst, *buf, value);
			continue;
		}
		scrVarGlob_t *g = &gScrVarGlob[inst];
		const scrVarPub_t *var = &gScrVarPub[inst];
		if (FindVariable(inst, var->pauseArrayId, OBJECT_KEY_BASE + localId))
		{
			stackValue->localId = localId;
			stackValue->size = (unsigned short)(size + 1);
			ObjectVariableValue *entry = &g->objectVariableValue[localId];
			if (entry->w.typeAndData & VAR_HAS_CHILDREN)
				ClearObjectInternal(inst, localId);
			Scr_FreeThread(inst, entry->u.f.next);
			g->objectVariableValue[localId].u.f.next = (unsigned short)var->levelId;
			AddRefToObject(inst, var->levelId);
			if (!fromEndon)
			{
				ObjectVariableValue *root = &g->objectVariableValue[startLocalId];
				root->w.typeAndData = (root->w.typeAndData & VAR_HAS_CHILDREN) | VAR_NOTIFY_THREAD;
				stackValue->pos = inst == SCRIPTINSTANCE_CLIENT ? gClientScriptStubFunction : gServerScriptStubFunction;
				StoreStack(inst, startLocalId, THREAD_STACK_NAME, stackValue);
			}
			return;
		}
		const unsigned int parentId = g->objectVariableValue[localId].w.typeAndData >> VAR_NAME_LOW_SHIFT;
		ReleaseThread(inst, localId);
		localId = parentId;
	}
	if (fromEndon)
		RemoveVariable(inst, startLocalId, THREAD_STACK_NAME);
	ReleaseThread(inst, startLocalId);
	MT_FreeIndex((unsigned int)(((RefVector *)stackValue) - store_memTreeNodes), stackValue->bufLen);
}
#endif
