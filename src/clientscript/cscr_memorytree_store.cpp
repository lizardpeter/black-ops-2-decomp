// clientscript/cscr_memorytree.cpp, Store build: the script strings' memory, 0x10000 nodes of 24 bytes handed out in powers
// of two. The free blocks of each size are a binary tree: a node's place in it follows its number, and one whose number has
// more low zeroes (a higher score) stays above the others, so that blocks come back whole. Each comment gives the server's
// address and the Store MP's.
#define T6_SOURCE "clientscript/cscr_memorytree.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_internal_store.h"
#include "qcommon/qcommon.h"
#include "qcommon/threads.h"
#include "universal/win_common.h"

enum
{
	MEMORY_NODE_BITS = 16,
	MEMORY_NODE_COUNT = 0x10000,
	MEMORY_NODE_SIZE = 24,
};

struct MemoryNode
{
	unsigned short prev;
	unsigned short next;
	unsigned int padding[5];
};
static_assert(sizeof(MemoryNode) == MEMORY_NODE_SIZE, "MemoryNode (Store)");

struct alignas(128) scrMemTreeGlob_t
{
	MemoryNode *nodes;
	alignas(128) unsigned char leftBits[256];  // how many zeroes a byte ends with
	unsigned char numBits[256];                // how many bits it has set
	unsigned char logBits[256];                // how many it needs
	unsigned short *head;                      // by size, the tree's top
};
static_assert(__builtin_offsetof(scrMemTreeGlob_t, leftBits) == 0x80 && __builtin_offsetof(scrMemTreeGlob_t, head) == 0x380, "scrMemTreeGlob_t (x64)");
extern scrMemTreeGlob_t gScrMemTreeGlob;

void MT_AddMemoryNode(int newNode, int size);
bool MT_RemoveMemoryNode(int oldNode, int size);
void MT_RemoveHeadMemoryNode(int size);
int MT_GetSize(int numBytes);
void MT_Error(const char *funcName, int numBytes);

// 0082E530  clientscript/cscr_memorytree.cpp:257 (inlined)
static int MT_GetScore(int num)
{
	int left = MEMORY_NODE_COUNT - num;
	int high = left >> 8 & 0xFF;
	int low = left & 0xFF;
	unsigned char bits = gScrMemTreeGlob.leftBits[low];
	if (!low)
		bits += gScrMemTreeGlob.leftBits[high];
	return left - gScrMemTreeGlob.numBits[high] - gScrMemTreeGlob.numBits[low] + (1 << bits);
}

// 0082E5D0  clientscript/cscr_memorytree.cpp:283 (140505450)
void MT_AddMemoryNode(int newNode, int size)
{
	MemoryNode *nodes = gScrMemTreeGlob.nodes;
	unsigned short *parent = &gScrMemTreeGlob.head[size];
	int nodeNum = 0;
	int level = MEMORY_NODE_COUNT;
	for (int node = *parent; node; node = *parent)
	{
		if (MT_GetScore(node) < MT_GetScore(newNode))
		{
			// it takes this one's place, and what was there moves down
			*parent = static_cast<unsigned short>(newNode);
			nodes[newNode] = nodes[node];
			for (int above = newNode; node;)
			{
				level >>= 1;
				if (node < nodeNum)
				{
					parent = &nodes[above].prev;
					nodeNum -= level;
				}
				else
				{
					parent = &nodes[above].next;
					nodeNum += level;
				}
				int below = *parent;
				*parent = static_cast<unsigned short>(node);
				nodes[node] = nodes[below];
				above = node;
				node = below;
			}
			return;
		}
		level >>= 1;
		if (newNode < nodeNum)
		{
			parent = &nodes[node].prev;
			nodeNum -= level;
		}
		else
		{
			parent = &nodes[node].next;
			nodeNum += level;
		}
	}
	*parent = static_cast<unsigned short>(newNode);
	nodes[newNode].prev = 0;
	nodes[newNode].next = 0;
}

// name made up: the second half of MT_RemoveMemoryNode and MT_RemoveHeadMemoryNode. What hung below the node that goes
// moves up, the higher score first.
static void MT_CloseGap(unsigned short *parent, MemoryNode oldNodeValue)
{
	MemoryNode *nodes = gScrMemTreeGlob.nodes;
	for (;;)
	{
		int node;
		if (!oldNodeValue.prev)
		{
			node = oldNodeValue.next;
			*parent = oldNodeValue.next;
			if (!node)
				return;
			parent = &nodes[node].next;
		}
		else if (oldNodeValue.next && MT_GetScore(oldNodeValue.prev) < MT_GetScore(oldNodeValue.next))
		{
			node = oldNodeValue.next;
			*parent = oldNodeValue.next;
			parent = &nodes[node].next;
		}
		else
		{
			node = oldNodeValue.prev;
			*parent = oldNodeValue.prev;
			parent = &nodes[node].prev;
		}
		MemoryNode value = nodes[node];
		nodes[node] = oldNodeValue;
		oldNodeValue = value;
	}
}

