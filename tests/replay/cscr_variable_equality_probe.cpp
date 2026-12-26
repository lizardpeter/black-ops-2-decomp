// verify_cscr_variable_equality.py. Vary sharing, references, vector component order, script
// function aliases, type errors and array equality during expression evaluation.
#include "clientscript/cscr_compare_store.h"

#include <cstdlib>
#include <cstring>

#define MS __attribute__((ms_abi))
scrMemTreePub_t scrMemTreePub;
RefVector *store_memTreeNodes;
scrVarGlob_t gScrVarGlob[SCRIPT_INSTANCE_MAX];
scrVarPub_t gScrVarPub[SCRIPT_INSTANCE_MAX];
StoreMutex store_scriptPointersMutex;
void **store_scriptPointers;

namespace
{
RefVector nodes[12];
void *pointers[6];
struct Result
{
	VariableValue a, b;
	unsigned int errors, refs, freed, locks, unlocks, nodes, allocated;
	RefVector vectors[4];
};
static_assert(sizeof(Result) <= 160);
Result *out;
}  // namespace

void Scr_UnmatchingTypesError(scriptInstance_t i, VariableValue *, VariableValue *) { out->errors += 1 + i; }
void Scr_FreeThread(scriptInstance_t i, unsigned short id) { out->refs = out->refs * 10 + id; }
void SL_FreeString(unsigned int id, RefString *, unsigned int len) { out->freed = out->freed * 1000 + 100 * id + len; }
void MT_FreeIndex(unsigned int id, int bytes) { out->nodes = out->nodes * 1000 + 100 * id + bytes; }
unsigned int MT_AllocIndex(int bytes) { out->allocated = bytes; return 4; }
unsigned int Store_ScriptPointerIndex(const void *p) { return p == nodes[4].vec ? 4 : 0; }
extern "C" int _Mtx_lock(StoreMutex *) { ++out->locks; return 0; }
extern "C" int _Mtx_unlock(StoreMutex *) { ++out->unlocks; return 0; }
namespace std
{
[[noreturn]] void _Throw_C_error(int) { std::abort(); }
}
extern "C" MS void ErrorHook(scriptInstance_t i, VariableValue *a, VariableValue *b) { Scr_UnmatchingTypesError(i, a, b); }
extern "C" MS void FreeHook(scriptInstance_t i, unsigned short id) { Scr_FreeThread(i, id); }
extern "C" MS void StringHook(unsigned int id, RefString *v, unsigned int len) { SL_FreeString(id, v, len); }
extern "C" MS void NodeHook(unsigned int id, int bytes) { MT_FreeIndex(id, bytes); }
extern "C" MS unsigned int AllocHook(int bytes) { return MT_AllocIndex(bytes); }
extern "C" MS unsigned int IndexHook(const void *p) { return Store_ScriptPointerIndex(p); }
extern "C" MS int LockHook(StoreMutex *m) { return _Mtx_lock(m); }
extern "C" MS int UnlockHook(StoreMutex *m) { return _Mtx_unlock(m); }

extern "C" void EqualityRun(unsigned char *base, unsigned int *r, int inst, int a, int b, int x, int y, int flags,
                            Result *result)
{
	out = result;
	auto i = (scriptInstance_t)inst;
	ObjectVariableValue objects[6]{};
	(base ? (scrVarGlob_t *)(base + r[1]) : gScrVarGlob)[i].objectVariableValue = objects;
	(base ? (scrVarPub_t *)(base + r[2]) : gScrVarPub)[i].evaluate = flags & 1;
	(base ? (scrMemTreePub_t *)(base + r[3]) : &scrMemTreePub)->mt_buffer = (char *)nodes;
	(base ? *(RefVector **)(base + r[4]) : store_memTreeNodes) = nodes;
	(base ? *(void ***)(base + r[5]) : store_scriptPointers) = pointers;
	std::memset(nodes, 0, sizeof(nodes));
	for (int j = 1; j <= 4; ++j)
	{
		pointers[j] = nodes[j].vec;
		objects[j].w.typeAndData = j == 2 ? VAR_ARRAY : VAR_ENTITY;
		if (a == VAR_STRING || a == VAR_ISTRING)
		{
			auto *ref = (RefString *)&nodes[j];
			ref->u.s.refCount = x == y ? 2 : 1;
			ref->u.s.byteLen = 2;
			ref->str[0] = 'a';
		}
		else
		{
			nodes[j].refCount = x == y || (flags & 1);
			nodes[j].isPrecompiled = !!(flags & 2);
			for (int k = 0; k < 3; ++k) nodes[j].vec[k] = 1.0f;
		}
	}
	if (a == VAR_FUNCTION && (flags & 1)) pointers[2] = pointers[1];
	if (a == VAR_VECTOR)
	{
		unsigned int bits = flags & 4 ? 0x7FC00000 : 0x40000000;
		std::memcpy(&nodes[2].vec[flags % 3], &bits, 4);
	}
	out->a = {a, {x}};
	out->b = {b, {y}};
	if (base) ((void(MS *)(int, VariableValue *, VariableValue *))(base + r[0]))(i, &out->a, &out->b);
	else Scr_EvalEquality(i, &out->a, &out->b);
	std::memcpy(out->vectors, nodes + 1, sizeof(out->vectors));
}
