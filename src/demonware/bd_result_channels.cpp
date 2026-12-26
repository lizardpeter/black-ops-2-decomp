// Channel, location and file transfer result layouts from the server PDB.
// Store uses a 20-byte console identifier, as shown by both blob methods.
#ifdef T6_STORE
#include "demonware/bd_channels.h"
#include "demonware/bd_byte_buffer_store.h"
#include <string.h>

extern "C" TaskResult *BdConstructTaskResult(TaskResult *);
extern "C" void BdDestroyTaskResult(TaskResult *);

extern "C" TaskResult::Methods BdChannelInfoVtable;

extern "C" bdChannelInfo *BdConstructChannelInfo(bdChannelInfo *result)
{
	BdConstructTaskResult(&result->base);
	result->base.vtable = &BdChannelInfoVtable;
	result->m_channelID = 0;
	result->m_numSubscribers = 0;
	result->m_maxSubscribers = 0;
	result->m_adminID = 0;
	result->m_isPasswordRequired = false;
	result->m_isPublicChannel = false;
	result->m_dataVersion = 0;
	return result;
}

extern "C" void BdDestroyChannelInfo(TaskResult *result)
{
	result->vtable = &BdChannelInfoVtable;
	BdDestroyTaskResult(result);
}

extern "C" bool BdChannelInfoDeserialize(bdChannelInfo *result, ByteBuffer **input)
{
	return FinishResultRead(input,
		BdByteBufferReadUInt64(*input, &result->m_channelID) &&
		BdByteBufferReadUInt32(*input, &result->m_numSubscribers) &&
		BdByteBufferReadUInt32(*input, &result->m_maxSubscribers));
}

extern "C" TaskResult::Methods BdChannelMemberVtable;

extern "C" bdChannelMember *BdConstructChannelMember(bdChannelMember *result)
{
	BdConstructTaskResult(&result->base);
	result->base.vtable = &BdChannelMemberVtable;
	result->m_userID = 0;
	result->m_userName[0] = 0;
	result->m_subscribedTimestamp = 0;
	return result;
}

extern "C" void BdDestroyChannelMember(TaskResult *result)
{
	result->vtable = &BdChannelMemberVtable;
	BdDestroyTaskResult(result);
}

struct bdYouTubeRegistrationResult
{
	TaskResult base;
	unsigned m_result;
};
static_assert(sizeof(bdYouTubeRegistrationResult) == 0x10);

extern "C" TaskResult::Methods BdYouTubeRegistrationResultVtable;

extern "C" bdYouTubeRegistrationResult *BdConstructYouTubeRegistrationResult(bdYouTubeRegistrationResult *result)
{
	BdConstructTaskResult(&result->base);
	result->base.vtable = &BdYouTubeRegistrationResultVtable;
	result->m_result = 0;
	return result;
}

extern "C" void BdDestroyYouTubeRegistrationResult(TaskResult *result)
{
	result->vtable = &BdYouTubeRegistrationResultVtable;
	BdDestroyTaskResult(result);
}

extern "C" bool BdYouTubeRegistrationResultDeserialize(bdYouTubeRegistrationResult *result, ByteBuffer **input)
{
	unsigned code;
	bool ok = BdByteBufferReadUInt32(*input, &code);
	if (ok)
		result->m_result = code;
	return FinishResultRead(input, ok);
}

extern "C" TaskResult::Methods BdDMLInfoVtable;

extern "C" bdDMLInfo *BdConstructDMLInfo(bdDMLInfo *result)
{
	BdConstructTaskResult(&result->base);
	result->base.vtable = &BdDMLInfoVtable;
	memset(result->m_countryCode, 0, sizeof(result->m_countryCode));
	memset(result->m_country, 0, sizeof(result->m_country));
	memset(result->m_region, 0, sizeof(result->m_region));
	memset(result->m_city, 0, sizeof(result->m_city));
	result->m_latitude = 0;
	result->m_longitude = 0;
	return result;
}

extern "C" void BdDestroyDMLInfo(TaskResult *result)
{
	result->vtable = &BdDMLInfoVtable;
	BdDestroyTaskResult(result);
}

