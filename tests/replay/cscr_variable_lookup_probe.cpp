// verify_cscr_variable_lookup.py. Exercise both instances, colliding names and 32-bit child indices.
// The two allocation helpers stop just before the caller's own edits to the sibling list.
#include "clientscript/cscr_internal_store.h"

#include <cstring>

#define MS __attribute__((ms_abi))

scrVarGlob_t gScrVarGlob[SCRIPT_INSTANCE_MAX];
scr_classStruct_t *gScrClassMap[SCRIPT_INSTANCE_MAX];
unsigned int FindEntityId(scriptInstance_t inst, int entnum, unsigned int classnum, LocalClientNum_t client);

namespace
{
constexpr unsigned int parent = 19, classnum = 3;
constexpr unsigned int ids[] = {12, 65539, 27, 70000};
ObjectVariableValue objects[32];
ObjectVariableChildren children[32];
ChildVariableValue entries[70001];
unsigned int buckets[STORE_VARIABLELIST_CHILD_BUCKETS];
scr_classStruct_t classes[4];

struct Result
{
	unsigned int index, head, helper, instance, parentId, name, bucketIndex, key;
	ObjectVariableValue object;
	ObjectVariableChildren siblings;
	ChildVariableValue after[4];
};
Result *out;

unsigned int Insert(unsigned int helper, scriptInstance_t inst, unsigned int parentId, unsigned int name,
                    unsigned int *bucket, unsigned int k)
{
	out->helper = helper;
	out->instance = inst;
	out->parentId = parentId;
	out->name = name;
	out->bucketIndex = bucket - buckets;
	out->key = k;
	entries[ids[3]].next = *bucket;
	*bucket = ids[3];
	return ids[3];
}
}  // namespace

unsigned int GetNewVariableIndexInternal2(scriptInstance_t inst, unsigned int parentId, unsigned int name,
                                          unsigned int *bucket, unsigned int k)
{
	return Insert(2, inst, parentId, name, bucket, k);
}

unsigned int GetNewVariableIndexInternal3(scriptInstance_t inst, unsigned int parentId, unsigned int name,
                                          unsigned int *bucket, unsigned int k)
{
	return Insert(3, inst, parentId, name, bucket, k);
}

extern "C" MS unsigned int Insert2Hook(scriptInstance_t inst, unsigned int parentId, unsigned int name,
                                       unsigned int *bucket, unsigned int k)
{
	return GetNewVariableIndexInternal2(inst, parentId, name, bucket, k);
}

extern "C" MS unsigned int Insert3Hook(scriptInstance_t inst, unsigned int parentId, unsigned int name,
                                       unsigned int *bucket, unsigned int k)
{
	return GetNewVariableIndexInternal3(inst, parentId, name, bucket, k);
}

extern "C" void LookupRun(void *fn, scrVarGlob_t *glob, scr_classStruct_t **map, int op, int instance, int hit,
                          unsigned int name, int client, Result *result)
{
	out = result;
	const scriptInstance_t inst = (scriptInstance_t)instance;
	scrVarGlob_t &g = (glob ? glob : gScrVarGlob)[inst];
	g.childVariableBucket = buckets;
	g.childVariableValue = entries;
	g.objectVariableChildren = children;
	g.objectVariableValue = objects;
	(map ? map : gScrClassMap)[inst] = classes;
	classes[classnum].entArrayId = parent;
	classes[classnum].id = parent + 1;
	int entnum = name;
	if (op == 3)
		name = (0x800000 + entnum + (instance ? 0x700 * client : 0)) & 0xffffff;
	unsigned int bucket = (parent * 101 + name) & 0x1ffff;
	std::memset(buckets, 0, sizeof(buckets));
	for (int i = 0; i < 4; ++i)
	{
		ChildVariableValue &v = entries[ids[i]];
		std::memset(&v, 0xCC, sizeof(v));
		v.k = (parent << 16) | ((name ^ (i == hit ? 0 : (i + 1) << 17)) >> 8);
		v.name_lo = (unsigned char)name;
		v.next = i < 2 ? ids[i + 1] : 0;
		v.prevSibling = i ? ids[i - 1] : 0;
		v.nextSibling = i < 2 ? ids[i + 1] : 0;
		v.u.value = 0x1000 + i;
	}
	const bool empty = hit == -2;
	buckets[bucket] = empty ? 0 : ids[0];
	children[parent] = empty ? ObjectVariableChildren{} : ObjectVariableChildren{ids[0], ids[2]};
	objects[parent].w.typeAndData = 0x3012 | (empty ? 0 : VAR_HAS_CHILDREN);
	using Lookup = unsigned int(MS *)(scriptInstance_t, unsigned int, unsigned int);
	using Entity = unsigned int(MS *)(scriptInstance_t, int, unsigned int, LocalClientNum_t);
	if (op == 3)
		out->index = fn ? ((Entity)fn)(inst, entnum, classnum, (LocalClientNum_t)client)
		                : FindEntityId(inst, entnum, classnum, (LocalClientNum_t)client);
	else if (fn)
		out->index = ((Lookup)fn)(inst, parent, name);
	else if (op == 0)
		out->index = FindVariable(inst, parent, name);
	else if (op == 1)
		out->index = GetNewVariableIndexReverseInternal(inst, parent, name);
	else
		out->index = GetVariable(inst, parent, name);
	out->head = buckets[bucket];
	out->object = objects[parent];
	out->siblings = children[parent];
	for (int i = 0; i < 4; ++i)
		out->after[i] = entries[ids[i]];
}
