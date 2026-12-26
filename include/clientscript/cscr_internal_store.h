// clientscript/: what the script variables' and the VM's own files share, Store build. The variable functions are the
// server's, with the Store's 32-bit child indices.
#pragma once
#ifdef T6_STORE
#include <string.h>

#include "clientscript/cscr_animtree.h"
#include "clientscript/cscr_memorytree.h"
#include "clientscript/cscr_stringlist.h"
#include "clientscript/cscr_vm.h"
#include "universal/dvar.h"
#include "universal/q_shared.h"

enum
{
	VAR_HASH = 5,
	VAR_PRECODEPOS = 9,
	VAR_FUNCTION = 0xA,
	VAR_THREAD = 0xE,
	VAR_OBJECT = 0x12,
	VAR_DEAD_ENTITY = 0x13,
	VAR_HAS_CHILDREN = 0x80,   // ObjectVariableValue's typeAndData; what is above it is the object's own
	VAR_NAME_LOW_SHIFT = 8,
	ENTITIES_PER_CLIENT = 0x700,  // a client script's entity numbers start over for each local client
};

// One of the classes of entity a script can hold (server scr_classStruct_t, its two ids widened)
struct scr_classStruct_t
{
	unsigned int id;          // the array of its fields
	unsigned int entArrayId;  // the array of its entities
	char charId;
	const char *name;
};
static_assert(sizeof(scr_classStruct_t) == 0x18, "scr_classStruct_t (Store)");
extern scr_classStruct_t *gScrClassMap[SCRIPT_INSTANCE_MAX];

// What the scripts' compiler leaves for the rest of the VM (server scrCompilePub_t, x64)
struct scrCompilePub_t
{
	int value_count;
	int far_function_count;
	unsigned int loadedscripts;  // arrays, while scripts load
	unsigned int scriptsPos;
	unsigned int scriptsCount;
	unsigned int builtinFunc;
	unsigned int builtinMeth;
	const char *in_ptr;
	const char *parseBuf;
	bool script_loading;
	bool allowedBreakpoint;
	int developer_statement;
	unsigned char *opcodePos;
	unsigned int programLen;
};
static_assert(sizeof(scrCompilePub_t) == 0x48 && __builtin_offsetof(scrCompilePub_t, script_loading) == 0x30, "scrCompilePub_t (x64)");
extern scrCompilePub_t gScrCompilePub[SCRIPT_INSTANCE_MAX];

struct scr_anim_s;
struct scrAnimPub_t
{
	unsigned int animtrees;
	unsigned int animtree_node;
	unsigned int animTreeNames;
	scr_animtree_t xanim_lookup[2][128];
	unsigned int xanim_num[2];
	unsigned int animTreeIndex;
	bool animtree_loading;
};
static_assert(sizeof(scrAnimPub_t) == 0x820, "scrAnimPub_t (x64)");
extern scrAnimPub_t gScrAnimPub[SCRIPT_INSTANCE_MAX];

// clientscript/cscr_variable.cpp
void AddRefToValue(scriptInstance_t inst, int type, unsigned int value);
void RemoveRefToValue(scriptInstance_t inst, int type, unsigned int value);
void RemoveRefToValue(scriptInstance_t inst, VariableValue *value);
void FreeChildValue(scriptInstance_t inst, ChildVariableValue *value, unsigned int id);
unsigned int FindVariable(scriptInstance_t inst, unsigned int parentId, unsigned int name);
unsigned int GetVariable(scriptInstance_t inst, unsigned int parentId, unsigned int name);
unsigned int GetNewVariableIndexInternal3(scriptInstance_t inst, unsigned int parentId, unsigned int name,
                                          unsigned int *bucket, unsigned int k);
unsigned int GetNewVariableIndexReverseInternal(scriptInstance_t inst, unsigned int parentId, unsigned int name);
void RemoveVariableValue(scriptInstance_t inst, unsigned int parentId, unsigned int index);
void ClearObject(scriptInstance_t inst, unsigned int parentId);
unsigned int Scr_GetVariableFieldIndex(scriptInstance_t inst, unsigned int parentId, unsigned int name);
void SetVariableEntityFieldValue(scriptInstance_t inst, unsigned int entId, unsigned int fieldName, VariableValue *value);
void CopyArray(scriptInstance_t inst, unsigned int parentId, unsigned int newParentId);
void Scr_CastDebugString(scriptInstance_t inst, VariableValue *value);
void RemoveRefToObject(scriptInstance_t inst, unsigned int id);
void Scr_DumpScriptVariables(scriptInstance_t inst);
// clientscript/cscr_vm.cpp
void Scr_FreeThread(scriptInstance_t inst, unsigned short handle);
// clientscript/cscr_stringlist.cpp, cscr_memorytree.cpp
struct RefString
{
	union
	{
		volatile int data;
		struct
		{
			unsigned short refCount;
			unsigned char user;
			unsigned char byteLen;  // the text's length with its end, less a multiple of 256
		} s;
	} u;
	char str[4];
};
static_assert(sizeof(RefString) == 8, "RefString");
// name made up: a string another user holds too
inline void SL_AddUserInternal(RefString *refStr, unsigned int user)
{
	if (refStr->u.s.user & user)
		return;
	__atomic_fetch_or(&refStr->u.data, static_cast<int>(user << 16), __ATOMIC_SEQ_CST);
	__atomic_fetch_add(&refStr->u.data, 1, __ATOMIC_SEQ_CST);
}
void SL_FreeString(unsigned int stringValue, RefString *refStr, unsigned int len);
unsigned int SL_GetStringForInt(int value);
unsigned int SL_GetStringForVector(const float *value);
unsigned int SL_GetLowercaseStringOfSize(const char *str, unsigned int user, unsigned int len);
void SL_ShutdownSystem(unsigned int user);
unsigned int MT_AllocIndex(int numBytes);
void MT_FreeIndex(unsigned int nodeNum, int numBytes);

