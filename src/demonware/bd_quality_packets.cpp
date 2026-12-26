// bdSocket/bdQoS/bdPacket. A short buffer rewinds the cursor, but fields
// already read or written before the first failure keep their new values.
#ifdef T6_STORE
#include "demonware/bd_byte_buffer_store.h"
#include <string.h>

extern "C" unsigned long long BdClockMicroseconds();
extern "C" float BdElapsedSeconds(unsigned long long, unsigned long long);
extern "C" void *BdAllocate(__SIZE_TYPE__);
extern "C" void BdFree(void *);
extern "C" unsigned BdQoSReplyHeaderSize;
extern "C" bool BdBytePackerRemoveBuffer(const unsigned char *, unsigned, unsigned, unsigned *, void *, unsigned);

namespace
{
using Tick = unsigned long long;

struct Request
{
	unsigned char m_type;
	Tick m_timestamp;
	unsigned m_id, m_secid;
};

struct Reply
{
	unsigned char m_type;
	unsigned m_id;
	Tick m_timestamp;
	unsigned char m_enabledMode;
	unsigned char *m_data;
	unsigned m_dataSize, m_serializedSize;
};

static_assert(sizeof(Request) == 0x18 && sizeof(Reply) == 0x28);
constexpr auto source =
	R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdSocket\bdQoS\bdPacket\bdQoSReplyPacket.cpp)";

struct Reader
{
	const unsigned char *data;
	unsigned size;
	unsigned *next;

	template<typename T> bool read(T &field)
	{
		T value;
		if (!BdBytePackerRemoveBuffer(data, size, *next, next, &value, sizeof(value)))
			return false;
		field = value;
		return true;
	}
};

struct Writer
{
	unsigned char *data;
	unsigned size;
	unsigned *next;

	template<typename T> bool write(T value)
	{
		return BdBytePackerAppendBuffer(data, size, *next, next, &value, sizeof(value));
	}
};
}

extern "C" Request *BdQoSConstructRequest(Request *self)
{
	self->m_type = 0;
	self->m_timestamp = 0;
	self->m_id = self->m_secid = 0;
	return self;
}

extern "C" Request *BdQoSConstructTimedRequest(Request *self, unsigned secid, unsigned id)
{
	self->m_type = 40;
	self->m_id = id;
	self->m_secid = secid;
	self->m_timestamp = BdClockMicroseconds();
	return self;
}

extern "C" unsigned BdQoSRequestGetSecId(const Request *self)
{
	return self->m_secid;
}

extern "C" Tick BdQoSRequestGetTimestamp(const Request *self)
{
	return self->m_timestamp;
}

extern "C" bool BdQoSRequestSerialize(const Request *self, unsigned char *data, unsigned size, unsigned offset, unsigned *next)
{
	*next = offset;
	Writer w{data, size, next};
	if (w.write(self->m_type) && w.write(self->m_timestamp) && w.write(self->m_id) && w.write(self->m_secid))
		return true;
	*next = offset;
	return false;
}

extern "C" bool BdQoSRequestDeserialize(Request *self, const unsigned char *data, unsigned size, unsigned offset, unsigned *next)
{
	*next = offset;
	Reader r{data, size, next};
	if (r.read(self->m_type) && r.read(self->m_timestamp) && r.read(self->m_id) && r.read(self->m_secid))
		return true;
	*next = offset;
	return false;
}

extern "C" Reply *BdQoSConstructReply(Reply *self)
{
	self->m_type = 41;
	self->m_id = 0;
	self->m_timestamp = 0;
	self->m_data = nullptr;
	self->m_dataSize = self->m_serializedSize = 0;
	self->m_enabledMode = 1;
	return self;
}

extern "C" void BdQoSDestroyReply(Reply *self)
{
	if (self->m_data)
	{
		BdFree(self->m_data);
		self->m_data = nullptr;
		self->m_dataSize = 0;
	}
}

extern "C" unsigned char *BdQoSReplyGetData(const Reply *self)
{
	return self->m_data;
}

