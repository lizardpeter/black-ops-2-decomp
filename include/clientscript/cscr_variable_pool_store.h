// The Store physical-memory arena used by the script pools. Server names, with the positions
// checked against the two ends accessed in MP 14050C180 and ZM 14050D310.
#pragma once
#ifdef T6_STORE
struct PhysicalMemoryPrim
{
	const char *allocName;
	unsigned int allocListCount;
	unsigned int pos;
	unsigned char unknown10[0x510 - 0x10];
};
struct PhysicalMemory
{
	const char *name;
	unsigned char *buf;
	PhysicalMemoryPrim prim[2];
};
static_assert(sizeof(PhysicalMemoryPrim) == 0x510, "PhysicalMemoryPrim (Store)");
static_assert(__builtin_offsetof(PhysicalMemory, buf) == 8, "PhysicalMemory.buf");
static_assert(__builtin_offsetof(PhysicalMemory, prim[0].pos) == 0x1C, "PhysicalMemory low position");
static_assert(__builtin_offsetof(PhysicalMemory, prim[1].pos) == 0x52C, "PhysicalMemory high position");
#endif
