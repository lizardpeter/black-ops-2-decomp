// ddl/ddl_buffer.cpp: the DDL stats buffer's bit I/O. Only DDL_Buffer_WriteBits is reconstructed here — the leaf the
// Store inlines into LiveStats_SetStatChangedInternal's field loop (Store 1405203B0) through DDL_SetRawBytes.
#define T6_ASSERT_FILE "c:\\t6\\code\\src\\ddl\\ddl_buffer.cpp"
#define T6_SOURCE "ddl/ddl_buffer.cpp"

#include "ddl/ddl.h"
#include "t6_assert.h"

// 00859E90  ddl/ddl_buffer.cpp:149  (Store 1405203B0, inlined into LiveStats_SetStatChangedInternal and others)
// Writes `size` low bits of `value` (LSB first) into `buffer` at bit `offset`, measured from a fixed 0x180-bit
// (48-byte) header. offset+0x180 is split into a byte index and a bit-in-byte; each bit is set or cleared in place.
void DDL_Buffer_WriteBits(unsigned char *buffer, int offset, int size, unsigned int value)
{
	assert_at(0x98, (offset >= 0) && (size > 0) && (size <= 32));

	const int bitPos = offset + 0x180;
	unsigned bitInByte = (unsigned)bitPos & 0x80000007;
	if ((int)bitInByte < 0)
		bitInByte = (bitInByte - 1 | 0xfffffff8) + 1;  // the low 3 bits of a negative bitPos, as the original forms them

	unsigned mask = 1;
	if (size > 0)
	{
		unsigned char *p = buffer + ((bitPos + ((bitPos >> 31) & 7)) >> 3);
		do
		{
			const unsigned char bit = (unsigned char)(1 << (bitInByte & 0x1f));
			if ((value & mask) == 0)
				*p &= (unsigned char)~bit;
			else
				*p |= bit;
			if (++bitInByte == 8)
			{
				bitInByte = 0;
				++p;
			}
			mask = mask << 1 | (unsigned)((int)mask < 0);  // rol: harmless for size <= 32 starting from 1
		} while (--size != 0);
	}
}
