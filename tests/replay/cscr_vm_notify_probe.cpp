// verify_cscr_vm_notify.py. Emulate list mutations at cancellation and expose packed stack bytes,
// matching, notification order and all allocation, reference and scheduling arguments.
#include "clientscript/cscr_stack_store.h"
#include "scr_const.h"

#include <cstdlib>
#include <initializer_list>
#include <cstring>

#define MS __attribute__((ms_abi))
scrVarGlob_t gScrVarGlob[SCRIPT_INSTANCE_MAX];
scrVarPub_t gScrVarPub[SCRIPT_INSTANCE_MAX];
scrVmPub_t gScrVmPub[SCRIPT_INSTANCE_MAX];
scrVmGlob_t gScrVmGlob[SCRIPT_INSTANCE_MAX];
StoreMutex store_scriptPointersMutex;
void **store_scriptPointers;
RefVector *store_memTreeNodes;
scr_const_t scr_const;

namespace
{
unsigned int buckets[STORE_VARIABLELIST_CHILD_BUCKETS];
alignas(8) RefVector pool[20];
unsigned char code[8];
void *pointers[2];
struct Result
{
	ObjectVariableValue objects[16];
	ChildVariableValue entries[16];
	unsigned int length, events[180], evaluating, error, dialog, last, pos, movedPos;
	unsigned char packed[80], moved[80];
};
static_assert(sizeof(Result) <= 1792);
Result *out;
ObjectVariableChildren lists[16];
scrVarPub_t *var;
scrVmGlob_t *glob;
int mode;
void Event(unsigned int op, unsigned int a, unsigned int b)
{
	out->events[out->length++] = op;
	out->events[out->length++] = a;
	out->events[out->length++] = b;
}
void Listen(unsigned int owner, unsigned int name) { Event(1, owner, name); }
void MS ListenHook(unsigned int owner, unsigned int name) { Listen(owner, name); }
}  // namespace

unsigned int FindVariable(scriptInstance_t i, unsigned int p, unsigned int n)
{
	Event(10 + i, p, n);
	if (p == 1 && !mode) return 0;
	if (p == 2 && (mode == 1 || n == 43)) return 0;
	return p;
}
void RemoveVariableValue(scriptInstance_t i, unsigned int p, unsigned int id)
{
	Event(20 + i, p, id);
	if (p == 7) --out->objects[p].u.f.next;
}
void VM_CancelNotifyInternal(scriptInstance_t i, unsigned int owner, unsigned int start, unsigned int list,
                             unsigned int names, unsigned int name)
{
	Event(30 + i, owner, start);
	Event(list, names, name);
	if (start == 4) lists[names].lastChild = 0;
	else out->entries[4].prevSibling = 0;
}
void Scr_FreeThread(scriptInstance_t i, unsigned short id) { Event(40 + i, id, var->evaluate); }
void Scr_TerminateThread(scriptInstance_t i, unsigned int id) { Event(50 + i, id, 0); }
void AddRefToValue(scriptInstance_t i, int t, unsigned int value) { Event(60 + i, t, value); }
void Scr_EvalEquality(scriptInstance_t i, VariableValue *a, VariableValue *b)
{
	Event(70 + i, a->u.pointerValue, b->u.pointerValue);
	a->u.intValue = a->type == b->type && a->u.intValue == b->u.intValue;
	a->type = VAR_INTEGER;
	if (mode == 8)
	{
		var->error_message = "bad types";
		var->error_index = 77;
		glob->dialog_error_message = "dialog";
	}
}
void RuntimeError(scriptInstance_t i, unsigned char *pos, unsigned int, const char *msg, const char *dialog)
{
	Event(80 + i, pos - code, !std::strcmp(msg, "bad types") && !std::strcmp(dialog, "dialog"));
}
unsigned int GetVariable(scriptInstance_t i, unsigned int p, unsigned int n)
{
	Event(90 + i, p, n);
	return 8;
}
ObjectVariableValue *AllocVariable(scriptInstance_t i, unsigned int &id)
{
	Event(100 + i, 0, 0);
	id = 9;
	return &out->objects[id];
}
unsigned int GetNewVariableIndexInternal2(scriptInstance_t i, unsigned int p, unsigned int n,
                                          unsigned int *bucket, unsigned int k)
{
	Event(110 + i, p, n);
	Event(112, bucket - buckets, k);
	return 10;
}
unsigned int Store_ScriptPointerIndex(const void *p)
{
	const int id = (const RefVector *)p - pool;
	Event(120, id, 0);
	return id + 100;
}
int MT_GetSize(int bytes)
{
	Event(130, bytes, 0);
	return bytes <= 24 ? 0 : bytes <= 48 ? 1 : 2;
}
unsigned int MT_AllocIndex(int bytes) { Event(131, bytes, 0); return 10; }
void MT_FreeIndex(unsigned int id, int bytes) { Event(132, id, bytes); }
extern "C" int _Mtx_lock(StoreMutex *) { Event(133, 0, 0); return 0; }
extern "C" int _Mtx_unlock(StoreMutex *) { Event(134, 0, 0); return 0; }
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
extern "C" MS void FreeHook(scriptInstance_t i, unsigned short id) { Scr_FreeThread(i, id); }
extern "C" MS void TerminateHook(scriptInstance_t i, unsigned int id) { Scr_TerminateThread(i, id); }
extern "C" MS void RefHook(scriptInstance_t i, int t, unsigned int v) { AddRefToValue(i, t, v); }
extern "C" MS void EqualHook(scriptInstance_t i, VariableValue *a, VariableValue *b) { Scr_EvalEquality(i, a, b); }
extern "C" MS void ErrorHook(scriptInstance_t i, unsigned char *p, unsigned int idx, const char *m, const char *d)
{
	RuntimeError(i, p, idx, m, d);
}
extern "C" MS unsigned int GetHook(scriptInstance_t i, unsigned int p, unsigned int n) { return GetVariable(i, p, n); }
extern "C" MS ObjectVariableValue *AllocHook(scriptInstance_t i, unsigned int &id) { return AllocVariable(i, id); }
extern "C" MS unsigned int NewHook(scriptInstance_t i, unsigned int p, unsigned int n, unsigned int *b, unsigned int k)
{
	return GetNewVariableIndexInternal2(i, p, n, b, k);
}
extern "C" MS unsigned int IndexHook(const void *p) { return Store_ScriptPointerIndex(p); }
extern "C" MS int SizeHook(int n) { return MT_GetSize(n); }
extern "C" MS unsigned int NodeHook(int n) { return MT_AllocIndex(n); }
extern "C" MS void ReleaseHook(unsigned int id, int n) { MT_FreeIndex(id, n); }
extern "C" MS int LockHook(StoreMutex *m) { return _Mtx_lock(m); }
extern "C" MS int UnlockHook(StoreMutex *m) { return _Mtx_unlock(m); }
extern "C" MS void *CopyHook(void *dst, const void *src, size_t len) { return std::memcpy(dst, src, len); }

