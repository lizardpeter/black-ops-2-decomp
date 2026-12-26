// clientscript/cscr_vm.cpp: drain timed and notification threads before releasing the system objects.
#define T6_SOURCE "clientscript/cscr_vm.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_stack_store.h"
#include "clientscript/cscr_variable_usage_store.h"

void Scr_Init(scriptInstance_t inst);

namespace
{
void ReleaseObject(scriptInstance_t inst, unsigned int &id)
{
	ObjectVariableValue *objects = gScrVarGlob[inst].objectVariableValue;
	ObjectVariableValue *entry = &objects[id];
	if (entry->u.f.prev)
	{
		--entry->u.f.prev;
	}
	else
	{
		entry->w.typeAndData = VAR_FREE;
		const unsigned short next = objects[0].u.f.next;
		entry->u.f.next = next;
		entry->u.f.prev = 0;
		objects[next].u.f.prev = (unsigned short)id;
		objects[0].u.f.next = (unsigned short)id;
	}
	id = 0;
}

// 00847310, inlined. Removing a timed entry also drops the thread's reference.
void VM_TerminateTime(scriptInstance_t inst, unsigned int timeId)
{
	scrVarGlob_t *g = &gScrVarGlob[inst];
	AddRefToObject(inst, timeId);
	while (const unsigned int first = g->objectVariableChildren[timeId].firstChild)
	{
		const ChildVariableValue *entry = &g->childVariableValue[first];
		const unsigned int key = ChildName(entry);
		const unsigned int id = key - OBJECT_KEY_BASE;
		auto *stack = (VariableStackBuffer *)Store_ScriptPointer(entry->u.value);
		RemoveVariable(inst, timeId, key);
		SetObjectType(&g->objectVariableValue[id], VAR_THREAD);
		VM_TerminateStack(inst, id, id, stack);
	}
	Scr_FreeThread(inst, (unsigned short)timeId);
}
}  // namespace

// 008521F0  clientscript/cscr_vm.cpp:5765 (14051C510). On a partial shutdown retain the primitive
// part of game. If a script was running, rebuild the VM after clearing out the live objects.
void Scr_ShutdownSystem(scriptInstance_t inst, unsigned char, bool complete)
{
	Scr_FreeEntityList(inst);
	scrVarPub_t *var = &gScrVarPub[inst];
	if (!var->timeArrayId)
		return;
	scrVarGlob_t *g = &gScrVarGlob[inst];
	if (complete)
	{
		FreeChildValue(inst, &g->childVariableValue[var->gameId], var->gameId);
		var->gameId = 0;
	}
	else
	{
		Scr_MakeValuePrimitive(inst, g->childVariableValue[var->gameId].u.value);
	}
	const int functionCount = gScrVmPub[inst].function_count;
	gScrVmPub[inst].function_count = 0;
	for (unsigned int id = g->objectVariableChildren[var->timeArrayId].firstChild; id; id = g->childVariableValue[id].nextSibling)
		VM_TerminateTime(inst, g->childVariableValue[id].u.value);
	while (const unsigned int first = g->objectVariableChildren[var->pauseArrayId].firstChild)
	{
		const unsigned int pauseId = g->childVariableValue[first].u.value;
		const unsigned int index = g->objectVariableChildren[pauseId].firstChild;
		const unsigned int owner = g->childVariableValue[index].u.value;
		AddRefToObject(inst, owner);
		Scr_CancelNotifyList(inst, owner);
		Scr_FreeThread(inst, (unsigned short)owner);
	}
	ClearObject(inst, var->levelId);
	ReleaseObject(inst, var->levelId);
	ClearObject(inst, var->animId);
	ReleaseObject(inst, var->animId);
	ClearObject(inst, var->timeArrayId);
	ReleaseObject(inst, var->timeArrayId);
	ReleaseObject(inst, var->pauseArrayId);
	for (unsigned int id = 1; id < STORE_VARIABLELIST_PARENT_SIZE; ++id)
	{
		const unsigned int type = g->objectVariableValue[id].w.typeAndData & VAR_MASK;
		if (type == VAR_OBJECT || type == VAR_DEAD_ENTITY)
		{
			Scr_CancelNotifyList(inst, id);
			ClearObject(inst, id);
		}
	}
	if (functionCount)
	{
		var->bInited = false;
		Scr_Init(inst);
	}
}
#endif
