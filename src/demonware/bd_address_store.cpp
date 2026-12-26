// bdInetAddr copies the complete platform storage, but equality and the
// wire representation use only its IPv4 word. bdAddr appends the port.
#ifdef T6_STORE
#include "demonware/bd_net_start.h"
#include "demonware/bd_byte_buffer_store.h"
#include <string.h>

extern "C" bool BdBytePackerRemoveBuffer(const unsigned char *, unsigned, unsigned, unsigned *, void *, unsigned);

namespace
{
struct CommonAddr
{
	BdReferencable reference;
	BdNetArray<BdNetAddress> m_localAddrs;
	BdNetAddress m_publicAddr;
	unsigned m_natType;
	unsigned m_hash;
	bool m_isLoopback;
};
static_assert(sizeof(BdSocketAddress) == 0x84);
static_assert(sizeof(BdNetAddress) == 0x88);
static_assert(__builtin_offsetof(CommonAddr, m_publicAddr) == 0x20);
static_assert(__builtin_offsetof(CommonAddr, m_hash) == 0xac);
static_assert(__builtin_offsetof(CommonAddr, m_isLoopback) == 0xb0);
}

extern "C" unsigned BdCommonAddrGetHash(const CommonAddr *self)
{
	return self->m_hash;
}

extern "C" const BdNetAddress *BdCommonAddrGetLocalAddrByIndex(const CommonAddr *self, unsigned index)
{
	return &self->m_localAddrs.data[index];
}

extern "C" const BdNetAddress *BdCommonAddrGetPublicAddr(const CommonAddr *self)
{
	return &self->m_publicAddr;
}

extern "C" bool BdCommonAddrIsLoopback(const CommonAddr *self)
{
	return self->m_isLoopback;
}

extern "C" BdSocketAddress *BdInitPlatformAddress(BdSocketAddress *address)
{
	const unsigned initial = 0xff00ff00;
	memcpy(address->address, &initial, sizeof(initial));
	address->family = 2;
	return address;
}

extern "C" BdSocketAddress *BdConstructInetAddr(BdSocketAddress *self)
{
	BdInitPlatformAddress(self);
	return self;
}

extern "C" BdSocketAddress *BdConstructInetAddrFromWord(BdSocketAddress *self, unsigned word)
{
	BdInitPlatformAddress(self);
	memcpy(self->address, &word, sizeof(word));
	return self;
}

extern "C" BdSocketAddress *BdInetAddrAny(BdSocketAddress *result)
{
	BdInitPlatformAddress(result);
	memset(result->address, 0, 4);
	return result;
}

extern "C" BdSocketAddress *BdCopyInetAddr(BdSocketAddress *self, const BdSocketAddress *source)
{
	BdInitPlatformAddress(self);
	*self = *source;
	return self;
}

extern "C" BdSocketAddress *BdConstructInetAddrFromInAddr(BdSocketAddress *self, const BdSocketAddress *address)
{
	*self = *address;
	return self;
}

extern "C" BdSocketAddress *BdInetAddrGetInAddr(const BdSocketAddress *self, BdSocketAddress *out)
{
	*out = *self;
	return out;
}

extern "C" void BdInetAddrSet(BdSocketAddress *self, const BdSocketAddress *address)
{
	*self = *address;
}

extern "C" void BdInetAddrSetInAddr(BdSocketAddress *self, const BdSocketAddress *address)
{
	*self = *address;
}

extern "C" bool BdInetAddrEquals(const BdSocketAddress *self, const BdSocketAddress *other)
{
	unsigned lhs, rhs;
	memcpy(&lhs, self->address, sizeof(lhs));
	memcpy(&rhs, other->address, sizeof(rhs));
	return lhs == rhs;
}

extern "C" bool BdInetAddrSerialize(const BdSocketAddress *self, unsigned char *data, unsigned size,
                                    unsigned offset, unsigned *next)
{
	return BdBytePackerAppendBuffer(data, size, offset, next, self->address, 4);
}

