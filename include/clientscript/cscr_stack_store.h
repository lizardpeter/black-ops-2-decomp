// clientscript/cscr_vm.cpp: the Store's saved stack. Its header is followed by five bytes per
// value: type then the unaligned 32-bit value or script pointer handle.
#pragma once
#ifdef T6_STORE
#include "clientscript/cscr_threads_store.h"

struct VariableStackBuffer
{
	unsigned char *pos;
	int waitTime;
	unsigned short size;
	unsigned short bufLen;
	unsigned int localId;
	unsigned char buf[1];
};
static_assert(__builtin_offsetof(VariableStackBuffer, buf) == 20, "VariableStackBuffer (Store)");

VariableStackBuffer *VM_ArchiveStack(scriptInstance_t inst, VariableValue *top, VariableValue *startTop,
                                     unsigned char *pos, unsigned int localVarCount, unsigned int *localId);
int Scr_AddLocalVars(scriptInstance_t inst, unsigned int localId);
void VM_UnarchiveStack(scriptInstance_t inst, unsigned int startLocalId, const VariableStackBuffer *stackValue);
void Scr_CancelWaittill(scriptInstance_t inst, unsigned int startLocalId);
void VM_TerminateStack(scriptInstance_t inst, unsigned int endLocalId, unsigned int startLocalId,
                       VariableStackBuffer *stackValue);
void VM_Resume(scriptInstance_t inst, unsigned int timeId);
void Scr_ShutdownSystem(scriptInstance_t inst, unsigned char sys, bool complete);
void VM_TrimStack(scriptInstance_t inst, unsigned int startLocalId, VariableStackBuffer *stackValue, bool fromEndon);
#endif
