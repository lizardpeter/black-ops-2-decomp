// game/enthandle.cpp, Store build: the lists of the handles that refer to each entity and sentient.
#pragma once
#ifdef T6_STORE
#include "game_mp/g_local_mp.h"

struct SentientHandle
{
	unsigned short number;     // the sentient's number and 1, 0 for none
	unsigned short infoIndex;
	void setSentient(sentient_t *sentient);
};
static_assert(sizeof(SentientHandle) == 4, "SentientHandle");

struct EntHandleList
{
	unsigned short infoIndex;  // the first, 0 for none
};
extern sentient_t g_sentients[72];
extern EntHandleList g_entitiesHandleList[MAX_GENTITIES];
extern EntHandleList g_sentientsHandleList[72];

void RemoveEntHandleInfo(EntHandleList *entHandleList, unsigned int oldInfoIndex);
unsigned int AddEntHandleInfo(EntHandleList *entHandleList, void *handle);
void EntHandleDissociateInternal(EntHandleList *entHandleList);
#endif
