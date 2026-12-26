// clientscript/cscr_memorytree.cpp, Store build. Free blocks are grouped by size and ordered by
// score. Splitting and merging use the two halves of each power-of-two block.
#define T6_SOURCE "clientscript/cscr_memorytree.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_memorytree_store.h"
#include "universal/win_common.h"

namespace
{
constexpr CriticalSection CRITSECT_MEMORY_TREE = (CriticalSection)0x1F;  // MP 1441FB880
constexpr int MT_SIZE = 0x10000;

// 0082E530  MT_GetScore, inlined. The two bytes of the distance from the top of the pool
// index the population-count and trailing-zero tables.
int MT_GetScore(int index)
{
	const int distance = MT_SIZE - index;
	const unsigned char lo = (unsigned char)distance;
	const unsigned char hi = (unsigned char)(distance >> 8);
	int shift = gScrMemTreeGlob.leftBits[lo];
	if (!lo)
		shift += gScrMemTreeGlob.leftBits[hi];
	return distance - gScrMemTreeGlob.numBits[lo] - gScrMemTreeGlob.numBits[hi] + (1 << shift);
}

unsigned short *Descend(MemoryNode &node, int index, int &mid, int &step)
{
	step >>= 1;
	if (index < mid)
	{
		mid -= step;
		return &node.prev;
	}
	mid += step;
	return &node.next;
}

// Replace the removed node with its higher-scoring branch, then repeat along that branch.
// The Store copies the whole 24-byte record, including its padding.
void RemoveNode(unsigned short *link)
{
	MemoryNode *nodes = gScrMemTreeGlob.nodes;
	MemoryNode node = nodes[*link];
	for (;;)
	{
		const bool left = node.prev && (!node.next || MT_GetScore(node.prev) >= MT_GetScore(node.next));
		const unsigned short child = left ? node.prev : node.next;
		*link = child;
		if (!child)
			return;
		link = left ? &nodes[child].prev : &nodes[child].next;
		const MemoryNode replacement = nodes[child];
		nodes[child] = node;
		node = replacement;
	}
}
}  // namespace

// 0082E5D0  clientscript/cscr_memorytree.cpp:283 (Store MP 140505450, ZM 1405065E0)
void MT_AddMemoryNode(int newNode, int size)
{
	MemoryNode *nodes = gScrMemTreeGlob.nodes;
	unsigned short *link = &gScrMemTreeGlob.head[size];
	int mid = 0, step = MT_SIZE;
	if (*link)
	{
		const int score = MT_GetScore(newNode);
		while (*link && MT_GetScore(*link) >= score)
			link = Descend(nodes[*link], newNode, mid, step);
		if (*link)
		{
			// Displace the old root of this subtree. Its own index chooses the branch to follow.
			int old = *link;
			*link = (unsigned short)newNode;
			nodes[newNode] = nodes[old];
			do
			{
				link = Descend(nodes[newNode], old, mid, step);
				newNode = old;
				old = *link;
				*link = (unsigned short)newNode;
				nodes[newNode] = nodes[old];
			} while (old);
			return;
		}
	}
	*link = (unsigned short)newNode;
	nodes[newNode].prev = nodes[newNode].next = 0;
}

// 0082E850  clientscript/cscr_memorytree.cpp:363 (Store MP 140505630, ZM 1405067C0)
bool MT_RemoveMemoryNode(int oldNode, int size)
{
	unsigned short *link = &gScrMemTreeGlob.head[size];
	int mid = 0, step = MT_SIZE;
	while (*link)
	{
		if (oldNode == *link)
		{
			RemoveNode(link);
			return true;
		}
		if (oldNode == mid)
			break;
		link = Descend(gScrMemTreeGlob.nodes[*link], oldNode, mid, step);
	}
	return false;
}

// 0082EA40  clientscript/cscr_memorytree.cpp:453 (Store MP 140505820, ZM 1405069B0)
void MT_RemoveHeadMemoryNode(int size)
{
	RemoveNode(&gScrMemTreeGlob.head[size]);
}

// 0082ECB0  clientscript/cscr_memorytree.cpp:575 (Store MP 140505A80, ZM 140506C10)
int MT_GetSize(int numBytes)
{
	if (numBytes >= 0x10000)  // bugs.tsv B0476
	{
		MT_AllocationError("MT_GetSize: max allocation exceeded", numBytes);
		return 0;
	}
	const int last = (numBytes + 23) / 24 - 1;
	if (last < 256)
		return gScrMemTreeGlob.logBits[last];  // bugs.tsv B0476: no positive size assertion
	return gScrMemTreeGlob.logBits[last >> 8] + 8;
}

// 0082ED70  clientscript/cscr_memorytree.cpp:594 (Store MP 140505AF0, ZM 140506C80)
unsigned int MT_AllocIndex(int numBytes)
{
	const int size = MT_GetSize(numBytes);
	Sys_EnterCriticalSection(CRITSECT_MEMORY_TREE);
	int available = size;
	while (available <= 16 && !gScrMemTreeGlob.head[available])
		++available;
	if (available > 16)
	{
		Sys_LeaveCriticalSection(CRITSECT_MEMORY_TREE);
		MT_AllocationError("MT_AllocIndex", numBytes);
		return 0;
	}
	const unsigned int index = gScrMemTreeGlob.head[available];
	MT_RemoveHeadMemoryNode(available);
	while (available > size)
	{
		--available;
		MT_AddMemoryNode(index + (1 << available), available);
	}
	Sys_LeaveCriticalSection(CRITSECT_MEMORY_TREE);
	return index;
}

// 0082EFE0  clientscript/cscr_memorytree.cpp:654 (Store MP 140505BC0, ZM 140506D50)
void MT_FreeIndex(unsigned int nodeNum, int numBytes)
{
	int size = MT_GetSize(numBytes);
	Sys_EnterCriticalSection(CRITSECT_MEMORY_TREE);
	while (size != 16)
	{
		const unsigned int bit = 1u << size;
		if (!MT_RemoveMemoryNode(nodeNum ^ bit, size))
			break;
		nodeNum &= ~bit;
		++size;
	}
	MT_AddMemoryNode(nodeNum, size);
	Sys_LeaveCriticalSection(CRITSECT_MEMORY_TREE);
}

// 0082F200  clientscript/cscr_memorytree.cpp:764 (Store MP 140505C40, ZM 140506DD0)
void MT_Free(void *p, int numBytes)
{
	MT_FreeIndex((unsigned int)((MemoryNode *)p - gScrMemTreeGlob.nodes), numBytes);
}
#endif
