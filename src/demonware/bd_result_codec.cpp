// Demonware task results. Deserialize consumes a reference even on a failed
// read. Serialize borrows its buffer and does not return a success flag.
#ifdef T6_STORE
#include "demonware/bd_result_store.h"
#include "demonware/bd_byte_buffer_store.h"
#include "live/live_groups.h"
#include "live/live_storage_store.h"

extern "C" bool BdSessionIDDeserialize(bdSessionID *result, ByteBuffer **input)
{
	unsigned size = sizeof(result->m_sessionID);
	return FinishResultRead(input, BdByteBufferReadBlob(*input, result->m_sessionID, &size));
}

extern "C" void BdSessionIDSerialize(const bdSessionID *result, BdReferencable *buffer)
{
	BdByteBufferWriteBlob(buffer, result->m_sessionID, sizeof(result->m_sessionID));
}

// The two bdFileID methods share these entry points with bdEventLogID.
extern "C" bool BdEventLogIDDeserialize(bdEventLogID *result, ByteBuffer **input)
{
	return FinishResultRead(input, BdByteBufferReadUInt64(*input, &result->m_eventLogID));
}

extern "C" void BdEventLogIDSerialize(const bdEventLogID *result, BdReferencable *buffer)
{
	BdByteBufferWriteUInt64(buffer, result->m_eventLogID);
}

extern "C" bool BdCounterValueDeserialize(bdCounterValue *result, ByteBuffer **input)
{
	return FinishResultRead(input, BdByteBufferReadUInt32(*input, &result->m_counterID)
	                  && BdByteBufferReadInt64(*input, &result->m_counterValue));
}

extern "C" void BdCounterValueSerialize(const bdCounterValue *result, BdReferencable *buffer)
{
	BdByteBufferWriteUInt32(buffer, result->m_counterID);
	BdByteBufferWriteInt64(buffer, result->m_counterValue);
}

extern "C" bool BdGroupCountDeserialize(GroupCount *result, ByteBuffer **input)
{
	return FinishResultRead(input, BdByteBufferReadUInt32(*input, &result->groupID)
	                  && BdByteBufferReadUInt32(*input, &result->count));
}

extern "C" void BdGroupCountSerialize(const GroupCount *result, BdReferencable *buffer)
{
	BdByteBufferWriteUInt32(buffer, result->groupID);
	BdByteBufferWriteUInt32(buffer, result->count);
}

extern "C" bool BdFileDataDeserialize(bdFileData *result, ByteBuffer **input)
{
	return FinishResultRead(input, BdByteBufferReadBlob(*input, static_cast<unsigned char *>(result->m_fileData),
	                                          &result->m_fileSize));
}

extern "C" bool BdFeatureBanInfoDeserialize(bdFeatureBanInfo *result, ByteBuffer **input)
{
	return FinishResultRead(input, BdByteBufferReadUInt64(*input, &result->m_category)
	                  && BdByteBufferReadUInt32(*input, &result->m_secondsRemaining));
}

extern "C" bool BdTimeStampDeserialize(bdTimeStamp *result, ByteBuffer **input)
{
	return FinishResultRead(input, BdByteBufferReadUInt32(*input, &result->m_timeStamp));
}

#ifndef T6_STORE_SP
extern "C" bool BdBoolResultDeserialize(bdBoolResult *result, ByteBuffer **input)
{
	return FinishResultRead(input, BdByteBufferReadBool(*input, &result->m_result));
}

extern "C" void BdBoolResultSerialize(const bdBoolResult *result, BdReferencable *buffer)
{
	BdByteBufferWriteBool(buffer, result->m_result);
}

extern "C" bool BdRichPresenceInfoDeserialize(bdRichPresenceInfo *result, ByteBuffer **input)
{
	result->m_count = sizeof(result->m_richPresence);
	return FinishResultRead(input, BdByteBufferReadBool(*input, &result->m_online)
	                  && BdByteBufferReadBlob(*input, result->m_richPresence, &result->m_count));
}

extern "C" void BdRichPresenceInfoSerialize(const bdRichPresenceInfo *result, BdReferencable *buffer)
{
	// The outbound record contains only the blob.
	BdByteBufferWriteBlob(buffer, result->m_richPresence, result->m_count);
}

extern "C" bool BdTeamProfileDeserialize(bdTeamProfile *result, ByteBuffer **input)
{
	return FinishResultRead(input, BdByteBufferReadUInt64(*input, &result->m_teamID));
}

extern "C" bool BdLeagueSubdivisionHistoryResultDeserialize(bdLeagueSubdivisionHistoryResult *result, ByteBuffer **input)
{
	return FinishResultRead(input, BdByteBufferReadUInt64(*input, &result->m_seasonID)
	                  && BdByteBufferReadUInt64(*input, &result->m_subdivisionID));
}

extern "C" bool BdTeamMemberDeserialize(bdTeamMember *result, ByteBuffer **input)
{
	// B1400: the first read does not participate in the success condition.
	BdByteBufferReadUInt64(*input, &result->m_teamID);
	return FinishResultRead(input, BdByteBufferReadUInt64(*input, &result->m_userID)
	                  && BdByteBufferReadString(*input, result->m_userName, sizeof(result->m_userName))
	                  && BdByteBufferReadBool(*input, &result->m_isOnline)
	                  && BdByteBufferReadUByte8(*input, &result->m_status));
}

extern "C" bool BdUserInfoDeserialize(bdUserInfo *result, ByteBuffer **input)
{
	return FinishResultRead(input, BdByteBufferReadUInt64(*input, &result->m_userID)
	                  && BdByteBufferReadString(*input, result->m_userName, sizeof(result->m_userName)));
}

extern "C" bool BdTwitterAccountDeserialize(bdTwitterAccount *result, ByteBuffer **input)
{
	return FinishResultRead(input, BdByteBufferReadUInt64(*input, &result->m_accountID)
	                  && BdByteBufferReadString(*input, result->m_accountName, sizeof(result->m_accountName)));
}
#endif
#endif
