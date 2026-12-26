// verify_cscr_variable_pointer.py. Call the Store's own balanced-tree insertion on both sides.
// Vector growth stays at the call boundary. Record the handle order, tree shape and lock traffic.
#include "clientscript/cscr_internal_store.h"
#include "clientscript/cscr_pointer_store.h"

#include <csetjmp>
#include <cstdlib>
#include <cstring>

#define MS __attribute__((ms_abi))

// replay.build supplies weak storage for unlinked C++ runtime symbols. Back the tree nodes with the host heap.
void *operator new(__SIZE_TYPE__ n) { return std::malloc(n); }
void operator delete(void *p) noexcept { std::free(p); }

StoreMutex store_scriptPointersMutex;
StoreScriptPointerMap store_scriptPointerMap;
void **store_scriptPointers;
void **store_scriptPointersEnd;
void **store_scriptPointersCapacity;
scrVarGlob_t gScrVarGlob[SCRIPT_INSTANCE_MAX];
scrMemTreePub_t scrMemTreePub;

namespace
{
constexpr unsigned int slots = 16;
struct Result
{
	unsigned int locks, unlocks, invalidMutex, error, growth, treeSize, vectorSize;
	unsigned int handles[slots], values[slots], parents[slots], colors[slots];
	unsigned int objectData, stringData, vectorData;
};
using Insert = void(MS *)(StoreScriptPointerMap *, const StoreScriptInsertPosition *, StoreScriptPointerNode *);
Insert insert;
StoreMutex *mutex;
void ***end;
void ***capacity;
void *pointers[slots];
unsigned char keys[slots];
Result *out;
std::jmp_buf trap;
int lockError;
}  // namespace

extern "C" int _Mtx_lock(StoreMutex *m)
{
	out->invalidMutex += m != mutex;
	++out->locks;
	return lockError;
}

extern "C" int _Mtx_unlock(StoreMutex *m)
{
	out->invalidMutex += m != mutex;
	++out->unlocks;
	return 0;
}

namespace std
{
[[noreturn]] void _Throw_C_error(int error)
{
	out->error = error;
	std::longjmp(trap, 1);
}
}  // namespace

extern "C" [[noreturn]] void HttpThrowTreeSize() { std::_Throw_C_error(123); }
extern "C" void Store_GrowScriptPointers(StoreScriptPointerNode *, void **last, const void **value)
{
	++out->growth;
	*last = const_cast<void *>(*value);
	*end = last + 1;
	*capacity = last + 3;
}

extern "C" void XCurlInsertNode(StoreScriptPointerMap *tree, const StoreScriptInsertPosition *pos,
                                StoreScriptPointerNode *node)
{
	insert(tree, pos, node);
}

extern "C" MS int LockHook(StoreMutex *m) { return _Mtx_lock(m); }
extern "C" MS int UnlockHook(StoreMutex *m) { return _Mtx_unlock(m); }
extern "C" MS void ErrorHook(int code) { std::_Throw_C_error(code); }
extern "C" MS void TreeSizeHook() { HttpThrowTreeSize(); }
extern "C" MS void *AllocateHook(__SIZE_TYPE__ n) { return ::operator new(n); }
extern "C" MS void GrowHook(StoreScriptPointerNode *bound, void **last, const void **value)
{
	Store_GrowScriptPointers(bound, last, value);
}

static void Capture(StoreScriptPointerNode *node)
{
	if (node->nil)
		return;
	out->parents[node->index] = node->parent->nil ? ~0u : node->parent->index;
	out->colors[node->index] = node->color;
	Capture(node->left);
	Capture(node->right);
	::operator delete(node);
}

extern "C" void PointerRun(unsigned char *base, unsigned int *rva, void *insertFn, int op, int inst,
                           int type, int mode, unsigned short refs, Result *result)
{
	out = result;
	insert = (Insert)insertFn;
	mutex = base ? (StoreMutex *)(base + rva[2]) : &store_scriptPointersMutex;
	auto &tree = base ? *(StoreScriptPointerMap *)(base + rva[3]) : store_scriptPointerMap;
	void ***begin = base ? (void ***)(base + rva[4]) : &store_scriptPointers;
	end = base ? begin + 1 : &store_scriptPointersEnd;
	capacity = base ? begin + 2 : &store_scriptPointersCapacity;
	*begin = *end = pointers;
	*capacity = pointers + (mode == 1 ? 0 : slots);
	StoreScriptPointerNode head{};
	head.parent = head.left = head.right = &head;
	head.nil = head.color = 1;
	tree.head = &head;
	tree.size = mode == 3 ? 0x555555555555555ull : 0;
	lockError = mode == 2 ? 57 : 0;

	if (op == 0)
	{
		if (!setjmp(trap))
		{
			unsigned int order[] = {5, 2, 9, 5, 8, 3, 2, 15, 1, 6, 4, 12, 9, 10, 0, 7};
			for (unsigned int i = 0; i < slots; ++i)
			{
				const void *p = &keys[order[i]];
				out->handles[i] = base ? ((unsigned int(MS *)(const void *))(base + rva[0]))(p)
				                       : Store_ScriptPointerIndex(p);
			}
		}
		out->treeSize = tree.size;
		out->vectorSize = *end - *begin;
		for (unsigned int i = 0; i < out->vectorSize; ++i)
			out->values[i] = (unsigned char *)pointers[i] - keys;
		Capture(head.parent);
		return;
	}

	ObjectVariableValue objects[4]{};
	objects[2].u.f.prev = refs;
	objects[2].u.f.next = 0x1234;
	(base ? (scrVarGlob_t *)(base + rva[5]) : gScrVarGlob)[inst].objectVariableValue = objects;
	alignas(8) char pool[96]{};
	(base ? (scrMemTreePub_t *)(base + rva[6]) : &scrMemTreePub)->mt_buffer = pool;
	auto *str = (RefString *)(pool + 48);
	str->u.s.refCount = refs;
	str->u.s.user = 5;
	RefVector vector{};
	vector.refCount = refs;
	vector.isPrecompiled = mode == 1;
	pointers[2] = vector.vec;
	if (!setjmp(trap))
	{
		if (base)
			((void(MS *)(scriptInstance_t, int, unsigned int))(base + rva[1]))((scriptInstance_t)inst, type, 2);
		else
			AddRefToValue((scriptInstance_t)inst, type, 2);
	}
	out->objectData = (objects[2].u.f.next << 16) | objects[2].u.f.prev;
	out->stringData = str->u.data;
	out->vectorData = (vector.isPrecompiled << 24) | vector.refCount;
}
