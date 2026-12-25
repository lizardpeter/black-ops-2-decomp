// database/db_stream.cpp and db_stream_load.cpp, Store build: where a zone's stream is, in each of its blocks. Each comment
// gives the server's address and the Store MP's.
#define T6_SOURCE "database/db_stream.cpp"
#ifdef T6_STORE
#include "database/db_load_store.h"
#include "t6_static.h"

#include <string.h>

struct StreamDelayInfo
{
	const void *ptr;
	int size;
};
static_assert(sizeof(StreamDelayInfo) == 0x10, "StreamDelayInfo");
struct StreamPosInfo
{
	unsigned char *pos;
	unsigned int index;
};
static_assert(sizeof(StreamPosInfo) == 0x10, "StreamPosInfo");

enum { STREAM_POS_STACK_SIZE = 64, STREAM_DELAY_SIZE = 4096 };
T6_STATIC StreamPosInfo g_streamPosStack[STREAM_POS_STACK_SIZE] T6_AT("", "g_streamPosStack");
T6_STATIC unsigned int g_streamPosStackIndex T6_AT("", "g_streamPosStackIndex");
extern unsigned int g_streamPosIndex;
extern unsigned char *g_streamPosArray[MAX_XFILE_COUNT];
extern unsigned int g_streamDelayIndex;
extern StreamDelayInfo g_streamDelayArray[STREAM_DELAY_SIZE];

void DB_LoadXFileData(unsigned char *pos, int size);

// name made up: goes to a block, whose place is kept in g_streamPosArray while another is used
static void DB_SetStreamIndex(unsigned int index)
{
	if (index == g_streamPosIndex)
		return;
	g_streamPosArray[g_streamPosIndex] = g_streamPos;
	g_streamPosIndex = index;
	g_streamPos = g_streamPosArray[index];
	g_streamPosArray[index] = nullptr;
}

// 00557490  database/db_stream.cpp:65 (140218420)
void DB_PushStreamPos(unsigned int index)
{
	StreamPosInfo &info = g_streamPosStack[g_streamPosStackIndex++];
	info.index = g_streamPosIndex;
	DB_SetStreamIndex(index);
	info.pos = g_streamPos;
}

// 00557570  database/db_stream.cpp:78 (1402184B0): what the temporary block held is given up
void DB_PopStreamPos()
{
	const StreamPosInfo &info = g_streamPosStack[--g_streamPosStackIndex];
	if (g_streamPosIndex == XFILE_BLOCK_TEMP)
		g_streamPos = info.pos;
	DB_SetStreamIndex(info.index);
}

// 00557740  database/db_stream_load.cpp:20 (140218530): fills in what is at the stream's place, now or, for the delayed
// blocks, later; false when there is nothing in it to load yet
bool Load_Stream(bool atStreamStart, const void *ptr, int size)
{
	if (!atStreamStart || !size)
		return true;
	bool loaded = true;
	switch (g_streamPosIndex)
	{
	case XFILE_BLOCK_TEMP:
	case XFILE_BLOCK_VIRTUAL:
	case XFILE_BLOCK_PHYSICAL:
		DB_LoadXFileData(static_cast<unsigned char *>(const_cast<void *>(ptr)), size);
		break;
	case XFILE_BLOCK_RUNTIME_VIRTUAL:
	case XFILE_BLOCK_RUNTIME_PHYSICAL:
		memset(const_cast<void *>(ptr), 0, size);
		loaded = false;
		break;
	case XFILE_BLOCK_DELAY_VIRTUAL:
	case XFILE_BLOCK_DELAY_PHYSICAL:
	{
		StreamDelayInfo &info = g_streamDelayArray[g_streamDelayIndex++];
		info.ptr = ptr;
		info.size = size;
		loaded = false;
		break;
	}
	case XFILE_BLOCK_STREAMER_RESERVE:
		return false;
	}
	g_streamPos += size;
	return loaded;
}
#endif
