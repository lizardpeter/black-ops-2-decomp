// clientscript/cscr_memorytree.cpp, Store build. The free nodes occupy the same 24-byte blocks
// used for live strings and vectors. Each size class has a separate root.
#pragma once
#ifdef T6_STORE
struct MemoryNode
{
	unsigned short prev;
	unsigned short next;
	unsigned int padding[5];
};
static_assert(sizeof(MemoryNode) == 24 && __builtin_offsetof(MemoryNode, next) == 2, "MemoryNode");

struct scrMemTreeGlob_t
{
	MemoryNode *nodes;
	unsigned char unknown8[0x80 - 8];
	unsigned char leftBits[256];
	unsigned char numBits[256];
	unsigned char logBits[256];
	unsigned short *head;
};
static_assert(__builtin_offsetof(scrMemTreeGlob_t, leftBits) == 0x80, "scrMemTreeGlob_t.leftBits");
static_assert(__builtin_offsetof(scrMemTreeGlob_t, numBits) == 0x180, "scrMemTreeGlob_t.numBits");
static_assert(__builtin_offsetof(scrMemTreeGlob_t, logBits) == 0x280, "scrMemTreeGlob_t.logBits");
static_assert(__builtin_offsetof(scrMemTreeGlob_t, head) == 0x380, "scrMemTreeGlob_t.head");

extern scrMemTreeGlob_t gScrMemTreeGlob;
void MT_AddMemoryNode(int newNode, int size);
bool MT_RemoveMemoryNode(int oldNode, int size);
void MT_RemoveHeadMemoryNode(int size);
int MT_GetSize(int numBytes);
unsigned int MT_AllocIndex(int numBytes);
void MT_FreeIndex(unsigned int nodeNum, int numBytes);
void MT_Free(void *p, int numBytes);
void MT_AllocationError(const char *function, int numBytes);  // name made up, Store only
#endif
