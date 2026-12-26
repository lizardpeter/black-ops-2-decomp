// bdLobby/bdEventLog/bdEventLog.cpp, Store builds
#define T6_SOURCE "demonware/bd_event_log.cpp"
#ifdef T6_STORE
#include "demonware/bd_event_log_store.h"

extern "C" void *BdAllocate(__SIZE_TYPE__);
extern "C" BdReferencable *BdConstructTaskByteBuffer(void *, unsigned, bool);
extern "C" void BdInitializeTaskBuffer(BdReferencable **, unsigned char, unsigned char);
extern "C" bool BdByteBufferWriteUInt32(BdReferencable *, unsigned);
extern "C" bool BdByteBufferWrite(BdReferencable *, const void *, unsigned);
extern "C" int BdStartRemoteTask(void *, void **, BdReferencable **);
extern "C" void BdSetRemoteTaskResult(void *, void *, unsigned);

namespace
{
bool writeEvents(BdReferencable *buffer, const bdEventInfo *events, unsigned count)
{
	const bool written = BdByteBufferWriteUInt32(buffer, count);
	for (unsigned i = 0; i < count; ++i)
	{
		const bdEventInfo &event = events[i];
		static_cast<const bdEventInfo::Methods *>(event.base.vtable)->serialize(&event, buffer);
	}
	return written;
}
}  // namespace

// 009C3880 bdEventLog::recordEventsMixed  (1407EFBC0, 1407ED700)
extern "C" RemoteTaskRef *BdRecordEventsMixed(bdEventLog *log, RemoteTaskRef *result, const bdEventInfo *events,
                                               unsigned count, void *ids)
{
	void *storage = BdAllocate(0x50);
	BdReferencable *buffer = storage ? BdConstructTaskByteBuffer(storage, 0, true) : nullptr;
	if (buffer)
		++buffer->count;

	// The first pass counts bytes, adding 64 for the envelope. B0560: no null check before use.
	writeEvents(buffer, events, count);
	BdByteBufferWrite(buffer, nullptr, 64);
	reinterpret_cast<void (*)(BdReferencable *)>(buffer->vtable[1])(buffer);  // allocateBuffer
	BdInitializeTaskBuffer(&buffer, 0x43, 5);
	const bool written = writeEvents(buffer, events, count);

	constexpr char source[] = R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdLobby\bdEventLog\bdEventLog.cpp)";
	constexpr char method[] = "bdEventLog::recordEventsMixed";
	result->m_ptr = nullptr;
	if (!written)
		BdPlatformLog(1, "warn/", "record event", source, method, 241, "Failed to write param(s) into buffer");
	else
	{
		const int error = BdStartRemoteTask(log->m_remoteTaskManager, reinterpret_cast<void **>(&result->m_ptr), &buffer);
		if (error)
			BdPlatformLog(1, "warn/", "record event", source, method, 236, "Failed to start task: Error %i", error);
	}
	if (ids)  // B0561: even a failed serialization or task start reaches setTaskResult.
		BdSetRemoteTaskResult(result->m_ptr, ids, count);
	if (buffer)
		buffer->release();
	return result;
}
#endif
