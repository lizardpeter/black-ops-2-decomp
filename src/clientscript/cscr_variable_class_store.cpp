// clientscript/cscr_variable.cpp, Store build: class arrays and their field names.
#define T6_SOURCE "clientscript/cscr_variable.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_internal_store.h"
#include "qcommon/qcommon.h"

// clientscript/cscr_obj_compiler.cpp (server MAP 07D78150 and 07D6B5D8)
extern const char *gCanonicalStringTable[];
extern unsigned int gCanonicalStringTableCount;

namespace
{
// 00830010  SL_GetCanonicalString(name, true), inlined. The table keeps the caller's pointer.
// Looking up an unknown field consumes a slot too (bugs.tsv B0465).
unsigned int SL_GetCanonicalString(const char *name)
{
	for (unsigned short i = 1; i < gCanonicalStringTableCount; ++i)
		if (!strcmp(name, gCanonicalStringTable[i]))
			return i;
	if (gCanonicalStringTableCount >= 0x34BC)
		Com_Error(ERR_FATAL, "Exceeded canonical string table limits\n");
	gCanonicalStringTable[gCanonicalStringTableCount] = name;
	return gCanonicalStringTableCount++;
}
}  // namespace

// 00841CE0  clientscript/cscr_variable.cpp:4307 (Store MP 140510120, ZM 1405112B0)
void Scr_RemoveClassMap(scriptInstance_t inst, unsigned int classnum)
{
	if (!gScrVarPub[inst].bInited)
		return;
	if (gScrClassMap[inst][classnum].entArrayId)
	{
		Scr_FreeThread(inst, (unsigned short)gScrClassMap[inst][classnum].entArrayId);  // RemoveRefToObject
		gScrClassMap[inst][classnum].entArrayId = 0;
	}
	if (gScrClassMap[inst][classnum].id)
	{
		Scr_FreeThread(inst, (unsigned short)gScrClassMap[inst][classnum].id);
		gScrClassMap[inst][classnum].id = 0;
	}
}

// 0083CA90  clientscript/cscr_variable.cpp:4336 (Store MP 1405101C0, ZM 140511350)
void Scr_AddClassField(scriptInstance_t inst, unsigned int classnum, const char *name, unsigned int offset)
{
	const unsigned int parent = gScrClassMap[inst][classnum].id;
	const unsigned int key = ArrayName(SL_GetCanonicalString(name));
	const unsigned int index = GetNewVariableIndexInternal2(inst, parent, key, VariableBucket(inst, parent, key),
	                                                       VariableMatch(parent, key));
	ChildVariableValue &entry = gScrVarGlob[inst].childVariableValue[index];
	entry.type = VAR_INTEGER;
	entry.u.value = (unsigned short)offset;  // bugs.tsv B0466
}

// 0083CC20  clientscript/cscr_variable.cpp:4367 (Store MP 140510300, ZM 140511490)
int Scr_GetOffset(scriptInstance_t inst, unsigned int classnum, const char *name)
{
	const unsigned int key = ArrayName(SL_GetCanonicalString(name));
	const unsigned int index = FindVariable(inst, gScrClassMap[inst][classnum].id, key);
	return index ? (int)gScrVarGlob[inst].childVariableValue[index].u.value : -1;
}
#endif
