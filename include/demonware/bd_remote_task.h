#pragma once
// DemonWare's remote tasks (bdRemoteTask) as the Store's library lays them out: a request to the online service and
// where its answer goes. The field names are the server's PDB's (bdRemoteTask, 32-bit there), without the m_.
#include "demonware/bd_reference.h"

struct ByteBuffer
{
	BdReferencable reference;
	unsigned size;
	unsigned char *data;
	const unsigned char *cursor;  // m_readPtr
	unsigned char *writePtr;
	bool typeChecked;
	bool typeCheckedCopy;
	bool allocatedData;
};

// bdTaskResult: one result, read from the reply by its own deserialize (which releases the reference it is given)
struct TaskResult
{
	struct Methods
	{
		void *destroy;
		bool (*deserialize)(TaskResult *, BdReferencable **reply);
		unsigned (*sizeOf)(TaskResult *);
	};
	Methods *vtable;
};

struct TaskResultProcessor
{
	struct Methods
	{
		void *destroy;
		bool (*processResult)(TaskResultProcessor *, TaskResult *, unsigned count);
	};
	Methods *vtable;
};

struct RemoteTask
{
	BdReferencable reference;
	unsigned long long timer;
	float timeout;
	unsigned state;
	BdReferencable *reply;
	TaskResult *result;              // an array of maxNumResults, or
	TaskResult **resultList;         // a list of as many
	unsigned numResults;             // the server's word
	unsigned maxNumResults;
	unsigned totalNumResults;
	unsigned long long transaction;
	unsigned errorCode;
	TaskResultProcessor *resultProcessor;
};

static_assert(__builtin_offsetof(ByteBuffer, size) == 0x10);
static_assert(__builtin_offsetof(ByteBuffer, data) == 0x18);
static_assert(__builtin_offsetof(ByteBuffer, cursor) == 0x20);
static_assert(__builtin_offsetof(ByteBuffer, writePtr) == 0x28);
static_assert(__builtin_offsetof(ByteBuffer, typeChecked) == 0x30);
static_assert(__builtin_offsetof(ByteBuffer, typeCheckedCopy) == 0x31);
static_assert(__builtin_offsetof(ByteBuffer, allocatedData) == 0x32);
static_assert(sizeof(ByteBuffer) == 0x38);
static_assert(__builtin_offsetof(RemoteTask, timer) == 0x10);
static_assert(__builtin_offsetof(RemoteTask, timeout) == 0x18);
static_assert(__builtin_offsetof(RemoteTask, state) == 0x1c);
static_assert(__builtin_offsetof(RemoteTask, result) == 0x28);
static_assert(__builtin_offsetof(RemoteTask, numResults) == 0x38);
static_assert(__builtin_offsetof(RemoteTask, maxNumResults) == 0x3c);
static_assert(__builtin_offsetof(RemoteTask, totalNumResults) == 0x40);
static_assert(__builtin_offsetof(RemoteTask, transaction) == 0x48);
static_assert(__builtin_offsetof(RemoteTask, errorCode) == 0x50);
static_assert(__builtin_offsetof(RemoteTask, resultProcessor) == 0x58);
static_assert(sizeof(RemoteTask) == 0x60);

extern "C" void BdPlatformLog(int, const char *, const char *, const char *, const char *, int, const char *, ...);
extern "C" bool BdByteBufferReadUInt32(ByteBuffer *buffer, unsigned *value);

inline void ReleaseOwned(BdReferencable *&reference)
{
	if (reference && reference->release())
		reference = nullptr;
}

inline void ReadTaskResult(TaskResult *result, BdReferencable *reply)
{
	auto *deserialize = result->vtable->deserialize;
	if (reply)
		++reply->count;
	deserialize(result, &reply);
}

// bdReference<bdRemoteTask>, as a service's request returns it: gives its count back when it ends
struct RemoteTaskRef  // name made up
{
	RemoteTask *m_ptr;
	~RemoteTaskRef()
	{
		if (m_ptr)
			m_ptr->reference.release();
	}
};