// A vector a script holds: 24 bytes of the memory tree, its count before the numbers
struct RefVector
{
	unsigned short refCount;  // references past the first
	unsigned char unknown2;
	unsigned char isPrecompiled;  // one of the script file's own, never freed
	float vec[3];
	unsigned char unknown10[8];
};
static_assert(sizeof(RefVector) == 24 && __builtin_offsetof(RefVector, vec) == 4, "RefVector (Store)");
extern RefVector *store_memTreeNodes;  // the memory tree again, as the vectors reach it

// The Store's script values are 32 bits, so what was a pointer in one (a vector, a function's code) is an index into a
// table of pointers, under a std::mutex. Names made up.
struct StoreMutex
{
	unsigned char storage[0x50];
};
extern StoreMutex store_scriptPointersMutex;
extern void **store_scriptPointers;  // the table's begin
unsigned int Store_ScriptPointerIndex(const void *pointer);
extern "C" int _Mtx_lock(StoreMutex *mutex);
extern "C" int _Mtx_unlock(StoreMutex *mutex);
namespace std
{
[[noreturn]] void _Throw_C_error(int code);
}
inline void *Store_ScriptPointer(unsigned int index)
{
	if (int error = _Mtx_lock(&store_scriptPointersMutex))
		std::_Throw_C_error(error);
	void *pointer = store_scriptPointers[index];
	_Mtx_unlock(&store_scriptPointersMutex);
	return pointer;
}

// scr_variable.h's and cscr_stringlist.cpp's small ones, inlined everywhere
inline unsigned int *VariableBucket(scriptInstance_t inst, unsigned int parentId, unsigned int name)
{
	return &gScrVarGlob[inst].childVariableBucket[(parentId * 101 + name) & (STORE_VARIABLELIST_CHILD_BUCKETS - 1)];
}
inline unsigned int VariableMatch(unsigned int parentId, unsigned int name)
{
	return parentId << 16 | name >> VAR_NAME_LOW_SHIFT;
}
inline unsigned int ArrayName(int unsignedValue)
{
	return (unsigned int)(unsignedValue - MAX_ARRAYINDEX) & 0xFFFFFF;
}
inline void AddRefToObject(scriptInstance_t inst, unsigned int id)
{
	++gScrVarGlob[inst].objectVariableValue[id].u.f.prev;
}
inline void RemoveRefToVector(const float *vectorValue)
{
	RefVector *ref = (RefVector *)((char *)vectorValue - __builtin_offsetof(RefVector, vec));
	if (ref->isPrecompiled)
		return;
	if (ref->refCount)
		--ref->refCount;
	else
		MT_FreeIndex((unsigned int)(ref - store_memTreeNodes), 16);
}
inline void SL_RemoveRefToString(unsigned int stringValue)
{
	RefString *refStr = (RefString *)(scrMemTreePub.mt_buffer + 24 * stringValue);
	if (__atomic_sub_fetch(&refStr->u.data, 1, __ATOMIC_SEQ_CST) & 0xFFFF)
		return;
	// SL_GetRefStringLen, inlined
	unsigned int len = (unsigned char)(refStr->u.s.byteLen - 1);
	while (refStr->str[len])
		len += 256;
	SL_FreeString(stringValue, refStr, len + 1);
}
inline unsigned int SL_GetString(const char *str)
{
	return SL_GetStringOfSize(str, 0, (unsigned int)strlen(str) + 1);
}
// 0083AD00  clientscript/cscr_variable.cpp:2512
inline unsigned int Scr_AllocVector(const float *v)
{
	float *vec = store_memTreeNodes[(unsigned short)MT_AllocIndex(16)].vec;
	vec[-1] = 0.0f;  // the counts
	vec[0] = v[0];
	vec[1] = v[1];
	vec[2] = v[2];
	return Store_ScriptPointerIndex(vec);
}
// 00847FD0  clientscript/cscr_vm.cpp:6480 (inlined): an error the script can't catch, after a dump of its variables
inline void Scr_TerminalError(scriptInstance_t inst, const char *error)
{
	Scr_SetErrorMessage(inst, error);
	Scr_DumpScriptVariables(inst);
	gScrVmPub[inst].terminal_error = true;
	Scr_SetErrorMessage(inst, scr_errorMessage);
	gScrVmPub[inst].terminal_error = true;
	Scr_ErrorInternal(inst);
}
// name made up: a value's reference dropped and the value left undefined
inline void ClearValue(scriptInstance_t inst, VariableValue *value)
{
	RemoveRefToValue(inst, value->type, value->u.pointerValue);
	value->type = 0;
}
#endif
