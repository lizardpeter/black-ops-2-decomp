// clientscript/cscr_vm.cpp: canceling notifications and waittill subscriptions.
#define T6_SOURCE "clientscript/cscr_vm.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_stack_store.h"

namespace
{
unsigned int ThreadNotifyName(const ObjectVariableValue *entry)
{
	return (unsigned short)(entry->w.typeAndData >> VAR_NAME_LOW_SHIFT);
}

void ReleaseEndon(scriptInstance_t inst, unsigned int id)
{
	ObjectVariableValue *entry = &gScrVarGlob[inst].objectVariableValue[id];
	Scr_FreeThread(inst, entry->u.f.next);
	SetObjectType(entry, VAR_DEAD_THREAD);
	ObjectVariableValue *objects = gScrVarGlob[inst].objectVariableValue;
	entry = &objects[id];
	if (entry->u.f.prev)
	{
		--entry->u.f.prev;
		return;
	}
	entry->w.typeAndData = VAR_FREE;
	const unsigned short next = objects[0].u.f.next;
	entry->u.f.next = next;
	entry->u.f.prev = 0;
	objects[next].u.f.prev = (unsigned short)id;
	objects[0].u.f.next = (unsigned short)id;
}
}  // namespace

// 008448B0  clientscript/cscr_vm.cpp:3767 (140519EF0). Release the thread's name, then remove
// its entry and whichever of the containing lists have become empty.
void VM_CancelNotifyInternal(scriptInstance_t inst, unsigned int notifyListOwnerId, unsigned int startLocalId,
                             unsigned int notifyListId, unsigned int notifyNameListId, unsigned int stringValue)
{
	scrVarGlob_t *g = &gScrVarGlob[inst];
	ObjectVariableValue *thread = &g->objectVariableValue[startLocalId];
	SL_RemoveRefToString(ThreadNotifyName(thread));
	SetObjectType(thread, VAR_THREAD);
	RemoveVariable(inst, notifyNameListId, OBJECT_KEY_BASE + startLocalId);
	if (!g->objectVariableValue[notifyNameListId].u.f.next)
	{
		RemoveVariable(inst, notifyListId, stringValue);
		if (!g->objectVariableValue[notifyListId].u.f.next)
			RemoveVariable(inst, notifyListOwnerId, NOTIFY_LIST_NAME);
	}
}

// 008449D0  clientscript/cscr_vm.cpp:3787 (14051A020)
void VM_CancelNotify(scriptInstance_t inst, unsigned int notifyListOwnerId, unsigned int startLocalId)
{
	const unsigned int list = FindObject(inst, notifyListOwnerId, NOTIFY_LIST_NAME);
	const unsigned int name = ThreadNotifyName(&gScrVarGlob[inst].objectVariableValue[startLocalId]);
	VM_CancelNotifyInternal(inst, notifyListOwnerId, startLocalId, list, FindObject(inst, list, name), name);
}

// 00845BC0  clientscript/cscr_vm.cpp:4499 (14051A9B0)
void Scr_CancelWaittill(scriptInstance_t inst, unsigned int startLocalId)
{
	scrVarGlob_t *g = &gScrVarGlob[inst];
	const unsigned int self = g->objectVariableValue[startLocalId].u.f.next;
	const unsigned int pauseId = FindObject(inst, gScrVarPub[inst].pauseArrayId, OBJECT_KEY_BASE + self);
	VM_CancelNotify(inst, FindObject(inst, pauseId, OBJECT_KEY_BASE + startLocalId), startLocalId);
	RemoveVariable(inst, pauseId, OBJECT_KEY_BASE + startLocalId);
	if (!g->objectVariableValue[pauseId].u.f.next)
		RemoveVariable(inst, gScrVarPub[inst].pauseArrayId, OBJECT_KEY_BASE + self);
}

// 008470F0  clientscript/cscr_vm.cpp:5089 (14051B860). A waittill owns a saved stack. An endon
// instead holds a reference to the thread whose stack may need trimming.
void Scr_CancelNotifyList(scriptInstance_t inst, unsigned int notifyListOwnerId)
{
	scrVarGlob_t *g = &gScrVarGlob[inst];
	while (const unsigned int index = FindVariable(inst, notifyListOwnerId, NOTIFY_LIST_NAME))
	{
		const unsigned int list = g->childVariableValue[index].u.value;
		const unsigned int name = g->objectVariableChildren[list].firstChild;
		if (!name)
			return;
		const unsigned int nameList = g->childVariableValue[name].u.value;
		const unsigned int first = g->objectVariableChildren[nameList].firstChild;
		if (!first)
			return;
		const ChildVariableValue *entry = &g->childVariableValue[first];
		const unsigned int startLocalId = ChildName(entry) - OBJECT_KEY_BASE;
		if (entry->type == VAR_STACK)
		{
			auto *stack = (VariableStackBuffer *)Store_ScriptPointer(entry->u.value);
			Scr_CancelWaittill(inst, startLocalId);
			VM_TrimStack(inst, startLocalId, stack, false);
		}
		else
		{
			AddRefToObject(inst, startLocalId);
			Scr_CancelWaittill(inst, startLocalId);
			const ObjectVariableValue *objects = g->objectVariableValue;
			unsigned int self = objects[startLocalId].u.f.next;
			while ((objects[self].w.typeAndData & VAR_MASK) == VAR_CHILD_THREAD)
				self = objects[self].w.typeAndData >> VAR_NAME_LOW_SHIFT;
			const unsigned int id = FindVariable(inst, self, THREAD_STACK_NAME);
			if (id)
			{
				auto *stack = (VariableStackBuffer *)Store_ScriptPointer(g->childVariableValue[id].u.value);
				VM_TrimStack(inst, self, stack, true);
			}
			ReleaseEndon(inst, startLocalId);
		}
	}
}
#endif
