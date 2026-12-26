// bdCore buffer allocation and destruction in the Store builds.
#ifdef T6_STORE
#include "demonware/bd_byte_buffer_store.h"

extern "C" void *BdAllocate(__SIZE_TYPE__);
extern "C" void BdFree(void *);
extern "C" void *BdReferencableVtable[];
extern "C" void *BdByteBufferVtable[];

// 009BDB00  bdReferencable::~bdReferencable  (14080FF40)
extern "C" void BdDestroyReferencable(BdReferencable *reference)
{
	reference->vtable = BdReferencableVtable;
}

// 009BAF60  bdReferencable deleting destructor  (1407DA5D0)
extern "C" BdReferencable *BdDeleteReferencable(BdReferencable *reference, unsigned flags)
{
	BdDestroyReferencable(reference);
	if ((flags & 1) && !(flags & 4))  // placement delete at 1400AE040 does nothing
		BdFree(reference);
	return reference;
}

// 009BCA30  bdByteBuffer::~bdByteBuffer  (14080D230)
extern "C" void BdDestroyByteBuffer(ByteBuffer *buffer)
{
	buffer->reference.vtable = BdByteBufferVtable;
	if (buffer->data && buffer->allocatedData)
		BdFree(buffer->data);
	buffer->data = nullptr;
	buffer->cursor = nullptr;
	buffer->writePtr = nullptr;
	BdDestroyReferencable(&buffer->reference);
}

// 009BD090  bdByteBuffer deleting destructor  (1407EC5B0)
extern "C" ByteBuffer *BdDeleteByteBuffer(ByteBuffer *buffer, unsigned flags)
{
	BdDestroyByteBuffer(buffer);
	if ((flags & 1) && !(flags & 4))
		BdFree(buffer);
	return buffer;
}

// 009BCAB0  bdByteBuffer::allocateBuffer  (14080D280)
extern "C" void BdByteBufferAllocateBuffer(ByteBuffer *buffer)
{
	if (buffer->data)
	{
		BdPlatformLog(1, "warn/", "core/bytebuffer",
		              R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdCore\bdContainers\bdByteBuffer.cpp)",
		              "bdByteBuffer::allocateBuffer", 37, "Buffer already allocated.");
		return;
	}
	buffer->data = static_cast<unsigned char *>(BdAllocate(buffer->size));
	buffer->writePtr = buffer->data;
	buffer->cursor = buffer->data;
	buffer->allocatedData = true;  // B0568: set even if allocation failed
}

// 009BC880  bdByteBuffer::getDataSize  (14080D300)
extern "C" unsigned BdByteBufferGetDataSize(const ByteBuffer *buffer)
{
	return unsigned(reinterpret_cast<__UINTPTR_TYPE__>(buffer->writePtr)) -
	       unsigned(reinterpret_cast<__UINTPTR_TYPE__>(buffer->data));
}
#endif
