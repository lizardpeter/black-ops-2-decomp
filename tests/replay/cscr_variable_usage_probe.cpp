// verify_cscr_variable_usage.py. Repeated and cyclic references, a wide child index and the
// sign and truncation of the thread debug comparator.
#include "clientscript/cscr_variable_usage_store.h"

#define MS __attribute__((ms_abi))
scrVarGlob_t gScrVarGlob[SCRIPT_INSTANCE_MAX];
scrVarPub_t gScrVarPub[SCRIPT_INSTANCE_MAX];

namespace
{
using Bits = bitarray<STORE_VARIABLELIST_PARENT_SIZE>;
ObjectVariableValue objects[STORE_VARIABLELIST_PARENT_SIZE];
ObjectVariableChildren lists[STORE_VARIABLELIST_PARENT_SIZE];
ChildVariableValue entries[66001];
struct Result
{
	int status;
	float usage;
	unsigned int visits[3], lookup[2], removed, removals[8], root, nested;
};
static_assert(sizeof(Result) <= 128);
Result *out;
int mode;
}  // namespace

unsigned int FindVariable(scriptInstance_t i, unsigned int parent, unsigned int name)
{
	out->lookup[0] = parent;
	out->lookup[1] = name;
	if (parent == 9) return mode == 0 ? 0 : 1;
	for (unsigned int id = lists[parent].firstChild; id; id = entries[id].nextSibling)
		if (ChildName(&entries[id]) == name) return id;
	return 0;
}
void RemoveVariableValue(scriptInstance_t i, unsigned int parent, unsigned int index)
{
	out->removals[out->removed++] = index;
	unsigned int *link = &lists[parent].firstChild;
	while (*link != index) link = &entries[*link].nextSibling;
	*link = entries[index].nextSibling;
}
extern "C" MS unsigned int FindHook(scriptInstance_t i, unsigned int p, unsigned int n) { return FindVariable(i, p, n); }
extern "C" MS void RemoveHook(scriptInstance_t i, unsigned int p, unsigned int n) { RemoveVariableValue(i, p, n); }

extern "C" void UsageRun(unsigned char *base, unsigned int *r, int op, int inst, int kind, int scenario, Result *result)
{
	out = result;
	mode = scenario;
	auto i = (scriptInstance_t)inst;
	auto &g = (base ? (scrVarGlob_t *)(base + r[4]) : gScrVarGlob)[i];
	(base ? (scrVarPub_t *)(base + r[5]) : gScrVarPub)[i].pauseArrayId = 9;
	g.objectVariableValue = objects;
	g.childVariableValue = entries;
	g.objectVariableChildren = lists;
	ThreadDebugInfo a{}, b{};
	a.posSize = 2;
	b.posSize = mode == 0 ? 1 : mode == 1 ? 3 : 2;
	a.pos[1] = (unsigned char *)0x123400050ULL;
	b.pos[1] = (unsigned char *)(0x123400050ULL + (mode == 2 ? 0x100000000ULL : kind));
	Bits bits;
	if (mode == 3) bits.setBit(31);
	objects[31].w.typeAndData = mode == 0 ? VAR_ENTITY : VAR_ARRAY | VAR_HAS_CHILDREN;
	objects[32].w.typeAndData = mode == 1 ? VAR_OBJECT : VAR_ARRAY;
	objects[32].u.f.prev = mode;
	objects[32767].w.typeAndData = VAR_OBJECT;
	lists[31].firstChild = 2;
	lists[32].firstChild = mode == 1 ? 0 : 4;
	lists[32767].firstChild = 0;
	entries[1].u.value = 32;
	const unsigned int ids[] = {2, 66000, 3, 4, 5};
	for (unsigned int j = 0; j < 5; ++j)
	{
		auto &v = entries[ids[j]];
		v.type = VAR_POINTER;
		v.u.value = j <= 1 ? 32 : 32767;
		v.nextSibling = j == 2 || j == 4 ? 0 : ids[j + 1];
		v.name_lo = 50 + j;
		v.k = 0x11234;
	}
	entries[66000].type = kind;
	entries[4].type = VAR_CODEPOS;
	entries[5].u.value = op == 2 ? 31 : 32767;
	if (base)
	{
		void *fn = base + r[op];
		if (op == 0) out->status = ((int(MS *)(void *, void *))fn)(&a, &b);
		if (op == 1) out->usage = ((float(MS *)(int, int))fn)(i, 31);
		if (op == 2) out->usage = ((float(MS *)(int, Bits &, int))fn)(i, bits, 31);
		if (op == 3) out->status = ((int(MS *)(int, int))fn)(i, 31);
	}
	else
	{
		if (op == 0) out->status = ThreadInfoCompare(&a, &b);
		if (op == 1) out->usage = Scr_GetEndonUsage(i, 31);
		if (op == 2) out->usage = Scr_GetObjectUsage(i, bits, 31);
		if (op == 3) out->status = Scr_MakeValuePrimitive(i, 31);
	}
	out->visits[0] = bits.array[0];
	out->visits[1] = bits.array[1];
	out->visits[2] = bits.array[1023];
	out->root = lists[31].firstChild;
	out->nested = lists[32].firstChild;
}
