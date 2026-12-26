// verify_cscr_vm_resume.py. Drain a real child chain with both due and still waiting stacks.
// The VM body returns an observable string and the array creation path runs GetArray.
#include "clientscript/cscr_stack_store.h"

#include <cstdlib>

#define MS __attribute__((ms_abi))
scrVarGlob_t gScrVarGlob[SCRIPT_INSTANCE_MAX];
scrVarPub_t gScrVarPub[SCRIPT_INSTANCE_MAX];
scrVmPub_t gScrVmPub[SCRIPT_INSTANCE_MAX];
scrVmGlob_t gScrVmGlob[SCRIPT_INSTANCE_MAX];
function_stack_t gFs[SCRIPT_INSTANCE_MAX];
int gThreadCount[SCRIPT_INSTANCE_MAX];
unsigned int store_scriptTimeEnd[SCRIPT_INSTANCE_MAX];
StoreMutex store_scriptPointersMutex;
void **store_scriptPointers;

namespace
{
unsigned int buckets[STORE_VARIABLELIST_CHILD_BUCKETS];
struct Result
{
	ObjectVariableValue objects[12];
	ChildVariableValue entries[12];
	VariableStackBuffer stacks[4];
	unsigned int length, events[120], start, threads, top, initial, added;
};
static_assert(sizeof(Result) <= 1280);
Result *out;
ObjectVariableChildren lists[12];
scrVmPub_t *vm;
void *pointers[4];
void Event(unsigned int op, unsigned int a, unsigned int b)
{
	out->events[out->length++] = op;
	out->events[out->length++] = a;
	out->events[out->length++] = b;
}
}  // namespace

unsigned int FindVariable(scriptInstance_t i, unsigned int p, unsigned int n)
{
	Event(10 + i, p, n);
	return lists[p].firstChild;
}
void RemoveVariableValue(scriptInstance_t i, unsigned int p, unsigned int id)
{
	Event(20 + i, p, id);
	lists[p].firstChild = out->entries[id].nextSibling;
}
void VM_UnarchiveStack(scriptInstance_t i, unsigned int id, const VariableStackBuffer *s)
{
	Event(30 + i, id, s - out->stacks);
	vm[i].stack[1] = {VAR_STRING, {(int)(id + 100)}};
}
unsigned int VM_Execute(scriptInstance_t i)
{
	Event(40 + i, out->objects[5].u.f.prev, 0);
	return 10;
}
void Scr_FreeThread(scriptInstance_t i, unsigned short id) { Event(50 + i, id, 0); }
void RemoveRefToValue(scriptInstance_t i, int t, unsigned int value) { Event(60 + i, t, value); }
unsigned int GetVariable(scriptInstance_t i, unsigned int p, unsigned int n)
{
	Event(70 + i, p, n);
	return 4;
}
ObjectVariableValue *AllocVariable(scriptInstance_t i, unsigned int &id)
{
	Event(80 + i, 0, 0);
	id = 8;
	return &out->objects[id];
}
unsigned int GetNewVariableIndexInternal2(scriptInstance_t i, unsigned int p, unsigned int n,
                                          unsigned int *bucket, unsigned int k)
{
	Event(90 + i, p, n);
	Event(92, bucket - buckets, k);
	return 6 + out->added++;
}
unsigned int Store_ScriptPointerIndex(const void *p) { return 20 + ((const VariableStackBuffer *)p - out->stacks); }
extern "C" unsigned int timeGetTime() { Event(100, 0, 0); return 2100; }
int Sys_Milliseconds() { return timeGetTime() - 2000; }
extern "C" int _Mtx_lock(StoreMutex *) { Event(101, 0, 0); return 0; }
extern "C" int _Mtx_unlock(StoreMutex *) { Event(102, 0, 0); return 0; }
namespace std
{
[[noreturn]] void _Throw_C_error(int) { std::abort(); }
}
extern "C" MS unsigned int FindHook(scriptInstance_t i, unsigned int p, unsigned int n) { return FindVariable(i, p, n); }
extern "C" MS void RemoveHook(scriptInstance_t i, unsigned int p, unsigned int n) { RemoveVariableValue(i, p, n); }
extern "C" MS void RestoreHook(scriptInstance_t i, unsigned int id, const VariableStackBuffer *s)
{
	VM_UnarchiveStack(i, id, s);
}
extern "C" MS unsigned int RunHook(scriptInstance_t i) { return VM_Execute(i); }
extern "C" MS void FreeHook(scriptInstance_t i, unsigned short id) { Scr_FreeThread(i, id); }
extern "C" MS void DropHook(scriptInstance_t i, int t, unsigned int v) { RemoveRefToValue(i, t, v); }
extern "C" MS unsigned int GetHook(scriptInstance_t i, unsigned int p, unsigned int n) { return GetVariable(i, p, n); }
extern "C" MS ObjectVariableValue *AllocHook(scriptInstance_t i, unsigned int &id) { return AllocVariable(i, id); }
extern "C" MS unsigned int NewHook(scriptInstance_t i, unsigned int p, unsigned int n, unsigned int *b, unsigned int k)
{
	return GetNewVariableIndexInternal2(i, p, n, b, k);
}
extern "C" MS unsigned int IndexHook(const void *p) { return Store_ScriptPointerIndex(p); }
extern "C" MS int LockHook(StoreMutex *m) { return _Mtx_lock(m); }
extern "C" MS int UnlockHook(StoreMutex *m) { return _Mtx_unlock(m); }
extern "C" MS unsigned int ClockHook() { return timeGetTime(); }

