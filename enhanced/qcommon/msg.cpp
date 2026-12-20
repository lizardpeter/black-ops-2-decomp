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
//
// P0076 (B0160): MSG_ReadDeltaEntity, the client's reader for each entity in a host snapshot, takes a baseline row
// index, a run of changed-field indices and possibly an eType byte from the message and uses them unchecked: the
// changed-field index picks a bit in a 128-bit stack set, so a host could flip bits in the client's stack, and the
// row index reads past the row table. Here any of these out of range, or the message running out in the middle of
// an entity (where the original would loop for ever, MSG_ReadBit answering -1), marks the message overflowed and
// returns 0 without reading any field, the way CL_ParseSnapshot already throws away an overflowed snapshot. A
// well-formed entity is read exactly as the original reads it.
//
// P0077 (B0161): MSG_ReadDeltaFields, the reader behind every match, client, actor and player state in a host
// snapshot, takes the last changed field's index and a skip count per changed field from the message. It accepts a
// last index equal to the field count (one past the array) and never checks that the skips land on it, so a skip past
// it, or a message that runs out (every skip then reads as 1), walks MSG_ReadDeltaField through the memory after the
// field array, writing into the state wherever those bytes point. Here a last index at or above the field count, or
// a skip past it, marks the message overflowed and stops. A well-formed state is read exactly as the original reads it.
#ifdef T6_STORE
#include <string.h>

#include "qcommon/qcommon.h"
#include "demo/demo.h"
#include "game_mp/g_local_mp.h"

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

// 1403B0B20 (P0076): the faithful reader (src/qcommon/msg.cpp) with every message-controlled index bounded.
static int MSG_ReadDeltaEntityCorrupt(msg_t *msg)
{
	msg->overflowed = 1;
	return 0;
}

// A Rice-Golomb value as MSG_ReadDeltaEntity inlines it: a unary quotient, then lowBits bits. The quotient may not
// exceed maxQuotient; -1 is returned when it does or when the message runs out.
static int MSG_ReadRiceGolombBounded(msg_t *msg, unsigned int lowBits, unsigned int maxQuotient)
{
	unsigned int quotient = 0;
	for (;;)
	{
		const int bit = MSG_ReadBit(msg);
		if (bit < 0)
			return -1;
		if (!bit)
			break;
		if (++quotient > maxQuotient)
			return -1;
	}
	const int low = MSG_ReadBits(msg, (int)lowBits);
	if (low < 0)
		return -1;
	return (int)((quotient << lowBits) | (unsigned int)low);
}

int MSG_ReadDeltaEntity(msg_t *msg, int time, const void *from, void *to, int number)
{
	const entityState_s *fromState = (const entityState_s *)from;
	entityState_s *toState = (entityState_s *)to;
	const int removed = MSG_ReadBit(msg);
	if (removed < 0)
		return MSG_ReadDeltaEntityCorrupt(msg);
	if (removed == 1)
		return 1;
	const int hasDelta = MSG_ReadBit(msg);
	if (hasDelta < 0)
		return MSG_ReadDeltaEntityCorrupt(msg);
	if (!hasDelta)
	{
		memcpy(to, from, sizeof(entityState_s));
		return 0;
	}
	const int unlinked = MSG_ReadBit(msg);
	const int hasType = MSG_ReadBit(msg);
	if (unlinked < 0 || hasType < 0)
		return MSG_ReadDeltaEntityCorrupt(msg);
	const bool justUnlinked = unlinked != 0;
	if (hasType)
	{
		const int eType = MSG_ReadByte(msg);
		if (eType < 0)
			return MSG_ReadDeltaEntityCorrupt(msg);
		toState->eType = (short)eType;
	}
	else
	{
		toState->eType = fromState->eType;
	}
	if (toState->eType < 0)
		return MSG_ReadDeltaEntityCorrupt(msg);
	const NetFieldList *stateFieldList =
		MSG_GetStateFieldListForEntityType(toState->eType, demo.state == DEMO_STATE_PLAYING);
	const NetField *stateFields = stateFieldList->array;
	toState->number = number;

	unsigned int bitFieldsChanged[4];
	const unsigned int maxFields = sizeof(bitFieldsChanged) * 8;
	const BitField &bitFields = stateFieldList->bitFields;
	const unsigned int rowSize = bitFields.rowSize;
	if (bitFields.count == 0 || bitFields.mbits >= 32 || rowSize > sizeof(bitFieldsChanged) / 4)
		return MSG_ReadDeltaEntityCorrupt(msg);
	const int bitFieldIndex = MSG_ReadRiceGolombBounded(msg, bitFields.mbits, (bitFields.count - 1) >> bitFields.mbits);
	if (bitFieldIndex < 0 || (unsigned int)bitFieldIndex >= bitFields.count)
		return MSG_ReadDeltaEntityCorrupt(msg);
	memcpy(bitFieldsChanged, bitFields.array + rowSize * (unsigned int)bitFieldIndex, (size_t)rowSize * 4);

	const unsigned int fieldCount = stateFieldList->count < maxFields ? stateFieldList->count : maxFields;
	unsigned int fieldNum = 0;
	int more = MSG_ReadBit(msg);
	while (more)
	{
		if (more < 0 || fieldNum >= fieldCount)
			return MSG_ReadDeltaEntityCorrupt(msg);
		const int distance = MSG_ReadRiceGolombBounded(msg, 3, (fieldCount - fieldNum) >> 3);
		if (distance < 0 || (unsigned int)distance >= fieldCount - fieldNum)
			return MSG_ReadDeltaEntityCorrupt(msg);
		const unsigned int bit = fieldNum + (unsigned int)distance;
		bitFieldsChanged[bit >> 5] ^= 1u << (bit & 31);
		fieldNum = bit + 1;
		more = MSG_ReadBit(msg);
	}
	bitFieldsChanged[0] &= ~1u;

	msg_t msgData = *msg;
	for (unsigned int i = 1; i < stateFieldList->count; ++i)
	{
		const NetField *field = &stateFields[i];
		// a list longer than the set (none in the game: 0x4E entity fields at most) keeps its later fields
		if (i < maxFields && (bitFieldsChanged[i >> 5] & (1u << (i & 31))))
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

// 1403AE030 (P0077): the faithful reader (src/qcommon/msg.cpp) with lastChanged and every skip bounded.
void MSG_ReadDeltaFields(msg_t *msg, int time, const void *from, void *to, int numFields, const NetField *stateFields,
                         int skippedFieldBits)
{
	if (!MSG_ReadBit(msg))
	{
		for (int i = 0; i < numFields; ++i)
			MSG_CopyFieldOver(stateFields, from, to, i);
		return;
	}
	MSG_ReadBit(msg);
	const int lastChanged = MSG_ReadBits(msg, numFields ? 32 - __builtin_clz((unsigned int)numFields) : 0);
	// -1 is only a read past the end (or a 32-bit count): never a field
	if (lastChanged < 0 || lastChanged >= numFields)
	{
		msg->overflowed = 1;
		return;
	}
	int fieldNum = -1;
	while (fieldNum != lastChanged)
	{
		const int skip = MSG_ReadNumFieldsSkipped(msg, skippedFieldBits);
		if (skip < 1 || skip > lastChanged - fieldNum)
		{
			msg->overflowed = 1;
			return;
		}
		const int nextChanged = fieldNum + skip;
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