extern "C" bool BdInetAddrDeserialize(BdSocketAddress *self, const unsigned char *data, unsigned size,
                                      unsigned offset, unsigned *next)
{
	return BdBytePackerRemoveBuffer(data, size, offset, next, self->address, 4);
}

extern "C" BdNetAddress *BdCopyAddr(BdNetAddress *self, const BdNetAddress *other)
{
	BdCopyInetAddr(&self->socketAddress, &other->socketAddress);
	self->port = other->port;
	return self;
}

extern "C" BdNetAddress *BdConstructAddrWithPort(BdNetAddress *self, const BdSocketAddress *address, unsigned short port)
{
	BdCopyInetAddr(&self->socketAddress, address);
	self->port = port;
	return self;
}

extern "C" bool BdAddrEquals(const BdNetAddress *self, const BdNetAddress *other)
{
	return self->port == other->port && BdInetAddrEquals(&self->socketAddress, &other->socketAddress);
}

extern "C" unsigned short BdAddrGetPort(const BdNetAddress *self)
{
	return self->port;
}

extern "C" void BdAddrSetPort(BdNetAddress *self, unsigned short port)
{
	self->port = port;
}

extern "C" void BdAddrSet(BdNetAddress *self, const BdSocketAddress *address, unsigned short port)
{
	BdInetAddrSet(&self->socketAddress, address);
	self->port = port;
}

extern "C" bool BdAddrSerialize(const BdNetAddress *self, unsigned char *data, unsigned size,
                                unsigned offset, unsigned *next)
{
	*next = offset;
	if (BdInetAddrSerialize(&self->socketAddress, data, size, offset, next))
	{
		unsigned short port = self->port;
		if (BdBytePackerAppendBuffer(data, size, *next, next, &port, sizeof(port)))
			return true;
	}
	*next = offset;
	return false;
}

extern "C" bool BdAddrDeserialize(BdNetAddress *self, const unsigned char *data, unsigned size,
                                  unsigned offset, unsigned *next)
{
	*next = offset;
	unsigned short port;
	if (BdInetAddrDeserialize(&self->socketAddress, data, size, offset, next) &&
	    BdBytePackerRemoveBuffer(data, size, *next, next, &port, sizeof(port)))
	{
		self->port = port;
		return true;
	}
	*next = offset;
	return false;
}

#include <windows.h>
extern "C" __declspec(dllimport) int WINAPI inet_pton(int, const char *, void *);
extern "C" __declspec(dllimport) const char *WINAPI inet_ntop(int, const void *, char *, __SIZE_TYPE__);
extern "C" int BdFormatAuthRequest(char *, __SIZE_TYPE__, const char *, ...);

extern "C" void BdPlatformSetAddressText(BdSocketAddress *self, const char *text)
{
	// B1411. Invalid text leaves the previous address bytes in place.
	inet_pton(2, text, self->address);
	self->family = 2;
}

extern "C" BdSocketAddress *BdConstructPlatformAddressText(BdSocketAddress *self, const char *text)
{
	BdPlatformSetAddressText(self, text);
	return self;
}

extern "C" void BdInetAddrSetText(BdSocketAddress *self, const char *text)
{
	BdPlatformSetAddressText(self, text);
}

extern "C" __SIZE_TYPE__ BdPlatformAddressToString(const BdSocketAddress *self, char *out, __SIZE_TYPE__ size)
{
	return inet_ntop(2, self->address, out, size) ? strlen(out) : 0;
}

extern "C" bool BdInetAddrIsValid(const BdSocketAddress *);

extern "C" __SIZE_TYPE__ BdInetAddrToString(const BdSocketAddress *self, char *out, __SIZE_TYPE__ size)
{
	return BdInetAddrIsValid(self) ? BdPlatformAddressToString(self, out, size) : 0;
}

extern "C" __SIZE_TYPE__ BdAddrToString(const BdNetAddress *self, char *out, __SIZE_TYPE__ size)
{
	const auto used = BdInetAddrToString(&self->socketAddress, out, size);
	const int suffix = BdFormatAuthRequest(out + used, used > size ? 0 : size - used, ":%u",
	                                       static_cast<unsigned>(self->port));
	return used + suffix;
}
#endif
