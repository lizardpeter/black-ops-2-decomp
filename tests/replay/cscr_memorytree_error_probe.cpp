// verify_cscr_memorytree_error.py. Provide a Windows-style current thread id to the mapped code
// and compare error text, server dump order and the terminal flag as each callee sees it.
#include "clientscript/cscr_internal_store.h"
#include "clientscript/cscr_memorytree_store.h"
#include "qcommon/threads.h"

#include <asm/prctl.h>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <sys/syscall.h>
#include <unistd.h>

#define MS __attribute__((ms_abi))

scrVmPub_t gScrVmPub[SCRIPT_INSTANCE_MAX];
char scr_errorMessage[0x400];

namespace
{
struct Result
{
	unsigned int n, calls[4], error, terminal;
	char message[128], repeated[128];
};
alignas(8) unsigned char teb[0x60], tls[0x40];
void *slots[] = {tls};
unsigned long previousGS;
unsigned int current;
bool server;
Result *out;
scrVmPub_t *vm;
char *message;
void Log(scriptInstance_t inst, int op)
{
	out->calls[out->n++] = op | (inst << 8) | (vm[inst].terminal_error << 16);
}
}  // namespace

bool Sys_IsServerThread() { return server; }
void Scr_DumpScriptVariables(scriptInstance_t inst) { Log(inst, 2); }
void Scr_ErrorInternal(scriptInstance_t inst) { Log(inst, 3); }
void Scr_SetErrorMessage(scriptInstance_t inst, const char *error)
{
	Log(inst, 1);
	if (error == message)
		std::strcpy(out->repeated, error);
	else
	{
		std::strcpy(out->message, error);
		std::strcpy(message, error);
	}
}
void Com_Error(errorParm_t code, const char *fmt, ...)
{
	out->error = code;
	va_list args;
	va_start(args, fmt);
	std::vsnprintf(out->message, sizeof(out->message), fmt, args);
	va_end(args);
}
extern "C" MS unsigned int IdHook() { return current; }
extern "C" MS void DumpHook(scriptInstance_t inst) { Scr_DumpScriptVariables(inst); }
extern "C" MS void InternalHook(scriptInstance_t inst) { Scr_ErrorInternal(inst); }
extern "C" MS void MessageHook(scriptInstance_t inst, const char *error) { Scr_SetErrorMessage(inst, error); }
extern "C" MS void ErrorHook(errorParm_t code, const char *fmt, const char *name, int bytes)
{
	Com_Error(code, fmt, name, bytes);
}

extern "C" int TreeThread(int init)
{
	if (!init)
		return syscall(SYS_arch_prctl, ARCH_SET_GS, previousGS);
	if (syscall(SYS_arch_prctl, ARCH_GET_GS, &previousGS))
		return -1;
	*(void ***)(teb + 0x58) = slots;
	return syscall(SYS_arch_prctl, ARCH_SET_GS, teb);
}

extern "C" void ErrorRun(unsigned char *base, unsigned int *rva, int onServer, int cached, Result *result)
{
	server = onServer;
	out = result;
	vm = base ? (scrVmPub_t *)(base + rva[1]) : gScrVmPub;
	message = base ? (char *)(base + rva[2]) : scr_errorMessage;
	vm[0].terminal_error = false;
	if (base)
	{
		current = server ? 37 : 42;
		*(unsigned int *)(tls + 0x3C) = cached ? current : 0;
		*(unsigned int *)(base + rva[3]) = 37;
		((void(MS *)(const char *, int))(base + rva[0]))("MT_AllocIndex", 12345);
	}
	else
		MT_AllocationError("MT_AllocIndex", 12345);
	out->terminal = vm[0].terminal_error;
}
