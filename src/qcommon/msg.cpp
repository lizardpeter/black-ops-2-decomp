// qcommon/msg.cpp (CoDMPServer_PC: msg.obj)
//
// Reading and writing network messages.
#define T6_SOURCE "qcommon/msg.cpp"

#include <string.h>

#include "qcommon/qcommon.h"

// 006CAEA0  qcommon/msg.cpp:884 (inlined in the Store build, e.g. PartyHost_HandleJoinPartyRequest 1401E7820)
// A float sent as its 32-bit pattern. MSG_ReadLong answers -1 when the message runs out; that pattern (a NaN) is
// taken as an overrun whichever way it came, so it sets overflowed and gives -1.0.
float MSG_ReadFloat(msg_t *msg)
{
	union
	{
		float f;
		int l;
	} dat;
	dat.l = MSG_ReadLong(msg);
	if (dat.l == -1)
	{
		msg->overflowed = 1;
		return -1.0f;
	}
	return dat.f;
}

#ifdef T6_STORE
// 1403AC490  qcommon/msg.cpp:370 (the Store's three-argument form: both callers pass a 0x10000-byte output)
// Expands a compressed message: the first byte is the mode and the remaining size - 1 bytes are the data.
// Mode 0 copies them, mode 1 decodes Huffman bits through msgHuff_decompressorTree (inlined from
// Huff_offsetReceive), mode 2 inflates; any other mode returns 0. Nothing checks size: at 0 or below, size - 1
// is negative and mode 0 hands memcpy (size_t)-1 or more bytes, and mode 1's output is not capped to 0x10000
// either (records/bugs.tsv B0143). The enhanced build refuses both.
int MSG_ReadBitsCompress(const unsigned char *from, int size, unsigned char *to)
{
	const unsigned char mode = from[0];
	const int n = size - 1;
	if (mode == 0)
	{
		memcpy(to, from + 1, (size_t)(long long)n);
		return n;
	}
	if (mode == 1)
	{
		const int bits = n * 8;
		int bit = 0;
		unsigned char mask = 1;
		unsigned char *out = to;
		if (bits > 0)
		{
			do
			{
				const HuffNode *node = msgHuff_decompressorTree;
				unsigned char symbol = 0;
				int at = bit;
				unsigned char m = mask;
				while (node != nullptr)
				{
					if (node->symbol != 0x101)
					{
						symbol = (unsigned char)node->symbol;
						bit = at;
						mask = m;
						break;
					}
					node = (from[(at >> 3) + 1] & m) ? node->right : node->left;
					++at;
					m = (unsigned char)(m << 1 | m >> 7);
				}
				*out++ = symbol;
			} while (bit < bits);
		}
		return (int)(out - to);
	}
	if (mode == 2)
		return Com_DecompressWithZLib(from + 1, n, to, MSG_DECOMPRESSED_MAX);
	return 0;
}
#endif
