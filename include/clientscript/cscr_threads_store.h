// clientscript: object names, thread state and notifications in the Store variable pool.
#pragma once
#ifdef T6_STORE
#include "clientscript/cscr_array_store.h"
#include "clientscript/cscr_vm_internal_store.h"

enum
{
	VAR_CODEPOS = 8,
	VAR_STACK = 11,
	VAR_NOTIFY_THREAD = 0xF,
	VAR_TIME_THREAD = 0x10,
	VAR_CHILD_THREAD = 0x11,
	VAR_DEAD_THREAD = 0x16,
};

constexpr unsigned int OBJECT_KEY_BASE = 0x10000;
constexpr unsigned int NOTIFY_LIST_NAME = 0x18000;
constexpr unsigned int THREAD_STACK_NAME = 0x18001;

inline unsigned int FindObject(scriptInstance_t inst, unsigned int parentId, unsigned int name)
{
	const unsigned int id = FindVariable(inst, parentId, name);
	return gScrVarGlob[inst].childVariableValue[id].u.value;
}
inline void RemoveVariable(scriptInstance_t inst, unsigned int parentId, unsigned int name)
{
	RemoveVariableValue(inst, parentId, FindVariable(inst, parentId, name));
}
inline void SetObjectType(ObjectVariableValue *entry, unsigned int type)
{
	entry->w.typeAndData = (entry->w.typeAndData & ~(unsigned int)VAR_MASK) | type;
}

unsigned int GetArray(scriptInstance_t inst, unsigned int id);
void ClearObjectInternal(scriptInstance_t inst, unsigned int parentId);
void Scr_FreeEntityNum(scriptInstance_t inst, int entnum, unsigned int classnum);
void Scr_FreeEntityList(scriptInstance_t inst);
void VM_CancelNotifyInternal(scriptInstance_t inst, unsigned int notifyListOwnerId, unsigned int startLocalId,
                             unsigned int notifyListId, unsigned int notifyNameListId, unsigned int stringValue);
void VM_CancelNotify(scriptInstance_t inst, unsigned int notifyListOwnerId, unsigned int startLocalId);
void Scr_CancelNotifyList(scriptInstance_t inst, unsigned int notifyListOwnerId);
#endif
