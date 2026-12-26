// clientscript/cscr_vm.cpp: execution state shared by the interpreter and its callers.
#pragma once
#ifdef T6_STORE
#include "clientscript/cscr_internal_store.h"

struct scrVmGlob_t
{
	VariableValue eval_stack[2];
	const char *dialog_error_message;
	int loading;
	int starttime;
	unsigned int localVarsStack[2048];
};
static_assert(sizeof(scrVmGlob_t) == 0x2020, "scrVmGlob_t (Store)");
struct scrCompilePub_t
{
	bool script_loading;
	unsigned char unknown1[0x48 - 1];
};
extern scrVmGlob_t gScrVmGlob[SCRIPT_INSTANCE_MAX];
extern scrCompilePub_t gScrCompilePub[SCRIPT_INSTANCE_MAX];
extern function_stack_t gFs[SCRIPT_INSTANCE_MAX];
extern unsigned char g_script_error[SCRIPT_INSTANCE_MAX][33][0x100];  // jmp_bufs
extern int g_script_error_level[SCRIPT_INSTANCE_MAX];
extern int gThreadCount[SCRIPT_INSTANCE_MAX];

void RuntimeError(scriptInstance_t inst, unsigned char *pos, unsigned int index, const char *msg,
                  const char *dialogMessage);
unsigned int VM_Execute(scriptInstance_t inst);
unsigned int VM_Execute(scriptInstance_t inst, unsigned int localId, unsigned long long pos, unsigned int paramcount);
unsigned short Scr_ExecEntThreadNum(scriptInstance_t inst, int entnum, unsigned int classnum, unsigned long long handle,
                                    unsigned int paramcount, LocalClientNum_t localClientNum);
void Scr_AddExecThread(scriptInstance_t inst, unsigned long long handle, unsigned int paramcount);
void Scr_InitSystem(scriptInstance_t inst, int sys);
void Scr_KillThread(scriptInstance_t inst, unsigned int parentId);
void Scr_TerminateWaittillThread(scriptInstance_t inst, unsigned int localId, unsigned int startLocalId);
void Scr_TerminateThread(scriptInstance_t inst, unsigned int localId);
void VM_Notify(scriptInstance_t inst, unsigned int notifyListOwnerId, unsigned int stringValue, VariableValue *top);
#endif
