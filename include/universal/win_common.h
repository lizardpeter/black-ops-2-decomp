// universal/win_common.h: the engine's critical sections.
#pragma once

enum CriticalSection
{
#ifdef T6_STORE
	CRITSECT_PHYSICS = 0x6,         // the server's 3 and 4
	CRITSECT_PHYSICS_UPDATE = 0x7,
	CRITSECT_CONSOLE = 0x11,  // the console's output (the Store's CL_DrawScreen 1401BC660, inlining Con_DrawSolidConsole)
	CRITSECT_CBUF = 0x36,
	CRITSECT_STATMON = 0x14,  // name made up: the code warnings on the screen (the Store's 1403B6FA0)
#else
	CRITSECT_CONSOLE = 0x0E,  // the console's output (Con_DrawSolidConsole 004FA210)
#endif
	CRITSECT_SYS_EVENT_QUEUE = 0x21,
	CRITSECT_DXCONTEXT = 0x25,
	CRITSECT_AUDIO_PHYSICS = 0x2B,  // the server's name for 0x2B; the Store's Com_Frame guards a per-controller flag with it
#ifdef T6_STORE
	CRITSECT_MEM_ALLOC1 = 0x16,     // the server's 0x13; Scr_AllocVariablePool
	CRITSECT_SCRIPT_STRING = 0x1E,  // the server's 0x1D and 0x1E
	CRITSECT_MEMORY_TREE = 0x1F,
	CRITSECT_DBHASH = 0x46,  // the asset registry's hash table and entries (the server's 0x48)
	CRITSECT_VCS = 0x2C,  // the Atari 2600 emulator (the Store's VCS_Start 140479140 locks s_criticalSection[0x2C])
#else
	CRITSECT_VCS = 0x2D,
#endif
	CRITSECT_COUNT = 0x4E,
};

void Sys_EnterCriticalSection(CriticalSection critSect);
void Sys_LeaveCriticalSection(CriticalSection critSect);
bool Sys_TryEnterCriticalSection(CriticalSection critSect);
