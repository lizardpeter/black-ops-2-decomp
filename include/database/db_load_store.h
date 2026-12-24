// database/db_load.cpp, db_stream.cpp, Store build: what loading a zone's assets out of its stream uses.
//
// A zone is a stream of structures as they lie in memory. A pointer in it isn't one yet: its low 32 bits say what it
// becomes, DB_INLINE for "what it points to follows here", DB_INSERT the same with a slot kept for later references to
// the pointer, anything else one more than an offset into one of the zone's blocks (3 bits of block, 29 of offset).
#pragma once
#ifdef T6_STORE
#include "database/db_registry.h"

struct XBlock
{
	unsigned char *data;
	unsigned int size;
};
static_assert(sizeof(XBlock) == 0x10, "XBlock");

struct XAsset
{
	XAssetType type;
	XAssetHeader header;
};
struct XAssetEntry
{
	XAsset asset;
	unsigned char zoneIndex;
	bool inuse;
	unsigned short nextHash;
	unsigned short nextOverride;
	unsigned short usageFrame;
};
static_assert(sizeof(XAssetEntry) == 0x18 && __builtin_offsetof(XAssetEntry, zoneIndex) == 0x10, "XAssetEntry");

enum XFileBlock : unsigned int  // the server's XFILE_BLOCK_ names
{
	XFILE_BLOCK_TEMP = 0,
	XFILE_BLOCK_RUNTIME_VIRTUAL = 1,
	XFILE_BLOCK_RUNTIME_PHYSICAL = 2,
	XFILE_BLOCK_DELAY_VIRTUAL = 3,
	XFILE_BLOCK_DELAY_PHYSICAL = 4,
	XFILE_BLOCK_VIRTUAL = 5,
	XFILE_BLOCK_PHYSICAL = 6,
	XFILE_BLOCK_STREAMER_RESERVE = 7,
	MAX_XFILE_COUNT = 8,
};

enum : unsigned int
{
	DB_INLINE = 0xFFFFFFFF,
	DB_INSERT = 0xFFFFFFFE,
};

extern XBlock *g_streamBlocks;
extern unsigned char *g_streamPos __asm__("t6s@database/db_stream.cpp@@g_streamPos");

bool Load_Stream(bool atStreamStart, const void *ptr, int size);
void DB_PushStreamPos(unsigned int index);
void DB_PopStreamPos();
XAssetEntry *DB_LinkXAssetEntry(XAsset *newAsset, int allowOverride);
void Load_XString(bool atStreamStart);
void Load_XStringCustom(const char **str);
extern const char **varXString;

// 00557610  database/db_stream.cpp:109 (inlined): the next address with none of `alignment`'s bits set
inline unsigned char *DB_AllocStreamPos(int alignment)
{
	g_streamPos = reinterpret_cast<unsigned char *>((reinterpret_cast<unsigned long long>(g_streamPos) + alignment) &
	                                                ~static_cast<long long>(alignment));
	return g_streamPos;
}

// 005576E0  database/db_stream.cpp:133 (inlined)
inline const void **DB_InsertPointer()
{
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	const void **pointer = reinterpret_cast<const void **>(DB_AllocStreamPos(7));
	g_streamPos += sizeof(void *);
	DB_PopStreamPos();
	return pointer;
}

// name made up: a named asset's structure starts with its name
inline void Load_Name(const char **name)
{
	varXString = name;
	Load_XString(false);
}

inline unsigned char *DB_OffsetToPointer(unsigned int offset)  // name made up: what the two below share
{
	--offset;
	return g_streamBlocks[offset >> 29].data + (offset & 0x1FFFFFFF);
}
// 005578E0  database/db_stream_load.cpp:83 (inlined): to the pointer DB_InsertPointer kept
template <typename T>
inline void DB_ConvertOffsetToAlias(T **data)
{
	*data = *reinterpret_cast<T **>(DB_OffsetToPointer(static_cast<unsigned int>(reinterpret_cast<unsigned long long>(*data))));
}
// database/db_stream_load.cpp (inlined): to the place itself
template <typename T>
inline void DB_ConvertOffsetToPointer(T **data)
{
	*data = reinterpret_cast<T *>(DB_OffsetToPointer(static_cast<unsigned int>(reinterpret_cast<unsigned long long>(*data))));
}

struct MemoryBlock
{
	const char *name;
	bool mainMem;
	bool videoMem;
	bool streamMem;
	unsigned int size;
	unsigned int alignment;
	unsigned char *data;
};
static_assert(sizeof(MemoryBlock) == 0x20 && __builtin_offsetof(MemoryBlock, data) == 0x18, "MemoryBlock");
#endif
