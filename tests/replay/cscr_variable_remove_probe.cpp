// verify_cscr_variable_remove.py. Link the existing Store FreeChildValue and stop at RemoveRefToValue:
// its calls see the parent and sibling list as each individual key and value is released.
#include "clientscript/cscr_internal_store.h"

#include <cstring>

#define MS __attribute__((ms_abi))

scrVarGlob_t gScrVarGlob[SCRIPT_INSTANCE_MAX];
void FreeChildValuePart1(scriptInstance_t inst, ChildVariableValue *entry, unsigned int index,
                         ObjectVariableValue *parent);
void ClearObjectInternal(scriptInstance_t inst, unsigned int parentId);
void RemoveRefToValue(scriptInstance_t inst, VariableValue *value);

namespace
{
constexpr unsigned int parent = 7;
constexpr unsigned int ids[] = {14, 67103, 19, 21};
ObjectVariableValue objects[12];
ObjectVariableChildren children[12];
ChildVariableValue entries[67104];
unsigned int buckets[STORE_VARIABLELIST_CHILD_BUCKETS];
struct Release
{
	unsigned int inst, type, value, parentRefs, first, last;
};
struct Result
{
	Release releases[6];
	unsigned int calls, head;
	ObjectVariableValue parentState, freeHead, freeNext;
	ObjectVariableChildren list;
	ChildVariableValue nodes[5];
};
Result *out;
}  // namespace

void RemoveRefToValue(scriptInstance_t inst, int type, unsigned int value)
{
	auto &p = objects[parent];
	out->releases[out->calls++] = {(unsigned int)inst, (unsigned int)type, value, p.u.f.prev,
	                               children[parent].firstChild, children[parent].lastChild};
	if (type == VAR_POINTER && value == parent)
		--p.u.f.prev;
}

extern "C" MS void ReleaseHook(scriptInstance_t inst, int type, unsigned int value)
{
	RemoveRefToValue(inst, type, value);
}

extern "C" void RemoveRun(void *fn, scrVarGlob_t *globals, int op, int instance, unsigned int name, int count,
                          int slot, bool array, bool self, Result *result)
{
	out = result;
	scriptInstance_t inst = (scriptInstance_t)instance;
	scrVarGlob_t &g = (globals ? globals : gScrVarGlob)[instance];
	g.objectVariableValue = objects;
	g.objectVariableChildren = children;
	g.childVariableBucket = buckets;
	g.childVariableValue = entries;
	std::memset(objects, 0, sizeof(objects));
	std::memset(buckets, 0, sizeof(buckets));
	objects[0].u.f.next = 10;
	objects[parent].u.f.next = count;
	objects[parent].u.f.prev = self ? 0 : 4;
	objects[parent].w.typeAndData = 0xAB00 | (array ? VAR_ARRAY : VAR_OBJECT) | (count ? VAR_HAS_CHILDREN : 0);
	children[parent] = count ? ObjectVariableChildren{ids[0], ids[count - 1]} : ObjectVariableChildren{};
	std::memset(&entries[0], 0, sizeof(entries[0]));
	entries[0].u.f.next = ids[3];
	unsigned int bucket = (101 * parent + name) & 0x1ffff;
	for (int i = 0; i < 4; ++i)
	{
		ChildVariableValue &v = entries[ids[i]];
		std::memset(&v, 0xCC, sizeof(v));
		if (i >= count)
			continue;
		unsigned int key = name ^ (i << 17);
		v.k = (parent << 16) | (key >> 8);
		v.name_lo = (unsigned char)key;
		v.next = buckets[bucket];
		buckets[bucket] = ids[i];
		v.nextSibling = i + 1 < count ? ids[i + 1] : 0;
		v.prevSibling = i ? ids[i - 1] : 0;
		v.type = self && i == 0 ? VAR_POINTER : VAR_STRING;
		v.u.value = self && i == 0 ? parent : 300 + i;
	}

	unsigned int id = ids[slot];
	if (op == 0)
	{
		VariableValue value;
		value.type = VAR_INTEGER;
		value.u.pointerValue = name;
		if (fn)
			((void(MS *)(scriptInstance_t, VariableValue *))fn)(inst, &value);
		else
			RemoveRefToValue(inst, &value);
	}
	else if (op == 1)
	{
		using Part1 = void(MS *)(scriptInstance_t, ChildVariableValue *, unsigned int, ObjectVariableValue *);
		if (fn)
			((Part1)fn)(inst, &entries[id], id, &objects[parent]);
		else
			FreeChildValuePart1(inst, &entries[id], id, &objects[parent]);
	}
	else if (op == 2)
	{
		if (fn)
			((void(MS *)(scriptInstance_t, unsigned int, unsigned int))fn)(inst, parent, id);
		else
			RemoveVariableValue(inst, parent, id);
	}
	else if (fn)
		((void(MS *)(scriptInstance_t, unsigned int))fn)(inst, parent);
	else if (op == 3)
		ClearObjectInternal(inst, parent);
	else
		ClearObject(inst, parent);

	out->head = buckets[bucket];
	out->parentState = objects[parent];
	out->freeHead = objects[0];
	out->freeNext = objects[10];
	out->list = children[parent];
	out->nodes[0] = entries[0];
	for (int i = 0; i < 4; ++i)
		out->nodes[i + 1] = entries[ids[i]];
}
