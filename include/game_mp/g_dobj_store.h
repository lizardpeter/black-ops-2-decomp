#pragma once
#include "game_mp/g_local_mp.h"

struct DObj;
// qcommon/dobj_management.cpp: the models entities are drawn with; which one an entity has, 0 for none
extern "C" unsigned char objBuf[];  // DObj, 0x90 bytes each
extern short serverObjMap[MAX_GENTITIES];
static inline DObj *Com_GetServerDObj(int entnum)
{
	return serverObjMap[entnum] ? reinterpret_cast<DObj *>(&objBuf[0x90 * serverObjMap[entnum]]) : nullptr;
}
