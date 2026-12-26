// Message initialization and bit writes inlined into theater playback and clip recording.
#pragma once

#include <string.h>

#include "qcommon/qcommon.h"
#include "universal/q_shared.h"

#ifdef T6_REPLAY
extern int msgInit;
#else
extern int msgInit __asm__("t6s@qcommon/msg.cpp@@msgInit");
#endif
extern "C" void MSG_InitHuffman();

// 006CCAC0  qcommon/msg.cpp (inlined in the Store build)
inline void MSG_InitInline(msg_t *buf, unsigned char *data, int length)
{
	if (!msgInit)
		MSG_InitHuffman();
	memset(buf, 0, sizeof(*buf));
	buf->data = data;
	buf->maxsize = length;
}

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

inline void MSG_WriteByteInline(msg_t *msg, int c)
{
	if (msg->cursize >= msg->maxsize)
	{
		msg->overflowed = 1;
		return;
	}
	msg->data[msg->cursize] = (unsigned char)c;
	++msg->cursize;
}

inline void MSG_WriteLongInline(msg_t *msg, int c)
{
	int newsize = msg->cursize + 4;
	if (newsize > msg->maxsize)
	{
		msg->overflowed = 1;
		return;
	}
	// A command byte or a partial bit byte can leave the cursor unaligned.
	int value = BigLong(c);
	memcpy(&msg->data[msg->cursize], &value, sizeof(value));
	msg->cursize = newsize;
}

#ifdef T6_STORE
// The last isEntity argument is constant false and the Store callers leave it uninitialized, but the
// Store writer uses that stack slot for its last changed field (1403C14B7). Keep space for it.
int MSG_WriteDeltaStruct(SnapshotInfo_s *snapInfo, msg_t *msg, int time, const unsigned char *from,
                         const unsigned char *to, int force, int numFields, int indexBits, const NetField *stateFields,
                         int bChangeBit, int skippedFieldBits, bool isEntity)
#ifndef T6_REPLAY
	__asm__("?MSG_WriteDeltaStruct@@YAHPEAUSnapshotInfo_s@@PEAUmsg_t@@HPEBE2HHHPEBUNetField@@HH@Z")
#endif
	;
#endif