extern "C" bool BdDMLInfoDeserialize(bdDMLInfo *result, ByteBuffer **input)
{
	return FinishResultRead(input,
		BdByteBufferReadString(*input, result->m_countryCode, sizeof(result->m_countryCode)) &&
		BdByteBufferReadString(*input, result->m_country, sizeof(result->m_country)) &&
		BdByteBufferReadString(*input, result->m_region, sizeof(result->m_region)) &&
		BdByteBufferReadString(*input, result->m_city, sizeof(result->m_city)) &&
		BdByteBufferReadFloat32(*input, &result->m_latitude) &&
		BdByteBufferReadFloat32(*input, &result->m_longitude));
}

struct bdConsoleID
{
	TaskResult base;
	unsigned char m_id[20];
};
static_assert(sizeof(bdConsoleID) == 0x20);

extern "C" TaskResult::Methods BdConsoleIDVtable;

extern "C" bdConsoleID *BdConstructConsoleID(bdConsoleID *result)
{
	BdConstructTaskResult(&result->base);
	result->base.vtable = &BdConsoleIDVtable;
	memset(result->m_id, 0, sizeof(result->m_id));
	return result;
}

extern "C" void BdDestroyConsoleID(TaskResult *result)
{
	result->vtable = &BdConsoleIDVtable;
	BdDestroyTaskResult(result);
}

extern "C" bool BdConsoleIDDeserialize(bdConsoleID *result, ByteBuffer **input)
{
	unsigned length = sizeof(result->m_id);
	return FinishResultRead(input, BdByteBufferReadBlob(*input, result->m_id, &length));
}

extern "C" void BdConsoleIDSerialize(const bdConsoleID *result, BdReferencable *buffer)
{
	BdByteBufferWriteBlob(buffer, result->m_id, sizeof(result->m_id));
}

#ifndef T6_STORE_SP

struct bdURL
{
	TaskResult base;
	char m_url[384];
	unsigned short m_serverType;
	char m_serverIndex[128];
	unsigned long long m_fileID;
};
static_assert(sizeof(bdURL) == 0x218);

extern "C" TaskResult::Methods BdURLVtable;

extern "C" bdURL *BdConstructURL(bdURL *result)
{
	BdConstructTaskResult(&result->base);
	result->base.vtable = &BdURLVtable;
	result->m_url[0] = 0;
	result->m_serverType = 0;
	result->m_serverIndex[0] = 0;
	result->m_fileID = 0;
	return result;
}

extern "C" bool BdURLDeserialize(bdURL *result, ByteBuffer **input)
{
	return FinishResultRead(input,
		BdByteBufferReadString(*input, result->m_url, sizeof(result->m_url)) &&
		BdByteBufferReadUInt16(*input, &result->m_serverType) &&
		BdByteBufferReadString(*input, result->m_serverIndex, sizeof(result->m_serverIndex)) &&
		BdByteBufferReadUInt64(*input, &result->m_fileID));
}

struct bdPreCopyResult
{
	TaskResult base;
	bdURL *m_source;
	char m_destination[384];
	unsigned m_fileSize;
};
static_assert(sizeof(bdPreCopyResult) == 0x198);

extern "C" TaskResult::Methods BdPreCopyResultVtable;

extern "C" bdPreCopyResult *BdConstructPreCopyResult(bdPreCopyResult *result)
{
	BdConstructTaskResult(&result->base);
	result->base.vtable = &BdPreCopyResultVtable;
	result->m_source = nullptr;
	result->m_destination[0] = 0;
	result->m_fileSize = 0;
	return result;
}

extern "C" bool BdPreCopyResultDeserialize(bdPreCopyResult *result, ByteBuffer **input)
{
	result->m_destination[0] = 0;
	result->m_fileSize = 0;
	if (!result->m_source)
		return FinishResultRead(input, false);

	BdReferencable *ref = *input ? &(*input)->reference : nullptr;
	if (ref)
		++ref->count;
	TaskResult *source = &result->m_source->base;
	return FinishResultRead(input,
		source->vtable->deserialize(source, &ref) &&
		BdByteBufferReadString(*input, result->m_destination, sizeof(result->m_destination)) &&
		BdByteBufferReadUInt32(*input, &result->m_fileSize));
}
#endif
#endif