// 0082E850  clientscript/cscr_memorytree.cpp:363 (140505630): false when it isn't among the free blocks of its size
bool MT_RemoveMemoryNode(int oldNode, int size)
{
	MemoryNode *nodes = gScrMemTreeGlob.nodes;
	unsigned short *parent = &gScrMemTreeGlob.head[size];
	int nodeNum = 0;
	int level = MEMORY_NODE_COUNT;
	for (int node = *parent; node; node = *parent)
	{
		if (oldNode == node)
		{
			MT_CloseGap(parent, nodes[oldNode]);
			return true;
		}
		if (oldNode == nodeNum)
			return false;
		level >>= 1;
		if (oldNode < nodeNum)
		{
			parent = &nodes[node].prev;
			nodeNum -= level;
		}
		else
		{
			parent = &nodes[node].next;
			nodeNum += level;
		}
	}
	return false;
}

// 0082EA40  clientscript/cscr_memorytree.cpp:453 (140505820)
void MT_RemoveHeadMemoryNode(int size)
{
	unsigned short *parent = &gScrMemTreeGlob.head[size];
	MT_CloseGap(parent, gScrMemTreeGlob.nodes[*parent]);
}

// name made up (1405059C0): the end of 0082ECB0 MT_GetSize and 0082ED70 MT_AllocIndex when there is no memory: another
// thread's error ends the level, the server's the script
void MT_Error(const char *funcName, int numBytes)
{
	if (!Sys_IsServerThread())
		Com_Error(ERR_DROP, "\x15%s: failed allocation of %d bytes for script usage", funcName, numBytes);
	Scr_TerminalError(SCRIPTINSTANCE_SERVER, "failed memory allocation for script usage");
}

// 0082ECB0  clientscript/cscr_memorytree.cpp:575 (140505A80): the size, a power of two of nodes, that holds the bytes
int MT_GetSize(int numBytes)
{
	if (numBytes >= MEMORY_NODE_COUNT)
	{
		MT_Error("MT_GetSize: max allocation exceeded", numBytes);
		return 0;
	}
	int numBuckets = (numBytes + MEMORY_NODE_SIZE - 1) / MEMORY_NODE_SIZE - 1;
	if (numBuckets > 255)
		return gScrMemTreeGlob.logBits[numBuckets >> 8] + 8;
	return gScrMemTreeGlob.logBits[numBuckets];
}

// 0082ED70  clientscript/cscr_memorytree.cpp:594 (140505AF0)
unsigned int MT_AllocIndex(int numBytes)
{
	int size = MT_GetSize(numBytes);
	Sys_EnterCriticalSection(CRITSECT_MEMORY_TREE);
	int newSize = size;
	unsigned int nodeNum;
	for (;; ++newSize)
	{
		if (newSize > MEMORY_NODE_BITS)
		{
			Sys_LeaveCriticalSection(CRITSECT_MEMORY_TREE);
			MT_Error("MT_AllocIndex", numBytes);
			return 0;
		}
		nodeNum = gScrMemTreeGlob.head[newSize];
		if (nodeNum)
			break;
	}
	MT_RemoveHeadMemoryNode(newSize);
	while (newSize != size)
	{
		--newSize;  // the half that isn't needed is free
		MT_AddMemoryNode(static_cast<int>(nodeNum + (1u << newSize)), newSize);
	}
	Sys_LeaveCriticalSection(CRITSECT_MEMORY_TREE);
	return static_cast<unsigned short>(nodeNum);
}

// 0082EFE0  clientscript/cscr_memorytree.cpp:654 (140505BC0): with its other half when that is free too, and so on
void MT_FreeIndex(unsigned int nodeNum, int numBytes)
{
	int size = MT_GetSize(numBytes);
	Sys_EnterCriticalSection(CRITSECT_MEMORY_TREE);
	for (; size != MEMORY_NODE_BITS; ++size)
	{
		unsigned int lowBit = 1u << size;
		if (!MT_RemoveMemoryNode(static_cast<int>(lowBit ^ nodeNum), size))
			break;
		nodeNum &= ~lowBit;
	}
	MT_AddMemoryNode(static_cast<int>(nodeNum), size);
	Sys_LeaveCriticalSection(CRITSECT_MEMORY_TREE);
}
#endif
