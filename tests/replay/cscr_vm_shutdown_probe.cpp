// verify_cscr_vm_shutdown.py. Time buckets, pending notifications, live and free objects, and
// full or partial shutdown with or without a running stack.
#include "clientscript/cscr_stack_store.h"
#include "clientscript/cscr_variable_usage_store.h"

#include <cstdlib>
#include <cstring>

#define MS __attribute__((ms_abi))
scrVarGlob_t gScrVarGlob[SCRIPT_INSTANCE_MAX];
scrVarPub_t gScrVarPub[SCRIPT_INSTANCE_MAX];
scrVmPub_t gScrVmPub[SCRIPT_INSTANCE_MAX];
StoreMutex store_scriptPointersMutex;
void **store_scriptPointers;

namespace
{
struct Result
{
	ObjectVariableValue objects[16];
	unsigned int length, events[144], depth, active, time, pause, level, animation, game, pending;
};
static_assert(sizeof(Result) <= 800);
Result *out;
VariableStackBuffer stack;
void *pointers[2] = {nullptr, &stack};
ObjectVariableValue objects[STORE_VARIABLELIST_PARENT_SIZE];
ObjectVariableChildren lists[16];
ChildVariableValue entries[16];
scrVarPub_t *var;
void Event(unsigned int op, unsigned int a, unsigned int b)
{
	out->events[out->length++] = op;
	out->events[out->length++] = a;
	out->events[out->length++] = b;
}
}  // namespace

void Scr_FreeEntityList(scriptInstance_t i) { Event(10 + i, 0, 0); }
void FreeChildValue(scriptInstance_t i, ChildVariableValue *entry, unsigned int id) { Event(20 + i, entry - entries, id); }
int Scr_MakeValuePrimitive(scriptInstance_t i, unsigned int id) { Event(30 + i, id, 0); return 1; }
unsigned int FindVariable(scriptInstance_t i, unsigned int p, unsigned int n)
{
	Event(40 + i, p, n);
	return lists[p].firstChild;
}
void RemoveVariableValue(scriptInstance_t i, unsigned int p, unsigned int id)
{
	Event(50 + i, p, id);
	lists[p].firstChild = entries[id].nextSibling;
}
void VM_TerminateStack(scriptInstance_t i, unsigned int local, unsigned int root, VariableStackBuffer *v)
{
	Event(60 + i, local, root);
	Event(62, v == &stack, objects[local].w.typeAndData);
}
void Scr_FreeThread(scriptInstance_t i, unsigned short id) { Event(70 + i, id, objects[id].u.f.prev--); }
void Scr_CancelNotifyList(scriptInstance_t i, unsigned int id)
{
	Event(80 + i, id, objects[id].u.f.prev);
	if (id == 11) lists[2].firstChild = 0;
}
void ClearObject(scriptInstance_t i, unsigned int id) { Event(90 + i, id, 0); }
void Scr_Init(scriptInstance_t i) { Event(100 + i, var->bInited, 0); }
extern "C" int _Mtx_lock(StoreMutex *) { Event(101, 0, 0); return 0; }
extern "C" int _Mtx_unlock(StoreMutex *) { Event(102, 0, 0); return 0; }
namespace std
{
[[noreturn]] void _Throw_C_error(int) { std::abort(); }
}
extern "C" MS void EntityHook(scriptInstance_t i) { Scr_FreeEntityList(i); }
extern "C" MS void ChildHook(scriptInstance_t i, ChildVariableValue *p, unsigned int id) { FreeChildValue(i, p, id); }
extern "C" MS int PruneHook(scriptInstance_t i, unsigned int id) { return Scr_MakeValuePrimitive(i, id); }
extern "C" MS unsigned int FindHook(scriptInstance_t i, unsigned int p, unsigned int n) { return FindVariable(i, p, n); }
extern "C" MS void RemoveHook(scriptInstance_t i, unsigned int p, unsigned int n) { RemoveVariableValue(i, p, n); }
extern "C" MS void TerminateHook(scriptInstance_t i, unsigned int l, unsigned int s, VariableStackBuffer *v)
{
	VM_TerminateStack(i, l, s, v);
}
extern "C" MS void FreeHook(scriptInstance_t i, unsigned short id) { Scr_FreeThread(i, id); }
extern "C" MS void CancelHook(scriptInstance_t i, unsigned int id) { Scr_CancelNotifyList(i, id); }
extern "C" MS void ClearHook(scriptInstance_t i, unsigned int id) { ClearObject(i, id); }
extern "C" MS void InitHook(scriptInstance_t i) { Scr_Init(i); }
extern "C" MS int LockHook(StoreMutex *m) { return _Mtx_lock(m); }
extern "C" MS int UnlockHook(StoreMutex *m) { return _Mtx_unlock(m); }

extern "C" void ShutdownRun(unsigned char *base, unsigned int *r, int inst, int mode, int complete, int flags,
                            Result *result)
{
	out = result;
	auto i = (scriptInstance_t)inst;
	auto &g = (base ? (scrVarGlob_t *)(base + r[1]) : gScrVarGlob)[i];
	var = &(base ? (scrVarPub_t *)(base + r[2]) : gScrVarPub)[i];
	auto &vm = (base ? (scrVmPub_t *)(base + r[3]) : gScrVmPub)[i];
	(base ? *(void ***)(base + r[4]) : store_scriptPointers) = pointers;
	std::memset(objects, 0, sizeof(objects));
	std::memset(lists, 0, sizeof(lists));
	g.objectVariableValue = objects;
	g.objectVariableChildren = lists;
	g.childVariableValue = entries;
	vm.function_count = flags & 1;
	var->bInited = true;
	var->timeArrayId = mode ? 1 : 0;
	var->pauseArrayId = 2;
	var->levelId = 3;
	var->animId = 4;
	var->gameId = 15;
	entries[15].u.value = 13;
	objects[0].u.f.next = 14;
	for (unsigned int j = 1; j <= 4; ++j)
	{
		objects[j].u.f.prev = (flags & 2) ? j : 0;
		objects[j].w.typeAndData = j == 2 ? VAR_ARRAY : VAR_OBJECT;
	}
	objects[32767].w.typeAndData = VAR_DEAD_ENTITY | VAR_HAS_CHILDREN;
	objects[12].w.typeAndData = VAR_ENTITY;
	if (mode >= 2)
	{
		lists[1].firstChild = 1;
		entries[1].u.value = 5;
		entries[1].nextSibling = 2;
		entries[2].u.value = 6;
		lists[5].firstChild = 3;
		for (unsigned int j = 3; j <= 4; ++j)
		{
			entries[j].u.value = 1;
			entries[j].k = 0x50100;
			entries[j].name_lo = j + 4;
			entries[j].nextSibling = j == 3 ? 4 : 0;
			objects[j + 4].w.typeAndData = VAR_TIME_THREAD | 0x6A80;
		}
	}
	if (mode >= 3)
	{
		lists[2].firstChild = 5;
		entries[5].u.value = 10;
		lists[10].firstChild = 6;
		entries[6].u.value = 11;
	}
	if (base) ((void(MS *)(int, int, bool))(base + r[0]))(i, 1, complete);
	else Scr_ShutdownSystem(i, 1, complete);
	std::memcpy(out->objects, objects, sizeof(out->objects));
	out->active = var->bInited;
	out->depth = vm.function_count;
	out->time = var->timeArrayId;
	out->pause = var->pauseArrayId;
	out->level = var->levelId;
	out->animation = var->animId;
	out->game = var->gameId;
	out->pending = lists[2].firstChild;
}