extern "C" void NotifyRun(unsigned char *base, unsigned int *r, int inst, int scenario, int count, int flags,
                          int name, Result *result)
{
	out = result;
	mode = scenario;
	auto i = (scriptInstance_t)inst;
	auto &g = (base ? (scrVarGlob_t *)(base + r[1]) : gScrVarGlob)[i];
	var = &(base ? (scrVarPub_t *)(base + r[2]) : gScrVarPub)[i];
	auto &vm = (base ? (scrVmPub_t *)(base + r[3]) : gScrVmPub)[i];
	glob = &(base ? (scrVmGlob_t *)(base + r[4]) : gScrVmGlob)[i];
	(base ? *(RefVector **)(base + r[5]) : store_memTreeNodes) = pool;
	(base ? *(void ***)(base + r[6]) : store_scriptPointers) = pointers;
	auto &strings = base ? *(scr_const_t *)(base + r[7]) : scr_const;
	strings.death = 41;
	strings.disconnect = 42;
	strings.death_or_disconnect = 43;
	vm.notifyListeners[0] = nullptr;
	if (flags & 1) vm.notifyListeners[0] = base ? (decltype(&Listen))ListenHook : Listen;
	g.objectVariableValue = out->objects;
	g.childVariableValue = out->entries;
	g.objectVariableChildren = lists;
	g.childVariableBucket = buckets;
	var->pauseArrayId = 6;
	var->timeArrayId = 8;
	var->time = 0xFE724;
	var->evaluate = false;
	var->error_index = 0;
	var->error_message = glob->dialog_error_message = nullptr;
	out->entries[1].u.value = 2;
	out->entries[2].u.value = 3;
	out->entries[6].u.value = 7;
	out->objects[7].u.f.next = (flags & 2) ? 3 : 1;
	if (flags & 2)
	{
		out->entries[8].type = VAR_POINTER;
		out->entries[8].u.value = 9;
	}
	lists[3].lastChild = mode < 3 ? 0 : 4;
	for (unsigned int j : {4u, 11u})
	{
		out->entries[j].k = 0x30100;
		out->entries[j].name_lo = j;
		out->objects[j].w.typeAndData = VAR_NOTIFY_THREAD | VAR_HAS_CHILDREN | (name << 8);
		out->objects[j].u.f.next = 5;
	}
	out->entries[4].type = mode == 3 ? VAR_UNDEFINED : VAR_STACK;
	out->entries[4].prevSibling = mode == 9 ? 11 : 0;
	out->entries[4].u.value = 1;
	VariableValue params[6]{};
	params[0].type = VAR_PRECODEPOS;
	for (int j = 1; j <= count; ++j) params[j] = {VAR_INTEGER, {100 + j}};
	std::memset(pool, 0, sizeof(pool));
	auto *stack = (VariableStackBuffer *)&pool[2];
	auto *moved = (VariableStackBuffer *)&pool[10];
	pointers[1] = stack;
	code[0] = mode >= 5 ? 0x54 : 0x20;
	code[1] = mode == 10 ? 0 : 2;
	stack->pos = code + 1;
	stack->size = 2;
	stack->bufLen = 30;
	stack->waitTime = 75;
	stack->localId = 13;
	for (int j = 0; j < 2; ++j)
	{
		stack->buf[j * 5] = mode == 7 && j == 0 ? VAR_PRECODEPOS : VAR_INTEGER;
		int val = mode == 6 || mode == 9 ? 70 : 100 + count - j;
		std::memcpy(stack->buf + j * 5 + 1, &val, 4);
	}
	if (base) ((void(MS *)(int, int, int, VariableValue *))(base + r[0]))(i, 1, name, params + count);
	else VM_Notify(i, 1, name, params + count);
	out->evaluating = var->evaluate;
	out->error = var->error_index + !!var->error_message;
	out->dialog = !!glob->dialog_error_message;
	out->last = lists[3].lastChild;
	out->pos = stack->pos - code;
	out->movedPos = moved->pos ? moved->pos - code : 0;
	std::memcpy(out->packed, (unsigned char *)stack + 8, sizeof(out->packed));
	std::memcpy(out->moved, (unsigned char *)moved + 8, sizeof(out->moved));
}
