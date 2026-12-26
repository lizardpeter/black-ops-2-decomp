// bdLobby social and matchmaking task results.
#ifdef T6_STORE
#include "demonware/bd_result_store.h"
#include "demonware/bd_byte_buffer_store.h"
#include <string.h>

extern "C" TaskResult *BdConstructTaskResult(TaskResult *);
extern "C" void BdDestroyTaskResult(TaskResult *);
extern "C" void BdFree(void *);
extern "C" TaskResult::Methods BdSessionIDVtable;
extern "C" TaskResult::Methods BdSessionInviteVtable;

struct bdNotification
{
	TaskResult base;
	unsigned m_type;
	unsigned m_timeStamp;
	unsigned long long m_ID;
	unsigned long long m_sourceUser;
	char m_sourceUserName[64];
	unsigned long long m_affectedUser;
	char m_affectedUserName[64];
	unsigned long long m_teamID;
	char m_teamName[64];
};

struct bdSessionInvite
{
	TaskResult base;
	unsigned long long m_senderID;
	char m_senderName[64];
	bdSessionID m_sessionID;
	unsigned char m_attachment[1024];
	unsigned m_attachmentSize;
};

static_assert(__builtin_offsetof(bdNotification, m_teamName) == 0xb0);
static_assert(__builtin_offsetof(bdSessionInvite, m_sessionID) == 0x50);
static_assert(sizeof(bdSessionInvite) == 0x468);

// B1407. Only the last pair of fields determines the return value.
extern "C" bool BdNotificationDeserialize(bdNotification *result, ByteBuffer **input)
{
	// The original reads the type through a local and copies it even on failure.
	unsigned type;
	bool ok = BdByteBufferReadUInt32(*input, &type);
	result->m_type = type;
	if (ok && BdByteBufferReadUInt32(*input, &result->m_timeStamp))
		BdByteBufferReadUInt64(*input, &result->m_ID);
	if (BdByteBufferReadUInt64(*input, &result->m_sourceUser))
		BdByteBufferReadString(*input, result->m_sourceUserName, sizeof(result->m_sourceUserName));
	if (BdByteBufferReadUInt64(*input, &result->m_affectedUser))
		BdByteBufferReadString(*input, result->m_affectedUserName, sizeof(result->m_affectedUserName));
	return FinishResultRead(input,
		BdByteBufferReadUInt64(*input, &result->m_teamID) &&
		BdByteBufferReadString(*input, result->m_teamName, sizeof(result->m_teamName)));
}

extern "C" bdSessionID *BdConstructSessionID(bdSessionID *result)
{
	BdConstructTaskResult(&result->base);
	result->base.vtable = &BdSessionIDVtable;
	memset(result->m_sessionID, 0, sizeof(result->m_sessionID));
	return result;
}

extern "C" bdSessionInvite *BdConstructSessionInvite(bdSessionInvite *result)
{
	BdConstructTaskResult(&result->base);
	result->base.vtable = &BdSessionInviteVtable;
	result->m_senderID = 0;
	BdConstructSessionID(&result->m_sessionID);
	result->m_attachmentSize = 0;
	return result;
}

extern "C" void BdDestroySessionInvite(bdSessionInvite *result)
{
	result->base.vtable = &BdSessionInviteVtable;
	BdDestroyTaskResult(&result->m_sessionID.base);
	BdDestroyTaskResult(&result->base);
}

extern "C" bdSessionInvite *BdDeleteSessionInvite(bdSessionInvite *result, unsigned flags)
{
	BdDestroySessionInvite(result);
	if ((flags & 1) && !(flags & 4))
		BdFree(result);
	return result;
}

extern "C" unsigned BdSessionInviteSizeOf(const bdSessionInvite *)
{
	return sizeof(bdSessionInvite);
}

extern "C" bool BdSessionInviteDeserialize(bdSessionInvite *result, ByteBuffer **input)
{
	unsigned length = sizeof(result->m_sessionID.m_sessionID);
	bool ok = BdByteBufferReadUInt64(*input, &result->m_senderID) &&
	          BdByteBufferReadString(*input, result->m_senderName, sizeof(result->m_senderName)) &&
	          BdByteBufferReadBlob(*input, result->m_sessionID.m_sessionID, &length);
	result->m_attachmentSize = sizeof(result->m_attachment);
	ok = ok && BdByteBufferReadBlob(*input, result->m_attachment, &result->m_attachmentSize);
	if (!ok)
		BdPlatformLog(2, "err/", "session invite",
		              R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdLobby\bdMatchMaking\bdSessionInvite.cpp)",
		              "bdSessionInvite::deserialize", 39, "Deserialization failed");
	return FinishResultRead(input, ok);
}

#ifndef T6_STORE_SP
struct bdTwitterSearchResult
{
	void **vtable;
	char m_screenName[1024];
	char m_profileImageURL[560];
	char m_text[560];
	unsigned m_createdTimestamp;
};

struct bdTwitterUserAttribute
{
	void **vtable;
	unsigned m_name;
	char m_value[512];
};

static_assert(sizeof(bdTwitterSearchResult) == 0x870);
static_assert(sizeof(bdTwitterUserAttribute) == 0x210);

extern "C" unsigned BdTwitterSearchResultSizeOf(const bdTwitterSearchResult *)
{
	return sizeof(bdTwitterSearchResult);
}

extern "C" unsigned BdTwitterUserAttributeSizeOf(const bdTwitterUserAttribute *)
{
	return sizeof(bdTwitterUserAttribute);
}

extern "C" bool BdTwitterSearchResultDeserialize(bdTwitterSearchResult *result, ByteBuffer **input)
{
	memset(result->m_screenName, 0, sizeof(result->m_screenName));
	memset(result->m_profileImageURL, 0, sizeof(result->m_profileImageURL));
	memset(result->m_text, 0, sizeof(result->m_text));
	return FinishResultRead(input,
		BdByteBufferReadString(*input, result->m_screenName, sizeof(result->m_screenName)) &&
		BdByteBufferReadString(*input, result->m_profileImageURL, sizeof(result->m_profileImageURL)) &&
		BdByteBufferReadString(*input, result->m_text, sizeof(result->m_text)) &&
		BdByteBufferReadUInt32(*input, &result->m_createdTimestamp));
}

extern "C" void BdTwitterSearchResultSerialize(const bdTwitterSearchResult *result, BdReferencable *buffer)
{
	BdByteBufferWriteString(buffer, result->m_screenName, sizeof(result->m_screenName));
	BdByteBufferWriteString(buffer, result->m_profileImageURL, sizeof(result->m_profileImageURL));
	BdByteBufferWriteString(buffer, result->m_text, sizeof(result->m_text));
	BdByteBufferWriteUInt32(buffer, result->m_createdTimestamp);
}

extern "C" bool BdTwitterUserAttributeDeserialize(bdTwitterUserAttribute *result, ByteBuffer **input)
{
	memset(result->m_value, 0, sizeof(result->m_value));
	return FinishResultRead(input,
		BdByteBufferReadUInt32(*input, &result->m_name) &&
		BdByteBufferReadString(*input, result->m_value, sizeof(result->m_value)));
}

extern "C" void BdTwitterUserAttributeSerialize(const bdTwitterUserAttribute *result, BdReferencable *buffer)
{
	BdByteBufferWriteUInt32(buffer, result->m_name);
	BdByteBufferWriteString(buffer, result->m_value, sizeof(result->m_value));
}
#endif
#endif
