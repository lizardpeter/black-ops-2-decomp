// verify_cscr_variable_insert.py. The insertion fixture keeps the sibling list in descending key order.
#include "clientscript/cscr_variable_insert_store.h"
#include <cstring>

#define MS __attribute__((ms_abi))
scrVarGlob_t gScrVarGlob[SCRIPT_INSTANCE_MAX];
scrVarPub_t gScrVarPub[SCRIPT_INSTANCE_MAX];

namespace
{
unsigned int buckets[STORE_VARIABLELIST_CHILD_BUCKETS];
struct Result
{
	ChildVariableValue entries[8];
	ObjectVariableValue objects[8];
	unsigned int game, calls, add, value, drop, old, parent, key, bucket, match, lookup, index;
};
static_assert(sizeof(Result) <= 384);
Result *out;
}  // namespace

ChildVariableValue *AllocChildVariable(scriptInstance_t i, unsigned int &id)
{
	++out->calls;
	id = 1;
	return &out->entries[id];
}
ObjectVariableValue *AllocVariable(scriptInstance_t i, unsigned int &id)
{
	++out->calls;
	id = 2;
	return &out->objects[id];
}
void AddRefToValue(scriptInstance_t i, int t, unsigned int v) { out->add = t; out->value = v; }
void RemoveRefToValue(scriptInstance_t i, int t, unsigned int v) { out->drop = t; out->old = v; }
unsigned int GetNewVariableIndexInternal2(scriptInstance_t i, unsigned int p, unsigned int n, unsigned int *b, unsigned int k)
{
	out->parent = p;
	out->key = n;
	out->bucket = b - buckets;
	out->match = k;
	return 5;
}
unsigned int Scr_FindArrayIndex(scriptInstance_t i, unsigned int p, VariableValue *v)
{
	out->lookup = v->type;
	out->index = v->u.pointerValue;
	return out->index + 1;
}
extern "C" MS ChildVariableValue *ChildHook(scriptInstance_t i, unsigned int &id) { return AllocChildVariable(i, id); }
extern "C" MS ObjectVariableValue *ObjectHook(scriptInstance_t i, unsigned int &id) { return AllocVariable(i, id); }
extern "C" MS void AddHook(scriptInstance_t i, int t, unsigned int v) { AddRefToValue(i, t, v); }
extern "C" MS void DropHook(scriptInstance_t i, int t, unsigned int v) { RemoveRefToValue(i, t, v); }
extern "C" MS unsigned int NewHook(scriptInstance_t i, unsigned int p, unsigned int n, unsigned int *b, unsigned int k)
{
	return GetNewVariableIndexInternal2(i, p, n, b, k);
}
extern "C" MS unsigned int FindHook(scriptInstance_t i, unsigned int p, VariableValue *v) { return Scr_FindArrayIndex(i, p, v); }

extern "C" void InsertRun(unsigned char *base, unsigned int *r, int op, int inst, int index, int kind, Result *result)
{
	out = result;
	auto i = (scriptInstance_t)inst;
	auto &g = (base ? (scrVarGlob_t *)(base + r[2]) : gScrVarGlob)[i];
	auto &v = (base ? (scrVarPub_t *)(base + r[3]) : gScrVarPub)[i];
	g.objectVariableValue = out->objects;
	g.childVariableValue = out->entries;
	g.childVariableBucket = buckets;
	v.gameId = index;
	std::memset(out->entries, 0xCC, sizeof(out->entries));
	out->objects[2].u.f.next = 4;
	for (int j = 1; j <= 5; ++j)
	{
		auto &entry = out->entries[j];
		entry.type = j;
		entry.u.value = j * 100;
		entry.u.f.next = j * 55;
		entry.nextSibling = j - 1;
	}
	VariableValue value{kind, {81}};
	if (base)
	{
		if (!op) ((void(MS *)(int))(base + r[0]))(i);
		else ((void(MS *)(int, int, int, VariableValue *))(base + r[1]))(i, 2, index, &value);
	}
	else
	{
		if (!op) Scr_AllocGameVariable(i);
		else ArrayInsertVariable(i, 2, index, &value);
	}
	out->game = v.gameId;
}
