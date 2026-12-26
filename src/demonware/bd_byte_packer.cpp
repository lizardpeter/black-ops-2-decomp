// bdCore/bdUtilities/bdBytePacker.cpp, Store builds.
#ifdef T6_STORE
#include "demonware/bd_byte_buffer_store.h"

extern "C" bool BdBytePackerRemoveBuffer(const unsigned char *, unsigned, unsigned, unsigned *, void *, unsigned);

// 009BD9D0  bdBytePacker::appendEncodedUInt16  (14080FB30)
extern "C" bool BdBytePackerAppendEncodedUInt16(unsigned char *data, unsigned size, unsigned offset,
                                               unsigned *next, unsigned short value)
{
	// B0569: the continuation marker occupies bit 15. The original accepts the whole 16-bit range.
	if (value > 0x7F)
	{
		const unsigned char first = 0x80 | (value >> 8);
		if (!BdBytePackerAppendBuffer(data, size, offset, next, &first, 1))
			return false;
		offset = *next;
	}
	const unsigned char last = static_cast<unsigned char>(value);
	return BdBytePackerAppendBuffer(data, size, offset, next, &last, 1);
}

// 009BDA60  bdBytePacker::removeEncodedUInt16  (14080FD70)
extern "C" bool BdBytePackerRemoveEncodedUInt16(const unsigned char *data, unsigned size, unsigned offset,
                                               unsigned *next, unsigned short *value)
{
	// B0570: decoding requires real input. With a null source the inlined reader leaves its byte untouched.
	unsigned char first;
	if (!BdBytePackerRemoveBuffer(data, size, offset, next, &first, 1))
	{
		*value = 0;
		return false;
	}
	if (first < 0x80)
	{
		*value = first;
		return true;
	}
	unsigned char last;
	const bool ok = BdBytePackerRemoveBuffer(data, size, *next, next, &last, 1);
	*value = ((first & 0x7F) << 8) | (ok ? last : 0);
	return ok;
}

// 009BD960  bdBytePacker::rewindBytes  (14080FEB0)
extern "C" bool BdBytePackerRewindBytes(const unsigned char *data, unsigned, unsigned offset, unsigned *next,
                                        unsigned count)
{
	*next = offset - count;
	return data && offset >= count;
}

// 009BD940  bdBytePacker::skipBytes  (14080FED0)
extern "C" bool BdBytePackerSkipBytes(const unsigned char *data, unsigned size, unsigned offset, unsigned *next,
                                      unsigned count)
{
	*next = offset + count;  // B0571: the end check sees only the wrapped sum
	return data && *next <= size;
}
#endif
