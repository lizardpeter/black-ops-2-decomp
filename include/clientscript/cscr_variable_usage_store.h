// clientscript/cscr_variable.cpp: thread diagnostics and persistent variable traversal.
#pragma once
#ifdef T6_STORE
#include "clientscript/cscr_threads_store.h"
#include "qcommon/bitarray.h"

struct ThreadDebugInfo
{
	unsigned char *pos[32];
	int posSize;
	float varUsage;
	float endonUsage;
};
static_assert(__builtin_offsetof(ThreadDebugInfo, posSize) == 0x100, "ThreadDebugInfo.posSize");

int ThreadInfoCompare(const void *info1, const void *info2);
float Scr_GetEndonUsage(scriptInstance_t inst, unsigned int parentId);
float Scr_GetObjectUsage(scriptInstance_t inst, bitarray<STORE_VARIABLELIST_PARENT_SIZE> &visitBits, unsigned int parentId);
int Scr_MakeValuePrimitive(scriptInstance_t inst, unsigned int parentId);
#endif
