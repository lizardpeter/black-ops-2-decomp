// verify_cscr_variable_threads.py. The pause list starts with zero, one or two endon threads.
// Test entity queue state at notification cancellation, and variable and reference release order.
#include "clientscript/cscr_threads_store.h"

#define MS __attribute__((ms_abi))
scrVarGlob_t gScrVarGlob[SCRIPT_INSTANCE_MAX];
scrVarPub_t gScrVarPub[SCRIPT_INSTANCE_MAX];
scr_classStruct_t *gScrClassMap[SCRIPT_INSTANCE_MAX];

namespace
{
struct Result
{
	ObjectVariableValue objects[16];
	unsigned int length, events[100], head;
};
static_assert(sizeof(Result) <= 1024);
Result *out;
ObjectVariableChildren children[16];
ChildVariableValue values[65540];
scrVarPub_t *var;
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
	Event(10 + i, parent, name);
	if (parent == 1)
		return mode ? 1 : 0;
	if (parent == 2)
		return name == 0x10005 ? 65538 : 65539;
	return mode == 3 ? 3 : 0;
}
void RemoveVariableValue(scriptInstance_t i, unsigned int parent, unsigned int index)
{
	Event(20 + i, parent, index);
	if (parent == 2)
		children[2].firstChild = values[index].nextSibling;
}
void ClearObjectInternal(scriptInstance_t i, unsigned int id)
{
	Event(30 + i, id, out->objects[id].w.typeAndData);
	out->objects[id].w.typeAndData &= ~VAR_HAS_CHILDREN;
}
void Scr_FreeThread(scriptInstance_t i, unsigned short id) { Event(40 + i, id, var->freeEntList); }
void VM_CancelNotify(scriptInstance_t i, unsigned int owner, unsigned int id) { Event(50 + i, owner, id); }
void Scr_CancelNotifyList(scriptInstance_t i, unsigned int id)
{
	Event(60 + i, id, out->objects[id].u.f.next);
	if (mode == 3)
		out->objects[id].w.typeAndData &= ~VAR_HAS_CHILDREN;
}

extern "C" MS unsigned int FindHook(scriptInstance_t i, unsigned int p, unsigned int n) { return FindVariable(i, p, n); }
extern "C" MS void RemoveHook(scriptInstance_t i, unsigned int p, unsigned int n) { RemoveVariableValue(i, p, n); }
extern "C" MS void ClearHook(scriptInstance_t i, unsigned int id) { ClearObjectInternal(i, id); }
extern "C" MS void FreeHook(scriptInstance_t i, unsigned short id) { Scr_FreeThread(i, id); }
extern "C" MS void CancelHook(scriptInstance_t i, unsigned int p, unsigned int id) { VM_CancelNotify(i, p, id); }
extern "C" MS void ListHook(scriptInstance_t i, unsigned int id) { Scr_CancelNotifyList(i, id); }

extern "C" void CleanupRun(unsigned char *base, unsigned int *r, int op, int inst, int scenario, int entnum,
                           Result *result)
{
	out = result;
	mode = scenario;
	auto i = (scriptInstance_t)inst;
	auto &g = (base ? (scrVarGlob_t *)(base + r[3]) : gScrVarGlob)[i];
	var = &(base ? (scrVarPub_t *)(base + r[4]) : gScrVarPub)[i];
	scr_classStruct_t classes[4]{};
	(base ? (scr_classStruct_t **)(base + r[5]) : gScrClassMap)[i] = classes;
	g.objectVariableValue = out->objects;
	g.objectVariableChildren = children;
	g.childVariableValue = values;
	var->bInited = mode != 0;
	var->pauseArrayId = 1;
	var->freeEntList = mode ? 7 : 0;
	classes[3].entArrayId = mode >= 2 ? 9 : 0;
	for (int j = 0; j < 16; ++j)
	{
		auto &o = out->objects[j];
		o.w.typeAndData = (j << 8) | (j < 7 ? VAR_THREAD : VAR_ENTITY);
		o.u.f.prev = j;
		o.u.f.next = 10 + j;
	}
	if (mode & 1) out->objects[4].w.typeAndData |= VAR_HAS_CHILDREN;
	out->objects[7].w.typeAndData |= VAR_HAS_CHILDREN;
	out->objects[7].u.f.next = mode > 1 ? 8 : 0;
	out->objects[8].u.f.next = 0;
	values[1].u.value = 2;
	values[3].u.value = 9;
	children[2].firstChild = mode >= 2 ? 65538 : 0;
	for (unsigned j = 0; j < 2; ++j)
	{
		auto &v = values[65538 + j];
		v.k = 0x20100;
		v.name_lo = 5 + j;
		v.u.value = 13 + j;
		v.nextSibling = !j && mode == 3 ? 65539 : 0;
	}
	if (base)
	{
		void *fn = base + r[op];
		if (op == 0) ((void(MS *)(int, int))fn)(i, 4);
		if (op == 1) ((void(MS *)(int, int, int))fn)(i, entnum, 3);
		if (op == 2) ((void(MS *)(int))fn)(i);
	}
	else
	{
		if (op == 0) Scr_KillThread(i, 4);
		if (op == 1) Scr_FreeEntityNum(i, entnum, 3);
		if (op == 2) Scr_FreeEntityList(i);
	}
	out->head = var->freeEntList;
}
