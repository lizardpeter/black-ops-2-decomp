// clientscript/cscr_main.cpp, Store build: before and after the scripts are loaded. Each comment gives the server's address
// and the Store MP's.
#define T6_SOURCE "clientscript/cscr_main.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_internal_store.h"

void Scr_LoadAnimTreeAtIndex(scriptInstance_t inst, unsigned int index, void *(*Alloc)(int), int user, bool modChecksum);

static void FreeCompileArray(scriptInstance_t inst, unsigned int &id)  // name made up
{
	ClearObject(inst, id);
	RemoveRefToObject(inst, id);
	id = 0;
}

// 0082D500  clientscript/cscr_main.cpp:375 (140504C30): what only the compiler needed goes
void Scr_EndLoadScripts(scriptInstance_t inst)
{
	SL_ShutdownSystem(2);
	scrCompilePub_t &compilePub = gScrCompilePub[inst];
	compilePub.script_loading = false;
	FreeCompileArray(inst, compilePub.loadedscripts);
	FreeCompileArray(inst, compilePub.scriptsPos);
	FreeCompileArray(inst, compilePub.scriptsCount);
	FreeCompileArray(inst, compilePub.builtinFunc);
	FreeCompileArray(inst, compilePub.builtinMeth);
}

// 0082D7C0  clientscript/cscr_main.cpp:447 (140504D10)
void Scr_PrecacheAnimTrees(scriptInstance_t inst, void *(*Alloc)(int), int user, bool modChecksum)
{
	for (unsigned int index = 1; index <= gScrAnimPub[inst].xanim_num[user]; ++index)
		Scr_LoadAnimTreeAtIndex(inst, index, Alloc, user, modChecksum);
}
#endif
