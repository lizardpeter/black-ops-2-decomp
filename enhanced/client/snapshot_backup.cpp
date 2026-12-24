// enhanced/client/snapshot_backup.cpp: the client keeps 1.3 s of snapshots at 100 a second (P0171, B0289).
//
// The client holds the last 8 snapshots in a game on this machine and 16 in another's, and 200 entities for each. The
// server sends what changed since a snapshot the client has, and the client game shows the ones it hasn't come to. At
// the original's 20 a second that is 0.4 and 0.8 s; at 100 it is 80 and 160 ms, and with a map of 270 entities 60 ms: one
// late frame, or a player that far away, and the snapshots between are gone. In Zombies the map's client scripts then
// made their entities a second time, until there was no room (CG_Spawn: no free fake entities) and the match ended.
//
// All five buffers and their sizes come from one number in CL_AllocatePerLocalClientMemory (name made up; 1401ADC20). The
// game runs that function once to measure, and makes its memory that large, so 128 fits like 8 did: 9 MB a player.
// 128 is also how many of the server's times and commands the client keeps beside them.
#include "enhanced/snapshot_rate.h"

#if defined(T6_STORE) && !defined(T6_STORE_SP)
#include <string.h>
#include <windows.h>

#ifdef T6_STORE_ZM
#define SNAPSHOT_COUNT 0x1401B0B71ull
#else
#define SNAPSHOT_COUNT 0x1401ADCB1ull
#endif

typedef int(WINAPI *VirtualProtectFn)(void *, unsigned long long, unsigned long, unsigned long *);

void CL_KeepMoreSnapshots()
{
	unsigned char *const at = (unsigned char *)GetModuleHandleW(nullptr) + (SNAPSHOT_COUNT - 0x140000000ull);
	const VirtualProtectFn protect = reinterpret_cast<VirtualProtectFn>(
		reinterpret_cast<void *>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "VirtualProtect")));  // the exe has no import of it
	unsigned long old;
	if (memcmp(at, "\x44\x8D\x34\xC5\x08\x00\x00\x00", 8) != 0 || !protect || !protect(at, 8, 0x40, &old))  // lea r14d, [rax * 8 + 8]
		return;
	memcpy(at, "\x41\xBE\x80\x00\x00\x00\x66\x90", 8);  // mov r14d, 128; a power of two, a mask is made from it
	protect(at, 8, old, &old);
}
#else
void CL_KeepMoreSnapshots()
{
}
#endif
