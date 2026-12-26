// game/enthandle.cpp, Store build: who refers to an entity or a sentient, so that a handle to one that goes is cleared.
// The handles of each are a ring in one array, whose free entries are a list. Each comment gives the server's address and
// the Store MP's.
#define T6_SOURCE "game/enthandle.cpp"
#ifdef T6_STORE
#include "game/enthandle_store.h"
#include "qcommon/qcommon.h"

struct EntHandleInfo
{
	void *handle;
	unsigned short next;
	unsigned short prev;
};
static_assert(sizeof(EntHandleInfo) == 0x10, "EntHandleInfo (x64)");
extern unsigned int g_entHandleInfoHead;  // the first free entry
extern EntHandleInfo g_entHandleInfoArray[];

// 005ABA50  game/enthandle.cpp:208 (1402588E0): every handle in the list is none now
void EntHandleDissociateInternal(EntHandleList *entHandleList)
{
	unsigned int head = entHandleList->infoIndex;
	if (!head)
		return;
	entHandleList->infoIndex = 0;
	unsigned int info = head;
	do
	{
		*static_cast<int *>(g_entHandleInfoArray[info].handle) = 0;
		info = g_entHandleInfoArray[info].next;
	} while (info != head);
	unsigned short firstFree = static_cast<unsigned short>(g_entHandleInfoHead);
	g_entHandleInfoHead = head;
	g_entHandleInfoArray[g_entHandleInfoArray[head].prev].next = firstFree;
}

// 005ABB80  game/enthandle.cpp:263 (140258940)
void RemoveEntHandleInfo(EntHandleList *entHandleList, unsigned int oldInfoIndex)
{
	if (!oldInfoIndex)
		return;
	EntHandleInfo &info = g_entHandleInfoArray[oldInfoIndex];
	if (entHandleList->infoIndex == oldInfoIndex)
		entHandleList->infoIndex = info.next != oldInfoIndex ? info.next : 0;
	unsigned short prev = info.prev;
	g_entHandleInfoArray[prev].next = info.next;
	g_entHandleInfoArray[info.next].prev = prev;
	info.next = static_cast<unsigned short>(g_entHandleInfoHead);
	g_entHandleInfoHead = oldInfoIndex;
}

// 005ABC50  game/enthandle.cpp:301 (1402589B0)
unsigned int AddEntHandleInfo(EntHandleList *entHandleList, void *handle)
{
	unsigned int index = g_entHandleInfoHead;
	if (!index)
		Com_Error(ERR_DROP, "ENT_HANDLE_COUNT exceeded - increase size");
	EntHandleInfo &info = g_entHandleInfoArray[index];
	g_entHandleInfoHead = info.next;
	info.handle = handle;
	unsigned short head = entHandleList->infoIndex;
	if (head)
	{
		info.next = g_entHandleInfoArray[head].next;
		info.prev = head;
		g_entHandleInfoArray[g_entHandleInfoArray[head].next].prev = static_cast<unsigned short>(index);
		g_entHandleInfoArray[head].next = static_cast<unsigned short>(index);
		return index;
	}
	info.next = static_cast<unsigned short>(index);
	info.prev = static_cast<unsigned short>(index);
	entHandleList->infoIndex = static_cast<unsigned short>(index);
	return index;
}

// 005ABD00  game/enthandle.cpp:350 (140258A60)
void EntHandle::setEnt(gentity_t *ent)
{
	if (number)
	{
		if (ent == &g_entities[number - 1])
			return;
		RemoveEntHandleInfo(&g_entitiesHandleList[number - 1], infoIndex);
		if (!ent)
		{
			number = 0;
			infoIndex = 0;
			return;
		}
	}
	if (!ent)
		return;
	long long entnum = ent - g_entities;
	infoIndex = static_cast<unsigned short>(AddEntHandleInfo(&g_entitiesHandleList[entnum], this));
	number = static_cast<unsigned short>(entnum + 1);
}

// 005ABDE0  game/enthandle.cpp:385 (140258B40)
void SentientHandle::setSentient(sentient_t *sentient)
{
	if (number)
	{
		if (sentient == &g_sentients[number - 1])
			return;
		RemoveEntHandleInfo(&g_sentientsHandleList[number - 1], infoIndex);
		if (!sentient)
		{
			number = 0;
			infoIndex = 0;
			return;
		}
	}
	if (!sentient)
		return;
	long long index = sentient - g_sentients;
	infoIndex = static_cast<unsigned short>(AddEntHandleInfo(&g_sentientsHandleList[index], this));
	number = static_cast<unsigned short>(index + 1);
}
#endif
