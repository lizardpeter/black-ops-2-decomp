#ifdef T6_STORE
#include "demonware/bd_byte_buffer_store.h"

// The service is untyped. The task goes through the typed byte writer,
// even if the service write failed (B0931).
extern "C" void BdInitializeTaskBuffer(BdReferencable **buffer, unsigned char service, unsigned char task)
{
	BdByteBufferWrite(*buffer, &service, 1);
	BdByteBufferWriteUByte8(*buffer, task);
}

// Bind the caller's contiguous output array. The result count is set on reply.
extern "C" void BdSetRemoteTaskResult(void *task, void *values, unsigned count)
{
	auto *remote = static_cast<RemoteTask *>(task);
	remote->result = static_cast<TaskResult *>(values);
	remote->maxNumResults = count;
}
#endif
