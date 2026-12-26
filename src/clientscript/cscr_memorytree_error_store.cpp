// clientscript/cscr_memorytree.cpp, Store build: failure shared by MT_GetSize and MT_AllocIndex.
#define T6_SOURCE "clientscript/cscr_memorytree.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_memorytree_store.h"
#include "clientscript/cscr_internal_store.h"
#include "qcommon/threads.h"

// Store MP 1405059C0, ZM 140506B50. Name made up. The server's 0082ECB0 and 0082ED70 inline
// this path with a memory-tree dump that the Store drops (bugs.tsv B0477).
void MT_AllocationError(const char *function, int numBytes)
{
	if (!Sys_IsServerThread())
	{
		Com_Error(ERR_DROP, "\x15%s: failed allocation of %d bytes for script usage", function, numBytes);
		return;
	}
	Scr_SetErrorMessage(SCRIPTINSTANCE_SERVER, "failed memory allocation for script usage");
	Scr_DumpScriptVariables(SCRIPTINSTANCE_SERVER);
	gScrVmPub[SCRIPTINSTANCE_SERVER].terminal_error = true;
	Scr_Error(SCRIPTINSTANCE_SERVER, scr_errorMessage, true);
}
#endif
