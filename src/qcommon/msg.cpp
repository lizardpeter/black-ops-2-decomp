// qcommon/msg.cpp (CoDMPServer_PC: msg.obj)
//
// Reading and writing network messages.
#define T6_SOURCE "qcommon/msg.cpp"

#include <string.h>

#include "qcommon/qcommon.h"
#include "demo/demo.h"
#include "game_mp/g_local_mp.h"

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

#ifdef T6_STORE
// 1403B0B20  qcommon/msg.cpp:2332 (MSG_ReadDeltaEntityStruct, qcommon/msg_mp.cpp:1260 on the server, inlined; the
// Store has no clientNum and no shownet or dump prints). Reads one entity's delta against from into to: 1 means the
// entity was removed. The changed fields start from a baseline row picked by a Rice-Golomb index, and each further
// change toggles one bit at a Rice-Golomb distance from the last. Nothing bounds the baseline index against
// bitFields.count or the toggled bit against the 128-bit set on the stack (the server only asserts the first), the
// unary counts never end once the message has run out (MSG_ReadBit keeps answering -1), and an eType byte read past
// the end is -1, below the field-list table (records/bugs.tsv B0160). The enhanced build rejects all of these.
int MSG_ReadDeltaEntity(msg_t *msg, int time, const void *from, void *to, int number)
{
	const entityState_s *fromState = (const entityState_s *)from;
	entityState_s *toState = (entityState_s *)to;
	if (MSG_ReadBit(msg) == 1)
		return 1;
	if (!MSG_ReadBit(msg))
	{
		memcpy(to, from, sizeof(entityState_s));
		return 0;
	}
	const bool justUnlinked = MSG_ReadBit(msg) != 0;
	if (MSG_ReadBit(msg))
		toState->eType = (short)MSG_ReadByte(msg);  // inlined
	else
		toState->eType = fromState->eType;
	const NetFieldList *stateFieldList =
		MSG_GetStateFieldListForEntityType(toState->eType, demo.state == DEMO_STATE_PLAYING);  // Demo_IsPlaying
	const NetField *stateFields = stateFieldList->array;
	toState->number = number;

	// MSG_ReadRiceGolomb(msg, bitFields.mbits), inlined
	const unsigned int mbits = stateFieldList->bitFields.mbits;
	int quotient = 0;
	while (MSG_ReadBit(msg))
		++quotient;
	const unsigned int bitFieldIndex = (unsigned int)(quotient << mbits) | (unsigned int)MSG_ReadBits(msg, (int)mbits);
	unsigned int bitFieldsChanged[4];
	const unsigned int rowSize = stateFieldList->bitFields.rowSize;
	memcpy(bitFieldsChanged, stateFieldList->bitFields.array + rowSize * bitFieldIndex, (size_t)rowSize * 4);

	int fieldNum = 0;
	if (MSG_ReadBit(msg))
	{
		do
		{
			int q = 0;  // MSG_ReadRiceGolomb(msg, 3), inlined
			while (MSG_ReadBit(msg))
				++q;
			const int bit = ((q << 3) | MSG_ReadBits(msg, 3)) + fieldNum;
			bitFieldsChanged[bit >> 5] ^= 1u << (bit & 31);
			fieldNum = bit + 1;
		} while (MSG_ReadBit(msg));
	}
	bitFieldsChanged[0] &= ~1u;  // field 0 (eType) was read above

	msg_t msgData = *msg;
	for (unsigned int i = 1; i < stateFieldList->count; ++i)
	{
		const NetField *field = &stateFields[i];
		if (bitFieldsChanged[i >> 5] & (1u << (i & 31)))
		{
			const bool noXor = justUnlinked && (unsigned int)(field->bits + 0x42) <= 5;
			MSG_ReadDeltaField(&msgData, time, from, to, field, 0, noXor);
		}
		else
		{
			MSG_CopyFieldOver(stateFields, from, to, (int)i);
		}
	}
	*msg = msgData;
	return 0;
}

// 1403AE030  qcommon/msg.cpp:2012 (the Store's seven-argument form: no isEntity, clientNum or bCopyToAllClients; it
// inlines MSG_ReadLastChangedField). Reads the delta of a match, client, actor or player state: the index of the
// last changed field, then each changed field as a skip count from the one before; unchanged fields are copied from
// from, and fields whose changeHints is 2 are read again after the changed ones. The last-changed index is checked
// only against numFields itself (so field numFields, one past the array, can be read), and nothing checks that the
// skips land on it (the server's maxVal bound and its nextChanged <= lastChanged check were asserts): a skip past it
// walks on through the fields after the array, and once the message runs out every skip is 1, so the loop reads past
// the array until it wraps (records/bugs.tsv B0161). The enhanced build rejects both.
void MSG_ReadDeltaFields(msg_t *msg, int time, const void *from, void *to, int numFields, const NetField *stateFields,
                         int skippedFieldBits)
{
	if (!MSG_ReadBit(msg))
	{
		for (int i = 0; i < numFields; ++i)
			MSG_CopyFieldOver(stateFields, from, to, i);
		return;
	}
	MSG_ReadBit(msg);  // read and ignored (bCopyToAllClients' bit on the server)
	// MSG_ReadLastChangedField, inlined: as many bits as numFields needs
	const int lastChanged = MSG_ReadBits(msg, numFields ? 32 - __builtin_clz((unsigned int)numFields) : 0);
	if (lastChanged > numFields)
	{
		msg->overflowed = 1;  // the server also prints "Got lastChanged field of %i, but there are only %i fields"
		return;
	}
	int fieldNum = -1;
	while (fieldNum != lastChanged)
	{
		const int nextChanged = fieldNum + MSG_ReadNumFieldsSkipped(msg, skippedFieldBits);
		for (++fieldNum; fieldNum < nextChanged; ++fieldNum)
			MSG_CopyFieldOver(stateFields, from, to, fieldNum);
		MSG_ReadDeltaField(msg, time, from, to, &stateFields[nextChanged], 0, false);
		fieldNum = nextChanged;
	}
	for (int i = 0; i < lastChanged; ++i)
	{
		if (stateFields[i].changeHints == 2)
			MSG_ReadDeltaField(msg, time, from, to, &stateFields[i], 0, false);
	}
	for (int i = lastChanged + 1; i < numFields; ++i)
		MSG_CopyFieldOver(stateFields, from, to, i);
}
#endif