extern "C" void ResumeRun(unsigned char *base, unsigned int *r, int inst, int count, int wait, int flags,
                          Result *result)
{
	out = result;
	auto i = (scriptInstance_t)inst;
	auto &g = (base ? (scrVarGlob_t *)(base + r[1]) : gScrVarGlob)[i];
	auto &v = (base ? (scrVarPub_t *)(base + r[2]) : gScrVarPub)[i];
	vm = base ? (scrVmPub_t *)(base + r[3]) : gScrVmPub;
	auto &glob = (base ? (scrVmGlob_t *)(base + r[4]) : gScrVmGlob)[i];
	auto &fs = (base ? (function_stack_t *)(base + r[5]) : gFs)[i];
	auto &threads = (base ? (int *)(base + r[6]) : gThreadCount)[i];
	(base ? (unsigned int *)(base + r[7]) : store_scriptTimeEnd)[i] = 2080;
	(base ? *(void ***)(base + r[8]) : store_scriptPointers) = pointers;
	if (base)
	{
		*(int *)(base + r[9]) = 1;
		*(int *)(base + r[10]) = 2000;
	}
	threads = 71;
	glob.starttime = -1;
	fs.startTop = vm[i].top = vm[i].stack + 4;
	g.objectVariableValue = out->objects;
	g.childVariableValue = out->entries;
	g.objectVariableChildren = lists;
	g.childVariableBucket = buckets;
	v.timeArrayId = 6;
	v.time = (flags & 1) ? 0xFFFFFF : 27;
	v.tempVariable = 5;
	out->entries[5].type = VAR_POINTER;
	out->entries[5].u.value = 9;
	if (flags & 2)
	{
		out->entries[4].type = VAR_POINTER;
		out->entries[4].u.value = 7;
	}
	lists[5].firstChild = count ? 1 : 0;
	for (int j = 1; j <= count; ++j)
	{
		auto &entry = out->entries[j];
		entry.u.value = j;
		entry.k = 0x50100;
		entry.name_lo = j;
		entry.nextSibling = j == count ? 0 : j + 1;
		out->objects[j].w.typeAndData = VAR_TIME_THREAD | (j % 2 ? VAR_HAS_CHILDREN : 0);
		pointers[j] = &out->stacks[j];
		out->stacks[j].waitTime = j == 1 ? wait : (j == 2 ? 100 : 0);
	}
	if (base) ((void(MS *)(int, int))(base + r[0]))(i, 5);
	else VM_Resume(i, 5);
	out->threads = threads;
	out->start = glob.starttime;
	out->top = vm[i].top - vm[i].stack;
	out->initial = fs.startTop - vm[i].stack;
}
