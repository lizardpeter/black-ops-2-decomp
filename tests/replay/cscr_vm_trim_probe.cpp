// verify_cscr_vm_trim.py. Simulate nested script calls with a paused frame, an endon or a
// terminated child. Keep GetArray in the rescheduling path and record its allocation.
#include "clientscript/cscr_stack_store.h"

#include <cstdlib>
#include <cstring>

#define MS __attribute__((ms_abi))
scrVarGlob_t gScrVarGlob[SCRIPT_INSTANCE_MAX];
scrVarPub_t gScrVarPub[SCRIPT_INSTANCE_MAX];
StoreMutex store_scriptPointersMutex;
void **store_scriptPointers;
RefVector *store_memTreeNodes;
unsigned char gClientScriptStubFunction[8], gServerScriptStubFunction[8];

namespace
{
alignas(8) RefVector pool[12];
unsigned char code[16];
void *pointers[16];
unsigned int buckets[STORE_VARIABLELIST_CHILD_BUCKETS];
struct Result
{
	ObjectVariableValue objects[12];
	ChildVariableValue entries[6];
	unsigned int length, events[120], returned, position;
	unsigned char packed[96];
};
static_assert(sizeof(Result) <= 1024);
Result *out;
unsigned int pause;
void Event(unsigned int op, unsigned int a, unsigned int b)
{
	out->events[out->length++] = op;
	out->events[out->length++] = a;
	out->events[out->length++] = b;
}
}  // namespace

unsigned int FindVariable(scriptInstance_t i, unsigned int parent, unsigned int name)
{
	Event(10 + i, parent, name);
	if (parent == 6) return name == OBJECT_KEY_BASE + pause;
	return 3;
}
unsigned int GetVariable(scriptInstance_t i, unsigned int parent, unsigned int name)
{
	Event(20 + i, parent, name);
	return 2;
}
ObjectVariableValue *AllocVariable(scriptInstance_t i, unsigned int &id)
{
	Event(30 + i, out->entries[2].type, 0);
	id = 8;
	return &out->objects[id];
}
unsigned int GetNewVariableIndexInternal2(scriptInstance_t i, unsigned int parent, unsigned int name,
                                          unsigned int *bucket, unsigned int k)
{
	Event(40 + i, parent, name);
	Event(42, bucket - buckets, k);
	return 4;
}
void RemoveVariableValue(scriptInstance_t i, unsigned int p, unsigned int id) { Event(50 + i, p, id); }
void RemoveRefToValue(scriptInstance_t i, int type, unsigned int v) { Event(60 + i, type, v); }
void Scr_KillThread(scriptInstance_t i, unsigned int id) { Event(70 + i, id, 0); }
void Scr_FreeThread(scriptInstance_t i, unsigned short id) { Event(80 + i, id, 0); }
void ClearObjectInternal(scriptInstance_t i, unsigned int id) { Event(90 + i, id, 0); }
void MT_FreeIndex(unsigned int id, int bytes) { Event(100, id, bytes); }
void MT_Free(void *v, int bytes) { Event(101, (RefVector *)v - pool, bytes); }
unsigned int Store_ScriptPointerIndex(const void *p) { Event(102, p == &pool[3], 0); return 222; }
extern "C" int _Mtx_lock(StoreMutex *) { Event(103, 0, 0); return 0; }
extern "C" int _Mtx_unlock(StoreMutex *) { Event(104, 0, 0); return 0; }
namespace std
{
[[noreturn]] void _Throw_C_error(int) { std::abort(); }
}
extern "C" MS unsigned int FindHook(scriptInstance_t i, unsigned int p, unsigned int n) { return FindVariable(i, p, n); }
extern "C" MS unsigned int GetHook(scriptInstance_t i, unsigned int p, unsigned int n) { return GetVariable(i, p, n); }
extern "C" MS ObjectVariableValue *AllocHook(scriptInstance_t i, unsigned int &id) { return AllocVariable(i, id); }
extern "C" MS unsigned int NewHook(scriptInstance_t i, unsigned int p, unsigned int n, unsigned int *b, unsigned int k)
{
	return GetNewVariableIndexInternal2(i, p, n, b, k);
}
extern "C" MS void RemoveHook(scriptInstance_t i, unsigned int p, unsigned int n) { RemoveVariableValue(i, p, n); }
extern "C" MS void DropHook(scriptInstance_t i, int type, unsigned int v) { RemoveRefToValue(i, type, v); }
extern "C" MS void KillHook(scriptInstance_t i, unsigned int id) { Scr_KillThread(i, id); }
extern "C" MS void FreeHook(scriptInstance_t i, unsigned short id) { Scr_FreeThread(i, id); }
extern "C" MS void ClearHook(scriptInstance_t i, unsigned int id) { ClearObjectInternal(i, id); }
extern "C" MS void NodeHook(unsigned int id, int bytes) { MT_FreeIndex(id, bytes); }
extern "C" MS void BufferHook(void *v, int bytes) { MT_Free(v, bytes); }
extern "C" MS unsigned int IndexHook(const void *p) { return Store_ScriptPointerIndex(p); }
extern "C" MS int LockHook(StoreMutex *m) { return _Mtx_lock(m); }
extern "C" MS int UnlockHook(StoreMutex *m) { return _Mtx_unlock(m); }

