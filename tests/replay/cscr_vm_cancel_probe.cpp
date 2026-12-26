// verify_cscr_vm_cancel.py. Link all four cancellation paths together. The helper model tracks
// list sizes, the string reference, pointer resolution and the order of lookup/removal.
#include "clientscript/cscr_stack_store.h"

#include <cstdlib>

#define MS __attribute__((ms_abi))
scrVarGlob_t gScrVarGlob[SCRIPT_INSTANCE_MAX];
scrVarPub_t gScrVarPub[SCRIPT_INSTANCE_MAX];
scrMemTreePub_t scrMemTreePub;
StoreMutex store_scriptPointersMutex;
void **store_scriptPointers;

namespace
{
struct Result
{
	ObjectVariableValue objects[12];
	unsigned int length, events[128], refs;
};
static_assert(sizeof(Result) <= 1024);
Result *out;
VariableStackBuffer stack;
void *pointers[2] = {nullptr, &stack};
int mode;
void Event(unsigned int op, unsigned int a, unsigned int b)
{
	out->events[out->length++] = op;
	out->events[out->length++] = a;
	out->events[out->length++] = b;
}
}  // namespace

unsigned int FindVariable(scriptInstance_t i, unsigned int parent, unsigned int name)
{
	Event(i + 10, parent, name);
	if (parent == 1) return mode == 0 ? 0 : 1;
	if (parent == 6) return mode == 5 ? 0 : 6;
	return parent;
}
void RemoveVariableValue(scriptInstance_t i, unsigned int parent, unsigned int index)
{
	Event(i + 20, parent, index);
	if (parent == 3 && mode >= 4) --out->objects[4].u.f.prev;
	if (parent == 1) mode = 0;
	if (parent == 2 || parent == 3 || parent == 8) --out->objects[parent].u.f.next;
}
void Scr_FreeThread(scriptInstance_t i, unsigned short id) { Event(i + 30, id, 0); }
void SL_FreeString(unsigned int id, RefString *, unsigned int len) { Event(40, id, len); }
void VM_TrimStack(scriptInstance_t i, unsigned int id, VariableStackBuffer *v, bool endon)
{
	Event(i + 50, id, (v == &stack) + 2 * endon);
}
extern "C" int _Mtx_lock(StoreMutex *) { Event(60, 0, 0); return 0; }
extern "C" int _Mtx_unlock(StoreMutex *) { Event(61, 0, 0); return 0; }
namespace std
{
[[noreturn]] void _Throw_C_error(int) { std::abort(); }
}
extern "C" MS unsigned int FindHook(scriptInstance_t i, unsigned int p, unsigned int n) { return FindVariable(i, p, n); }
extern "C" MS void RemoveHook(scriptInstance_t i, unsigned int p, unsigned int n) { RemoveVariableValue(i, p, n); }
extern "C" MS void FreeHook(scriptInstance_t i, unsigned short id) { Scr_FreeThread(i, id); }
extern "C" MS void StringHook(unsigned int id, RefString *v, unsigned int len) { SL_FreeString(id, v, len); }
extern "C" MS void TrimHook(scriptInstance_t i, unsigned int id, VariableStackBuffer *v, bool e)
{
	VM_TrimStack(i, id, v, e);
}
extern "C" MS int LockHook(StoreMutex *m) { return _Mtx_lock(m); }
extern "C" MS int UnlockHook(StoreMutex *m) { return _Mtx_unlock(m); }

extern "C" void CancelRun(unsigned char *base, unsigned int *r, int op, int inst, int scenario, int flags,
                          Result *result)
{
	out = result;
	mode = scenario;
	auto i = (scriptInstance_t)inst;
	auto &g = (base ? (scrVarGlob_t *)(base + r[4]) : gScrVarGlob)[i];
	(base ? (scrVarPub_t *)(base + r[5]) : gScrVarPub)[i].pauseArrayId = 7;
	alignas(8) char pool[24 * 12]{};
	(base ? (scrMemTreePub_t *)(base + r[6]) : &scrMemTreePub)->mt_buffer = pool;
	(base ? *(void ***)(base + r[7]) : store_scriptPointers) = pointers;
	auto *ref = (RefString *)(pool + 24 * 9);
	ref->u.s.refCount = 1 + (flags & 1);
	ref->u.s.byteLen = 4;
	ObjectVariableChildren children[12]{};
	ChildVariableValue values[12]{};
	g.objectVariableValue = out->objects;
	g.objectVariableChildren = children;
	g.childVariableValue = values;
	out->objects[0].u.f.next = 11;
	out->objects[2].u.f.next = 1 + (op != 3 && (flags & 2));
	out->objects[3].u.f.next = 1 + (op != 3 && (flags & 4));
	out->objects[4].w.typeAndData = (9 << 8) | VAR_NOTIFY_THREAD | VAR_HAS_CHILDREN;
	out->objects[4].u.f.next = 5;
	out->objects[4].u.f.prev = (flags >> 1) & 1;
	out->objects[5].w.typeAndData = (6 << 8) | VAR_CHILD_THREAD;
	out->objects[6].w.typeAndData = VAR_THREAD;
	out->objects[8].u.f.next = 1 + !!(flags & 4);
	values[1].u.value = 2;
	children[2].firstChild = mode >= 2 ? 2 : 0;
	values[2].u.value = 3;
	children[3].firstChild = mode >= 3 ? 3 : 0;
	values[3].u.value = 1;
	values[3].type = mode == 3 ? VAR_STACK : VAR_UNDEFINED;
	values[3].k = 0x30100;
	values[3].name_lo = 4;
	values[6].u.value = 1;
	values[7].u.value = 8;
	values[8].u.value = 1;
	if (base)
	{
		void *fn = base + r[op];
		if (op == 0) ((void(MS *)(int, int, int, int, int, int))fn)(i, 1, 4, 2, 3, 9);
		if (op == 1) ((void(MS *)(int, int, int))fn)(i, 1, 4);
		if (op == 2) ((void(MS *)(int, int))fn)(i, 4);
		if (op == 3) ((void(MS *)(int, int))fn)(i, 1);
	}
	else
	{
		if (op == 0) VM_CancelNotifyInternal(i, 1, 4, 2, 3, 9);
		if (op == 1) VM_CancelNotify(i, 1, 4);
		if (op == 2) Scr_CancelWaittill(i, 4);
		if (op == 3) Scr_CancelNotifyList(i, 1);
	}
	out->refs = ref->u.data;
}
