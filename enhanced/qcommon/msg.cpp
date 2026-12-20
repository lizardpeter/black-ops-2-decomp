// qcommon/msg.cpp, enhanced: MSG_ReadBitsCompress refuses a size below 1 and caps what it writes.
//
// P0061 (B0143): the compressed-message reader takes (from, size, to) where size is what the caller has left
// (CL_ParseServerMessage 1401BAF00 checks it is at most 0x10000, SV_ExecuteClientMessage 1403D0110 does not).
// The original reads the mode byte even at size 0 or below and uses size - 1: in copy mode that hands memcpy
// (size_t)-1 or more bytes, a host crashing its clients or a client its host. In Huffman mode it also writes one
// byte per decoded symbol with no 0x10000-byte output cap, so a large enough compressed block overruns the
// caller's 0x10000-byte buffer. Here a size below 1 returns -1 without reading or writing anything, copy and
// Huffman input is capped at 0x10000 bytes (as zlib's output already is), and Huffman stops with -1 before the
// output would pass 0x10000. Every input that already fit behaves exactly as the original.
#ifdef T6_STORE
#include <string.h>

#include "qcommon/qcommon.h"

int MSG_ReadBitsCompress(const unsigned char *from, int size, unsigned char *to)
{
	if (size < 1)
		return -1;
	const unsigned char mode = from[0];
	const int n = size - 1;
	if (mode == 0)
	{
		if (n > MSG_DECOMPRESSED_MAX)
			return -1;
		memcpy(to, from + 1, (size_t)(long long)n);
		return n;
	}
	if (mode == 1)
	{
		if (n > MSG_DECOMPRESSED_MAX)
			return -1;
		const int bits = n * 8;
		int bit = 0;
		unsigned char mask = 1;
		unsigned char *out = to;
		if (bits > 0)
		{
			do
			{
				if (out - to >= MSG_DECOMPRESSED_MAX)
					return -1;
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