extern "C" void TrimRun(unsigned char *base, unsigned int *r, int op, int inst, int size, int target, int flags,
                        Result *result)
{
	out = result;
	pause = target;
	auto i = (scriptInstance_t)inst;
	auto &g = (base ? (scrVarGlob_t *)(base + r[3]) : gScrVarGlob)[i];
	auto &v = (base ? (scrVarPub_t *)(base + r[4]) : gScrVarPub)[i];
	(base ? *(RefVector **)(base + r[5]) : store_memTreeNodes) = pool;
	(base ? *(void ***)(base + r[6]) : store_scriptPointers) = pointers;
	g.objectVariableValue = out->objects;
	g.childVariableValue = out->entries;
	g.childVariableBucket = buckets;
	v.pauseArrayId = 6;
	v.timeArrayId = 7;
	v.levelId = 9;
	v.time = 0xA316;
	out->objects[1].w.typeAndData = 0xAAAE;
	out->objects[8].w.typeAndData = VAR_FREE;
	out->objects[8].u.f.next = 11;
	if (flags & 2)
	{
		out->entries[2].type = VAR_POINTER;
		out->entries[2].u.value = 10;
	}
	for (int j = 0; j < 16; ++j) pointers[j] = code + j;
	std::memset(pool, 0, sizeof(pool));
	auto *stack = (VariableStackBuffer *)&pool[3];
	stack->size = size;
	stack->bufLen = 20 + 5 * size;
	stack->pos = code;
	stack->localId = 1;
	for (int j = 0; j < size; ++j)
	{
		auto *buf = stack->buf + 5 * j;
		if (j % 3 == 1)
		{
			*buf = VAR_CODEPOS;
			auto &o = out->objects[stack->localId + 1];
			o.w.typeAndData = (stack->localId << 8) | VAR_CHILD_THREAD | ((flags & 2) ? VAR_HAS_CHILDREN : 0);
			o.u.f.next = stack->localId + 6;
			++stack->localId;
		}
		else *buf = j % 2 ? VAR_STRING : VAR_INTEGER;
		std::memcpy(buf + 1, &j, 4);
	}
	if (base)
	{
		void *fn = base + r[op];
		if (op == 0) ((void(MS *)(int, int, int, void *))fn)(i, target, 1, stack);
		if (op == 1) ((void(MS *)(int, int, void *, bool))fn)(i, 1, stack, flags & 1);
		if (op == 2) out->returned = ((unsigned int(MS *)(int, int))fn)(i, 2);
	}
	else
	{
		if (op == 0) VM_TerminateStack(i, target, 1, stack);
		if (op == 1) VM_TrimStack(i, 1, stack, flags & 1);
		if (op == 2) out->returned = GetArray(i, 2);
	}
	if (stack->pos == (base ? base + r[7] : gServerScriptStubFunction)) out->position = 100;
	else if (stack->pos == (base ? base + r[8] : gClientScriptStubFunction)) out->position = 101;
	else out->position = stack->pos - code;
	std::memcpy(out->packed, (unsigned char *)stack + 8, sizeof(out->packed));
}
