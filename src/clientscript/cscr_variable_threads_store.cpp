// clientscript/cscr_variable.cpp: dropping a thread or an entity and its associated notifications.
#define T6_SOURCE "clientscript/cscr_variable.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_threads_store.h"

// 008439D0  clientscript/cscr_variable.cpp:2005 (14050CD30). A thread can itself own endon
// threads in the pause array. Remove each one from both its notification list and that array.
void Scr_KillThread(scriptInstance_t inst, unsigned int parentId)
{
	scrVarGlob_t *g = &gScrVarGlob[inst];
	ObjectVariableValue *entry = &g->objectVariableValue[parentId];
	if (entry->w.typeAndData & VAR_HAS_CHILDREN)
		ClearObjectInternal(inst, parentId);
	Scr_FreeThread(inst, entry->u.f.next);  // release self
	const unsigned int name = OBJECT_KEY_BASE + parentId;
	const unsigned int index = FindVariable(inst, gScrVarPub[inst].pauseArrayId, name);
	if (index)
	{
		const unsigned int pauseId = g->childVariableValue[index].u.value;
		while (const unsigned int first = g->objectVariableChildren[pauseId].firstChild)
		{
			const unsigned int key = ChildName(&g->childVariableValue[first]);
			const unsigned int startLocalId = key - OBJECT_KEY_BASE;
			VM_CancelNotify(inst, FindObject(inst, pauseId, key), startLocalId);
			ObjectVariableValue *endon = &g->objectVariableValue[startLocalId];
			Scr_FreeThread(inst, endon->u.f.next);
			SetObjectType(endon, VAR_DEAD_THREAD);
			RemoveVariable(inst, pauseId, key);
		}
		RemoveVariable(inst, gScrVarPub[inst].pauseArrayId, name);
	}
	SetObjectType(entry, VAR_DEAD_THREAD);
}

// 0083C780  clientscript/cscr_variable.cpp:4188 (14050FEE0). Keep a reference on the deferred list
// before unlinking the entity from its class's array.
void Scr_FreeEntityNum(scriptInstance_t inst, int entnum, unsigned int classnum)
{
	scrVarPub_t *var = &gScrVarPub[inst];
	if (!var->bInited)
		return;
	const unsigned int arrayId = gScrClassMap[inst][classnum].entArrayId;
	if (!arrayId)
		return;
	const unsigned int name = ArrayName(entnum);
	const unsigned int index = FindVariable(inst, arrayId, name);
	if (!index)
		return;
	const unsigned int id = gScrVarGlob[inst].childVariableValue[index].u.value;
	ObjectVariableValue *entry = &gScrVarGlob[inst].objectVariableValue[id];
	SetObjectType(entry, VAR_DEAD_ENTITY);
	AddRefToObject(inst, id);
	entry->u.f.next = (unsigned short)var->freeEntList;
	var->freeEntList = id;
	RemoveVariable(inst, arrayId, name);
}

// 00841B40  clientscript/cscr_variable.cpp:4240 (14050FFE0)
void Scr_FreeEntityList(scriptInstance_t inst)
{
	scrVarPub_t *var = &gScrVarPub[inst];
	while (const unsigned int id = var->freeEntList)
	{
		ObjectVariableValue *entry = &gScrVarGlob[inst].objectVariableValue[id];
		var->freeEntList = entry->u.f.next;
		entry->u.f.next = 0;
		Scr_CancelNotifyList(inst, id);
		if (entry->w.typeAndData & VAR_HAS_CHILDREN)
			ClearObjectInternal(inst, id);
		Scr_FreeThread(inst, (unsigned short)id);
	}
}
#endif
