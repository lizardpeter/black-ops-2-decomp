// verify_cscr_variable_compare.py. Real coercions and script string lifetimes, including the
// release of the last reference to a text and replication of a numeric operand as a vector.
#include "clientscript/cscr_compare_store.h"

#include <cstring>

#define MS __attribute__((ms_abi))
scrMemTreePub_t scrMemTreePub;
RefVector *store_memTreeNodes;

namespace
{
RefVector nodes[12];
struct Result
{
	VariableValue a, b;
	unsigned int errors, allocated, freed, index, refs[4];
	RefVector vec;
};
static_assert(sizeof(Result) <= 96);
Result *out;
}  // namespace

void Scr_UnmatchingTypesError(scriptInstance_t i, VariableValue *a, VariableValue *b)
{
	out->errors += 1 + i;
}
unsigned int MT_AllocIndex(int bytes) { out->allocated = bytes; return 10; }
void SL_FreeString(unsigned int id, RefString *, unsigned int len) { out->freed = out->freed * 1000 + 100 * id + len; }
unsigned int Store_ScriptPointerIndex(const void *p) { out->index = p == nodes[10].vec; return 33; }
extern "C" MS void ErrorHook(scriptInstance_t i, VariableValue *a, VariableValue *b) { Scr_UnmatchingTypesError(i, a, b); }
extern "C" MS unsigned int AllocHook(int bytes) { return MT_AllocIndex(bytes); }
extern "C" MS unsigned int IndexHook(const void *p) { return Store_ScriptPointerIndex(p); }
extern "C" MS void FreeHook(unsigned int id, RefString *v, unsigned int len) { SL_FreeString(id, v, len); }

extern "C" void CompareRun(unsigned char *base, unsigned int *r, int op, int inst, int a, int b, int x, int y,
                           Result *result)
{
	out = result;
	auto i = (scriptInstance_t)inst;
	(base ? (scrMemTreePub_t *)(base + r[3]) : &scrMemTreePub)->mt_buffer = (char *)nodes;
	(base ? *(RefVector **)(base + r[4]) : store_memTreeNodes) = nodes;
	std::memset(nodes, 0xAA, sizeof(nodes));
	const char *strings[4] = {"abc", "ab", "abc", "\xC0"};
	for (unsigned int j = 1; j <= 4; ++j)
	{
		auto *ref = (RefString *)&nodes[j];
		ref->u.s.refCount = j == 1 || x == y ? 2 : 1;
		ref->u.s.byteLen = std::strlen(strings[j - 1]) + 1;
		std::strcpy(ref->str, strings[j - 1]);
	}
	out->a = {a, {x}};
	out->b = {b, {y}};
	if (base)
	{
		if (op == 0)
			((void(MS *)(int, VariableValue *, VariableValue *, int, int))(base + r[0]))(i, &out->a, &out->b, a, b);
		else
			((void(MS *)(int, VariableValue *, VariableValue *))(base + r[op]))(i, &out->a, &out->b);
	}
	else
	{
		if (op == 0) Scr_CastWeakerPair2(i, &out->a, &out->b, a, b);
		if (op == 1) Scr_EvalLess(i, &out->a, &out->b);
		if (op == 2) Scr_EvalGreater(i, &out->a, &out->b);
	}
	out->vec = nodes[10];
	for (int j = 0; j < 4; ++j) out->refs[j] = ((RefString *)&nodes[j + 1])->u.s.refCount;
}
