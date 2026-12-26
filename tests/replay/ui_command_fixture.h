// Run a Store command and its reconstruction with the same command nesting and arguments.
#pragma once
#include "qcommon/qcommon.h"
#include <asm/prctl.h>
#include <sys/syscall.h>
#include <unistd.h>

namespace
{
CmdArgs args;
alignas(16) unsigned char teb[256], tls[256];
void *slots[] = {tls};
void *values[16];
unsigned long oldGS;
}
void *Sys_GetValue(int i) { return values[i]; }
extern "C" int StartCommands(unsigned offset)
{
	values[4] = &args;
	*reinterpret_cast<void ***>(teb + 0x58) = slots;
	*reinterpret_cast<void ***>(tls + offset) = values;
	if (syscall(SYS_arch_prctl, ARCH_GET_GS, &oldGS)) return -1;
	return (int)syscall(SYS_arch_prctl, ARCH_SET_GS, teb);
}
extern "C" int EndCommands() { return (int)syscall(SYS_arch_prctl, ARCH_SET_GS, oldGS); }
