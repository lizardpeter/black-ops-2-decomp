// qcommon/msg.cpp: the writers the Store's compiler inlined wherever a message is made, Store build only.
#pragma once
#ifdef T6_STORE

#include <string.h>

#include "qcommon/qcommon.h"
#include "universal/q_shared.h"

extern int msgInit __asm__("t6s@qcommon/msg.cpp@@msgInit");
extern "C" void MSG_InitHuffman();
void MSG_WriteString(msg_t *sb, const char *s);
void MSG_WriteBits(msg_t *msg, int value, int bits);

// 006CB110  qcommon/msg.cpp
inline void MSG_Init(msg_t *buf, unsigned char *data, int length)
{
	if (!msgInit)
		MSG_InitHuffman();
	memset(buf, 0, sizeof(*buf));
	buf->data = data;
	buf->maxsize = length;
}

// qcommon/msg.cpp: a value past the end of the buffer marks the message as overflowed instead
inline void MSG_WriteByte(msg_t *msg, int c)
{
	if (msg->cursize >= msg->maxsize)
	{
		msg->overflowed = 1;
		return;
	}
	msg->data[msg->cursize++] = (unsigned char)c;
}

inline void MSG_WriteShort(msg_t *msg, int c)
{
	const int newsize = msg->cursize + 2;
	if (newsize > msg->maxsize)
	{
		msg->overflowed = 1;
		return;
	}
	*(short *)&msg->data[msg->cursize] = BigShort((short)c);
	msg->cursize = newsize;
}

inline void MSG_WriteLong(msg_t *msg, int c)
{
	const int newsize = msg->cursize + 4;
	if (newsize > msg->maxsize)
	{
		msg->overflowed = 1;
		return;
	}
	*(int *)&msg->data[msg->cursize] = BigLong(c);
	msg->cursize = newsize;
}

inline void MSG_WriteInt64(msg_t *msg, unsigned long long c)
{
	const int newsize = msg->cursize + 8;
	if (newsize > msg->maxsize)
	{
		msg->overflowed = 1;
		return;
	}
	*(unsigned long long *)&msg->data[msg->cursize] = BigLong64(c);
	msg->cursize = newsize;
}

inline void MSG_WriteData(msg_t *buf, const void *data, int length)
{
	const int newsize = buf->cursize + length;
	if (newsize > buf->maxsize)
	{
		buf->overflowed = 1;
		return;
	}
	memcpy(&buf->data[buf->cursize], data, length);
	buf->cursize = newsize;
}

bool NET_OutOfBandData(netsrc_t sock, netadr_t adr, const unsigned char *data, int len);
#endif