extern "C" float BdQoSReplyGetElapsedTime(const Reply *self)
{
	return BdElapsedSeconds(self->m_timestamp, BdClockMicroseconds());
}

extern "C" bool BdQoSReplyGetEnabled(const Reply *self)
{
	return self->m_enabledMode != 0;
}

extern "C" unsigned BdQoSReplyGetId(const Reply *self)
{
	return self->m_id;
}

extern "C" void BdQoSReplySetId(Reply *self, unsigned id)
{
	self->m_id = id;
}

extern "C" void BdQoSReplySetEnabled(Reply *self, bool enabled)
{
	self->m_enabledMode = enabled;
	self->m_serializedSize = 0;
}

extern "C" bool BdQoSReplySerialize(const Reply *self, unsigned char *data, unsigned size, unsigned offset, unsigned *next)
{
	*next = offset;
	Writer w{data, size, next};
	if (w.write(self->m_type) && w.write(self->m_id) && w.write(self->m_timestamp) &&
	    w.write(self->m_enabledMode) && w.write(self->m_dataSize) &&
	    (!self->m_dataSize || BdBytePackerAppendBuffer(data, size, *next, next, self->m_data, self->m_dataSize)))
		return true;
	*next = offset;
	return false;
}

extern "C" unsigned BdQoSReplyGetSerializedSize(Reply *self)
{
	BdQoSReplySerialize(self, nullptr, 65535, 0, &self->m_serializedSize);
	return self->m_serializedSize;
}

extern "C" bool BdQoSReplySetData(Reply *self, const void *data, unsigned size)
{
	if (!BdQoSReplyHeaderSize)
	{
		const unsigned saved = self->m_dataSize;
		self->m_dataSize = 0;
		BdQoSReplySerialize(self, nullptr, 65535, 0, &BdQoSReplyHeaderSize);
		self->m_dataSize = saved;
	}
	if (size > 1288 - BdQoSReplyHeaderSize)
	{
		BdPlatformLog(1, "warn/", "bdSocket/qos", source, "bdQoSReplyPacket::setData", 79,
		              "Attempted to set more data then available.");
		return false;
	}
	if (self->m_data)
	{
		BdFree(self->m_data);
		self->m_data = nullptr;
		self->m_dataSize = self->m_serializedSize = 0;
	}
	if (size)
	{
		self->m_data = static_cast<unsigned char *>(BdAllocate(size));
		if (!self->m_data)
		{
			BdPlatformLog(1, "warn/", "bdSocket/qos", source, "bdQoSReplyPacket::setData", 67,
			              "Failed to allocate data buffer.");
			return false;
		}
		self->m_dataSize = size;
		memcpy(self->m_data, data, size);
	}
	return true;
}

extern "C" bool BdQoSReplyDeserialize(Reply *self, const unsigned char *data, unsigned size, unsigned offset, unsigned *next)
{
	*next = offset;
	Reader r{data, size, next};
	const bool ok = r.read(self->m_type) && r.read(self->m_id) && r.read(self->m_timestamp) &&
	                r.read(self->m_enabledMode) && r.read(self->m_dataSize);
	if (size - *next != self->m_dataSize)
		BdPlatformLog(1, "warn/", "bdSocket/qos", source, "bdQoSReplyPacket::deserialize", 166,
		              "Received a packet with invalid dataSize!");
	else if (ok)
	{
		if (self->m_data)
		{
			BdFree(self->m_data);
			self->m_data = nullptr;
		}
		if (!self->m_dataSize)
			return true;
		self->m_data = static_cast<unsigned char *>(BdAllocate(self->m_dataSize));
		if (!self->m_data)
			BdPlatformLog(1, "warn/", "bdSocket/qos", source, "bdQoSReplyPacket::deserialize", 181,
			              "Failed to allocate data buffer.");
		else if (BdBytePackerRemoveBuffer(data, size, *next, next, self->m_data, self->m_dataSize))
			return true;
	}
	*next = offset;
	return false;
}
#endif
