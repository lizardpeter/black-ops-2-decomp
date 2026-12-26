// bdLobby/bdEventLog: event payloads and their result base in the Store executables.
#define T6_SOURCE "demonware/bd_event_log.cpp"
#ifdef T6_STORE
#include "demonware/bd_event_log_store.h"

extern "C" TaskResult::Methods BdTaskResultVtable;
extern "C" bdEventInfo::Methods BdEventInfoVtable;
extern "C" void BdFree(void *);
extern "C" bool BdByteBufferReadBool(ByteBuffer *, bool *);
extern "C" bool BdByteBufferReadBlob(ByteBuffer *, unsigned char *, unsigned *);
extern "C" bool BdByteBufferReadString(ByteBuffer *, char *, unsigned);
extern "C" bool BdByteBufferWriteUInt32(BdReferencable *, unsigned);
extern "C" bool BdByteBufferWriteBool(BdReferencable *, bool);
extern "C" bool BdByteBufferWriteBlob(BdReferencable *, const void *, unsigned);
extern "C" bool BdByteBufferWriteString(BdReferencable *, const char *, unsigned);

// 009BEFE0 bdTaskResult::bdTaskResult  (1407EB260)
extern "C" TaskResult *BdConstructTaskResult(TaskResult *self)
{
	self->vtable = &BdTaskResultVtable;
	return self;
}

// 009BEFF0 bdTaskResult::~bdTaskResult  (1407EB270)
extern "C" void BdDestroyTaskResult(TaskResult *self)
{
	self->vtable = &BdTaskResultVtable;
}

// 009BF440 bdEventLog::bdEventLog  (1407EAB20)
extern "C" bdEventLog *BdConstructEventLog(bdEventLog *log, void *manager)
{
	log->m_remoteTaskManager = manager;
	return log;
}

// 009C3A70 bdEventInfo::bdEventInfo  (1407EFDD0)
extern "C" bdEventInfo *BdConstructEventInfo(bdEventInfo *info)
{
	BdConstructTaskResult(&info->base);
	info->base.vtable = &BdEventInfoVtable;
	info->m_isBinary = false;
	info->m_category = 0;
	info->m_length = 0;
	info->m_eventDesc = nullptr;
	return info;
}

// 009C3A90 bdEventInfo::~bdEventInfo  (1407EFE00)
extern "C" void BdDestroyEventInfo(bdEventInfo *info)
{
	info->base.vtable = &BdEventInfoVtable;
	BdDestroyTaskResult(&info->base);
}

// 009C3B00 bdEventInfo deleting destructor  (1407EFE10)
extern "C" bdEventInfo *BdDeleteEventInfo(bdEventInfo *info, unsigned flags)
{
	BdDestroyEventInfo(info);
	if ((flags & 1) && !(flags & 4))  // bit 2 selects the empty placement delete at 1400AE040
		BdFree(info);
	return info;
}

// 00535730 bdEventInfo::sizeOf  (1401F6AE0, folded with other functions returning 32)
extern "C" unsigned BdEventInfoSizeOf(const bdEventInfo *)
{
	return sizeof(bdEventInfo);
}

// 009C3B30 bdEventInfo::deserialize, vtable slot 1 (1407EFE70)
extern "C" bool BdEventInfoDeserialize(bdEventInfo *info, BdReferencable **reply)
{
	const bool header = BdByteBufferReadUInt32(reinterpret_cast<ByteBuffer *>(*reply), &info->m_category) &&
	                    BdByteBufferReadBool(reinterpret_cast<ByteBuffer *>(*reply), &info->m_isBinary);
	// B0556: the payload is read even after a header failure, and its own result isn't tested.
	ByteBuffer *buffer = reinterpret_cast<ByteBuffer *>(*reply);
	if (info->m_isBinary)
		BdByteBufferReadBlob(buffer, info->m_eventDesc, &info->m_length);
	else
		BdByteBufferReadString(buffer, reinterpret_cast<char *>(info->m_eventDesc), info->m_length);
	ReleaseOwned(*reply);
	return header;
}

// 009C3AA0 bdEventInfo::serialize  (1407EFF10)
extern "C" void BdEventInfoSerialize(const bdEventInfo *info, BdReferencable *buffer)
{
	BdByteBufferWriteUInt32(buffer, info->m_category);
	BdByteBufferWriteBool(buffer, info->m_isBinary);
	// B0557: serialization continues even when a preceding write failed.
	if (info->m_isBinary)
		BdByteBufferWriteBlob(buffer, info->m_eventDesc, info->m_length);
	else
		BdByteBufferWriteString(buffer, reinterpret_cast<const char *>(info->m_eventDesc), info->m_length);
}
#endif
