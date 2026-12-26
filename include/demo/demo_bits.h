// Bit writes inlined into theater clip recording.
#pragma once

#include "qcommon/qcommon.h"

// MSG_WriteBits, MSG_WriteBit1 and MSG_WriteBit0 as the Store inlines them into the clip writes: whole bytes are
// started at cursize, bits fill each byte from its low end.
inline void MSG_WriteBitsInline(msg_t *msg, int value, int bits)
{
	if (msg->maxsize - msg->cursize < 4)
	{
		msg->overflowed = 1;
		return;
	}
	int bit = msg->bit;
	for (int i = 0; i < bits; ++i)
	{
		if ((bit & 7) == 0)
		{
			bit = msg->cursize * 8;
			msg->data[msg->cursize] = 0;
			++msg->cursize;
		}
		if (value & 1)
			msg->data[bit >> 3] |= (unsigned char)(1 << (bit & 7));
		++bit;
		value >>= 1;
	}
	msg->bit = bit;
}

inline void MSG_WriteBitInline(msg_t *msg, bool set)
{
	if (msg->cursize >= msg->maxsize)
	{
		msg->overflowed = 1;
		return;
	}
	int bit = msg->bit;
	if ((bit & 7) == 0)
	{
		bit = msg->cursize * 8;
		msg->data[msg->cursize] = 0;
		++msg->cursize;
	}
	if (set)
		msg->data[bit >> 3] |= (unsigned char)(1 << (bit & 7));
	msg->bit = bit + 1;
}
