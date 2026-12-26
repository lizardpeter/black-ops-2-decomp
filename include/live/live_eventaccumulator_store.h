// live/live_elite.cpp in the PC server PDB. The Store event log uses the same writer and two segments,
// with 64-bit cursors. Only the client that collects post-match events uses it.
#pragma once
#if defined(T6_STORE) && !defined(T6_STORE_ZM) && !defined(T6_STORE_SP)
#include "universal/q_shared.h"

struct segment
{
	char *startPos;
	char *endPos;
	int numItems;

	bool hasData() const { return startPos && endPos && endPos > startPos; }
	void clear()
	{
		startPos = endPos = nullptr;
		numItems = 0;
	}
};

struct jsonWriter
{
	char *buffer;
	int bufferLength;
	char *currentPos;
	char *endPos;
	int objectCounter;
	int matchObjectLevel;
	int categoryObjectLevel;
	bool emptyObject;
	bool writeStatus;
	bool terminateStatus;

	void beginObject();
	void terminate(int minObjectCounter);
	bool checkJSON(char *strJSON);

	// Inlined. Closing braces may consume the space reserved at the end of the buffer.
	bool write(const char *text, bool terminating = false)
	{
		char *limit = terminating ? buffer + bufferLength : endPos;
		if (!text || currentPos >= limit)
			return false;
		const int length = Com_sprintf(currentPos, int(limit - currentPos), "%s", text);
		if (length <= 0)
		{
			*currentPos = 0;
			return false;
		}
		currentPos += length;
		return true;
	}
};
static_assert(sizeof(jsonWriter) == 0x30);
static_assert(__builtin_offsetof(jsonWriter, currentPos) == 0x10);
static_assert(__builtin_offsetof(jsonWriter, endPos) == 0x18);
static_assert(__builtin_offsetof(jsonWriter, objectCounter) == 0x20);
static_assert(__builtin_offsetof(jsonWriter, writeStatus) == 0x2D);

struct eventAccumulator
{
	int controllerIndex;
	jsonWriter writer;
	segment category;
	segment match;
	int numMatches;
	unsigned long long fileID;
	int eventType;

	bool validConfig();
	void writeCategoryValue(char *strValue, bool isNameValuePair, bool checkDvarAllowedWrite);
	void endMatch();
	void endCategory();
	bool canFlush();
	bool flush();
	void startMatch();
	void reset();
};
static_assert(sizeof(eventAccumulator) == 0x80);
static_assert(__builtin_offsetof(eventAccumulator, writer) == 8);
static_assert(__builtin_offsetof(eventAccumulator, writer.objectCounter) == 0x28);
static_assert(__builtin_offsetof(eventAccumulator, writer.writeStatus) == 0x35);
static_assert(__builtin_offsetof(eventAccumulator, category.numItems) == 0x48);
static_assert(__builtin_offsetof(eventAccumulator, match) == 0x50);
static_assert(__builtin_offsetof(eventAccumulator, numMatches) == 0x68);
static_assert(__builtin_offsetof(eventAccumulator, fileID) == 0x70);
static_assert(__builtin_offsetof(eventAccumulator, eventType) == 0x78);

extern eventAccumulator g_eventAccumulator[];
#endif
