// verify_cscr_vm_terminate.py. Root and child threads, a second running thread above them and both
// forms of waittill. The cancellation and packed stack helpers log their exact arguments.
#include "clientscript/cscr_stack_store.h"

#include <cstdlib>

#define MS __attribute__((ms_abi))
scrVarGlob_t gScrVarGlob[SCRIPT_INSTANCE_MAX];
scrVarPub_t gScrVarPub[SCRIPT_INSTANCE_MAX];
scrVmPub_t gScrVmPub[SCRIPT_INSTANCE_MAX];
StoreMutex store_scriptPointersMutex;
void **store_scriptPointers;
unsigned char g_EndPos;

namespace
{
struct Result
{
	ObjectVariableValue objects[16];
	unsigned int length, events[96], ended;
};
static_assert(sizeof(Result) <= 640);
Result *out;
VariableStackBuffer stack;
void *pointers[2] = {nullptr, &stack};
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
	return p;
}
void RemoveVariableValue(scriptInstance_t i, unsigned int p, unsigned int id)
{
	Event(20 + i, p, id);
	if (p == 5 || p == 10) --out->objects[p].u.f.next;
}
void VM_CancelNotifyInternal(scriptInstance_t i, unsigned int owner, unsigned int start, unsigned int list,
                             unsigned int names, unsigned int name)
{
	Event(30 + i, owner, start);
	Event(list, names, name);
}
void VM_TerminateStack(scriptInstance_t i, unsigned int local, unsigned int start, VariableStackBuffer *v)
{
	Event(40 + i, local, start);
	Event(42, v == &stack, out->objects[start].w.typeAndData);
}
extern "C" int _Mtx_lock(StoreMutex *) { Event(50, 0, 0); return 0; }
extern "C" int _Mtx_unlock(StoreMutex *) { Event(51, 0, 0); return 0; }
namespace std
{
[[noreturn]] void _Throw_C_error(int) { std::abort(); }
}
extern "C" MS unsigned int FindHook(scriptInstance_t i, unsigned int p, unsigned int n) { return FindVariable(i, p, n); }
extern "C" MS void RemoveHook(scriptInstance_t i, unsigned int p, unsigned int n) { RemoveVariableValue(i, p, n); }
extern "C" MS void CancelHook(scriptInstance_t i, unsigned int o, unsigned int s, unsigned int l, unsigned int n,
                               unsigned int k)
{
	VM_CancelNotifyInternal(i, o, s, l, n, k);
}
extern "C" MS void TerminateHook(scriptInstance_t i, unsigned int l, unsigned int s, VariableStackBuffer *v)
{
	VM_TerminateStack(i, l, s, v);
}
extern "C" MS int LockHook(StoreMutex *m) { return _Mtx_lock(m); }
extern "C" MS int UnlockHook(StoreMutex *m) { return _Mtx_unlock(m); }

extern "C" void TerminateRun(unsigned char *base, unsigned int *r, int op, int inst, int type, int target,
                             int flags, Result *result)
{
	out = result;
	auto i = (scriptInstance_t)inst;
	auto &g = (base ? (scrVarGlob_t *)(base + r[2]) : gScrVarGlob)[i];
	auto &v = (base ? (scrVarPub_t *)(base + r[3]) : gScrVarPub)[i];
	auto &vm = (base ? (scrVmPub_t *)(base + r[4]) : gScrVmPub)[i];
	(base ? *(void ***)(base + r[5]) : store_scriptPointers) = pointers;
	ChildVariableValue entries[16]{};
	g.objectVariableValue = out->objects;
	g.childVariableValue = entries;
	v.pauseArrayId = 4;
	v.timeArrayId = 9;
	v.time = (flags & 1) ? 0x513 : 0x77;
	unsigned int data = type == VAR_NOTIFY_THREAD && (flags & 1) ? 0 : 0x513;
	out->objects[1].w.typeAndData = (data << 8) | VAR_HAS_CHILDREN | type;
	out->objects[1].u.f.next = 12;
	out->objects[2].w.typeAndData = (1 << 8) | VAR_CHILD_THREAD;
	out->objects[3].w.typeAndData = (2 << 8) | VAR_CHILD_THREAD;
	out->objects[5].u.f.next = out->objects[10].u.f.next = (flags & 2) ? 2 : 1;
	out->objects[13].w.typeAndData = VAR_THREAD;
	out->objects[14].w.typeAndData = (13 << 8) | VAR_CHILD_THREAD;
	entries[1].u.value = entries[8].u.value = entries[10].u.value = 1;
	for (int j = 4; j <= 7; ++j) entries[j].u.value = j + 1;
	entries[9].u.value = 10;
	vm.function_count = (flags & 4) ? 6 : 3;
	unsigned int ids[] = {0, 1, 2, 3, 0, 13, 14};
	for (int j = 0; j < 7; ++j)
	{
		vm.function_frame_start[j].fs.localId = ids[j];
		vm.function_frame_start[j].fs.pos = nullptr;
	}
	if (base)
	{
		if (op == 0) ((void(MS *)(int, int, int))(base + r[0]))(i, target, 1);
		else ((void(MS *)(int, int))(base + r[1]))(i, target);
	}
	else
	{
		if (op == 0) Scr_TerminateWaittillThread(i, target, 1);
		else Scr_TerminateThread(i, target);
	}
	for (int j = 0; j < 7; ++j)
		if (vm.function_frame_start[j].fs.pos == (base ? base + r[6] : &g_EndPos))
			out->ended |= 1 << j;
}
