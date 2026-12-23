// bgame/bg_clientfields.cpp (Store builds): the networked fields scripts register. So far BG_GetFieldOffset.
#ifdef T6_STORE

#include "qcommon/qcommon.h"
#include "universal/q_shared.h"

// 0040DE40  bgame/bg_clientfields.cpp:13 (1400B1380)
int BG_GetFieldOffset(const NetField *pFields, int numFields, const char *pName)
{
	for (int i = 0; i < numFields; ++i)
	{
		if (!I_stricmp(pFields[i].name, pName))
			return pFields[i].offset;
	}
	Com_Error(ERR_DROP, "Netfield %s not found during BG_InitClientFields.", pName);
	return 0;
}
#endif
