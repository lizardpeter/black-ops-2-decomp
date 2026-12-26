// verify_cscr_vm_archive.py. Real packed stack bytes, live frame stack and local sibling chains.
// Only allocation and pointer table operations are substituted.
#include "clientscript/cscr_stack_store.h"

#include <cstdlib>
#include <cstring>

#define MS __attribute__((ms_abi))
scrVarGlob_t gScrVarGlob[SCRIPT_INSTANCE_MAX];
scrVmPub_t gScrVmPub[SCRIPT_INSTANCE_MAX];
function_stack_t gFs[SCRIPT_INSTANCE_MAX];
StoreMutex store_scriptPointersMutex;
void **store_scriptPointers;
RefVector *store_memTreeNodes;

namespace
{
alignas(8) RefVector pool[16];
unsigned char code[16];
void *pointers[16];
ChildVariableValue children[66001];
struct Result
{
	unsigned int allocated, freed, bytes, count, frame, locals, root, node, savedFrame, savedLocals;
	unsigned int savedCount, top, id, vars, locks, unlocks, handles, pos;
	unsigned int localsStack[32];
	ObjectVariableValue objects[8];
	function_frame_t frames[8];
	VariableValue stack[16];
	unsigned char packed[128];
};
static_assert(sizeof(Result) <= 1024);
Result *out;
}  // namespace

unsigned int MT_AllocIndex(int bytes) { out->allocated = bytes; return 3; }
void MT_FreeIndex(unsigned int node, int bytes) { out->freed = node; out->bytes = bytes; }
unsigned int Store_ScriptPointerIndex(const void *p)
{
	++out->handles;
	return (const unsigned char *)p - code;
}
extern "C" int _Mtx_lock(StoreMutex *) { ++out->locks; return 0; }
extern "C" int _Mtx_unlock(StoreMutex *) { ++out->unlocks; return 0; }
namespace std
{
[[noreturn]] void _Throw_C_error(int) { std::abort(); }
}
extern "C" MS unsigned int AllocHook(int len) { return MT_AllocIndex(len); }
extern "C" MS void FreeHook(unsigned int id, int bytes) { MT_FreeIndex(id, bytes); }
extern "C" MS unsigned int IndexHook(const void *p) { return Store_ScriptPointerIndex(p); }
extern "C" MS int LockHook(StoreMutex *m) { return _Mtx_lock(m); }
extern "C" MS int UnlockHook(StoreMutex *m) { return _Mtx_unlock(m); }

extern "C" void ArchiveRun(unsigned char *base, unsigned int *r, int instance, int size, int mask,
                           int vars, int op, Result *result)
{
	out = result;
	auto i = (scriptInstance_t)instance;
	auto &g = (base ? (scrVarGlob_t *)(base + r[3]) : gScrVarGlob)[i];
	auto &vm = (base ? (scrVmPub_t *)(base + r[4]) : gScrVmPub)[i];
	auto &fs = (base ? (function_stack_t *)(base + r[5]) : gFs)[i];
	(base ? *(RefVector **)(base + r[6]) : store_memTreeNodes) = pool;
	(base ? *(void ***)(base + r[7]) : store_scriptPointers) = pointers;
	std::memset(pool, 0xCC, sizeof(pool));
	std::memset(&vm, 0, sizeof(vm));
	fs = {};
	g.objectVariableValue = out->objects;
	g.childVariableValue = children;
	ObjectVariableChildren lists[8]{};
	g.objectVariableChildren = lists;
	int depth = 1;
	for (int j = 1; j <= size; ++j)
	{
		bool marker = mask & (1 << (j - 1));
		if (marker) ++depth;
		vm.stack[j] = {marker ? VAR_CODEPOS : (j % 2 ? VAR_STRING : VAR_INTEGER), {110 + j}};
	}
	for (int j = 0; j < 16; ++j) pointers[j] = code + j;
	for (int j = 1; j <= depth; ++j)
	{
		vm.function_frame_start[j].fs.pos = code + j;
		vm.function_frame_start[j].fs.localVarCount = vars;
		out->objects[j].w.typeAndData = j == 1 ? VAR_TIME_THREAD | VAR_HAS_CHILDREN | 0x17800 :
		                                            VAR_CHILD_THREAD | ((j - 1) << 8);
		for (int k = 0; k < vars; ++k)
		{
			unsigned int id = k == 0 ? 65900 + j : 10 * j + k;
			children[id].prevSibling = lists[j].lastChild;
			lists[j].lastChild = id;
		}
	}
	vm.localVars = out->localsStack + 1;
	if (op == 1)
	{
		if (base) out->vars = ((int(MS *)(int, int))(base + r[1]))(i, depth);
		else out->vars = Scr_AddLocalVars(i, depth);
		out->locals = vm.localVars - out->localsStack;
		return;
	}
	vm.localVars += vars * depth;
	vm.function_frame = vm.function_frame_start + depth;
	vm.function_count = depth;
	unsigned int localId = depth;
	VariableStackBuffer *saved;
	if (base)
	{
		using Archive = VariableStackBuffer *(MS *)(int, VariableValue *, VariableValue *, unsigned char *, int, unsigned int *);
		saved = ((Archive)(base + r[0]))(i, vm.stack + size, vm.stack, code + 10, vars, &localId);
	}
	else saved = VM_ArchiveStack(i, vm.stack + size, vm.stack, code + 10, vars, &localId);
	out->root = localId;
	out->node = (RefVector *)saved - pool;
	out->savedFrame = vm.function_frame - vm.function_frame_start;
	out->savedCount = vm.function_count;
	out->savedLocals = vm.localVars - out->localsStack;
	std::memcpy(out->packed, saved, sizeof(out->packed));
	std::memset(vm.stack, 0xA3, sizeof(vm.stack));
	std::memset(vm.function_frame_start, 0x34, sizeof(vm.function_frame_start));
	fs.startTop = vm.stack;
	if (base)
		((void(MS *)(int, int, const VariableStackBuffer *))(base + r[2]))(i, localId, saved);
	else VM_UnarchiveStack(i, localId, saved);
	out->count = vm.function_count;
	out->frame = vm.function_frame - vm.function_frame_start;
	out->locals = vm.localVars - out->localsStack;
	out->top = fs.top - vm.stack;
	out->id = fs.localId;
	out->vars = fs.localVarCount;
	out->pos = fs.pos - code;
	std::memcpy(out->frames, vm.function_frame_start, sizeof(out->frames));
	std::memcpy(out->stack, vm.stack, sizeof(out->stack));
}
