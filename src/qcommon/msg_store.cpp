// qcommon/msg.cpp, msg_mp.cpp and sv_msg_write.cpp: the readers' and writers' small parts as the Store builds have them.
//
// What the server keeps in functions of its own (MSG_ReadBit's and MSG_WriteBit1's bodies, I_CleanChar) is inlined in
// the Store, and its shownet and packet analysis prints are gone.
#define T6_SOURCE "qcommon/msg.cpp"
#ifdef T6_STORE
#include <string.h>

#include "bgame/bg_public.h"
#include "demo/demo.h"
#include "qcommon/qcommon.h"
#include "t6_static.h"
#include "universal/q_shared.h"
#include "win32/win_shared.h"

T6_STATIC int msgInit T6_AT("", "msgInit");

// qcommon/huffman.h
struct huff_t
{
	int blocNode;
	int blocPtrs;
	HuffNode *tree;
	HuffNode *loc[257];
	HuffNode **freelist;
	HuffNode nodeList[768];
	HuffNode *nodePtrs[768];
};
struct huffman_t
{
	huff_t compressDecompress;
};
static_assert(sizeof(huffman_t) == 0x8020, "huffman_t (Store)");                                      // MSG_InitHuffman's memset
static_assert(__builtin_offsetof(huffman_t, compressDecompress.nodeList) == 0x820, "huffman_t.nodeList");  // 1403ADD8A
extern huffman_t msgHuff;

// The server's takes the tree and the byte frequencies (&msgHuff.compressDecompress, msg_hData), the Store's only call;
// its compiler moved both inside.
void Huff_BuildFromData();

int MSG_WriteDeltaStruct(SnapshotInfo_s *snapInfo, msg_t *msg, int time, const unsigned char *from,
                         const unsigned char *to, int force, int numFields, int indexBits, const NetField *stateFields,
                         int bChangeBit, int skippedFieldBits);

namespace
{
// The byte at an offset of the message: from the main data, or past its end from the split data
inline unsigned char ByteAt(const msg_t *msg, int offset)
{
	if (offset < msg->cursize)
		return msg->data[offset];
	return msg->splitData[(long long)offset - msg->cursize];
}

// 006CDAA0  qcommon/msg_mp.cpp:131, inlined
inline void MSG_WriteBit1(msg_t *msg)
{
	if (msg->cursize >= msg->maxsize)
	{
		msg->overflowed = 1;
		return;
	}
	const int bit = msg->bit & 7;
	if (!bit)
	{
		msg->bit = msg->cursize * 8;
		msg->data[msg->cursize] = 0;
		++msg->cursize;
	}
	msg->data[(long long)msg->bit >> 3] |= (unsigned char)(1 << bit);
	++msg->bit;
}
}  // namespace

// 006CA1D0  qcommon/msg.cpp:314 (1403AC400)
int MSG_ReadBit(msg_t *msg)
{
	const int bit = msg->bit & 7;
	if (!bit)
	{
		if (msg->readcount >= msg->splitSize + msg->cursize)
		{
			msg->overflowed = 1;
			return -1;
		}
		msg->bit = msg->readcount * 8;
		++msg->readcount;
	}
	const unsigned char byte = ByteAt(msg, msg->bit >> 3);
	++msg->bit;
	return (byte >> bit) & 1;
}

// 006CAD00  qcommon/msg.cpp:792 (1403AD200)
int MSG_ReadByte(msg_t *msg)
{
	if (msg->readcount >= msg->splitSize + msg->cursize)
	{
		msg->overflowed = 1;
		return -1;
	}
	const unsigned char byte = ByteAt(msg, msg->readcount);
	++msg->readcount;
	return byte;
}

// 006CADA0  qcommon/msg.cpp:812 (1403AD260)
int MSG_ReadShort(msg_t *msg)
{
	const int newcount = msg->readcount + 2;
	if (newcount > msg->splitSize + msg->cursize)
	{
		msg->overflowed = 1;
		return -1;
	}
	unsigned char bytes[2];
	for (int i = 0; i < 2; ++i)
		bytes[i] = ByteAt(msg, msg->readcount + i);
	short value;
	memcpy(&value, bytes, sizeof(value));
	value = BigShort(value);
	msg->readcount = newcount;
	return value;
}

// 006CADF0  qcommon/msg.cpp:839 (1403AD300)
int MSG_ReadLong(msg_t *msg)
{
	const int newcount = msg->readcount + 4;
	if (newcount > msg->splitSize + msg->cursize)
	{
		msg->overflowed = 1;
		return -1;
	}
	unsigned char bytes[4];
	for (int i = 0; i < 4; ++i)
		bytes[i] = ByteAt(msg, msg->readcount + i);
	int value;
	memcpy(&value, bytes, sizeof(value));
	value = BigLong(value);
	msg->readcount = newcount;
	return value;
}

// 006CAE40  qcommon/msg.cpp:863 (1403AD3E0): an overrun answers 0, where the shorter ones answer -1
unsigned long long MSG_ReadInt64(msg_t *msg)
{
	const int newcount = msg->readcount + 8;
	if (newcount > msg->splitSize + msg->cursize)
	{
		msg->overflowed = 1;
		return 0;
	}
	unsigned char bytes[8];
	for (int i = 0; i < 8; ++i)
		bytes[i] = ByteAt(msg, msg->readcount + i);
	unsigned long long value;
	memcpy(&value, bytes, sizeof(value));
	value = BigLong64(value);
	msg->readcount = newcount;
	return value;
}

// 006CAF00  qcommon/msg.cpp:903 (1403AD570): the whole string is read, however much of it fits. An overrun ends it.
char *MSG_ReadString(msg_t *msg, char *string, unsigned int maxChars)
{
	for (unsigned int l = 0;; ++l)
	{
		int c = MSG_ReadByte(msg);
		if (c == -1)
			c = 0;
		if (l < maxChars)
			string[l] = I_CleanChar((char)c);
		if (!c)
			break;
	}
	string[maxChars - 1] = 0;
	return string;
}

// 006CB650  qcommon/msg.cpp:1150 (1403AD820): all bits set when the message is too short
void MSG_ReadData(msg_t *msg, void *data, int len)
{
	const int newcount = msg->readcount + len;
	if (newcount <= msg->cursize)
	{
		memcpy(data, msg->data + msg->readcount, (size_t)(long long)len);
		msg->readcount = newcount;
		return;
	}
	if (newcount > msg->splitSize + msg->cursize)
	{
		msg->overflowed = 1;
		memset(data, -1, (size_t)(long long)len);
		return;
	}
	const int size = msg->cursize - msg->readcount;
	if (size > 0)
	{
		memcpy(data, msg->data + msg->readcount, (size_t)size);
		len -= size;
		data = (unsigned char *)data + size;
	}
	if (len > 0)
		memcpy(data, msg->splitData + (msg->readcount - msg->cursize), (size_t)len);
	msg->readcount = newcount;
}

// 006CCC00  qcommon/msg.cpp:1338 (1403ADB70): the command a player who does nothing sends, from what their state holds
void MSG_SetDefaultUserCmd(playerState_s *ps, usercmd_s *cmd)
{
	memset(cmd, 0, sizeof(*cmd));
	cmd->weapon = ps->weapon;
	cmd->offHandWeapon = ps->offHandWeapon;
	cmd->meleeChargeEnt = (unsigned short)ps->meleeChargeEnt;
	for (int i = 0; i < 2; ++i)
		cmd->angles[i] = (int)((ps->viewangles.v[i] - ps->delta_angles.v[i]) * 182.04445f) & 0xFFFF;  // ANGLE2SHORT
	if (!(ps->otherFlags & 4))
		return;
	if (ps->eFlags & 8)
		cmd->button_bits.setBit(8);
	else if (ps->eFlags & 4)
		cmd->button_bits.setBit(9);
	if (ps->leanf > 0.0f)
		cmd->button_bits.setBit(7);
	else if (!(ps->leanf >= 0.0f))  // < 0, compiled so that a NaN counts as below
		cmd->button_bits.setBit(6);
	if (ps->fWeaponPosFrac < 0.0f || ps->fWeaponPosFrac > 0.0f)  // != 0, compiled so that a NaN counts as 0
		cmd->button_bits.setBit(11);
	if (ps->pm_flags & 0x8000)
		cmd->button_bits.setBit(1);
}

// 006CBEC0  qcommon/msg.cpp:1763 (1403ADD30, Huff_Init inlined). The times are still taken, though nothing prints them.
void MSG_InitHuffman()
{
	msgInit = 1;
	memset(&msgHuff, 0, sizeof(msgHuff));
	huff_t &huff = msgHuff.compressDecompress;
	HuffNode *node = &huff.nodeList[huff.blocNode++];
	huff.loc[256] = node;
	huff.tree = node;
	node->symbol = 256;
	huff.tree->weight = 0;
	huff.tree->parent = nullptr;
	huff.tree->left = nullptr;
	huff.tree->right = nullptr;
	Sys_Milliseconds();
	Huff_BuildFromData();
	Sys_Milliseconds();
}

// 006CC2E0  qcommon/msg.cpp:1913 (1403ADEC0): how many fields on the next changed one is: a unary count for one bit, else a set bit
// for the very next one or counts of skippedFieldBits bits, of which one with every bit set says another follows. What
// it answers isn't checked against the fields there are (records/bugs.tsv B0161).
int MSG_ReadNumFieldsSkipped(msg_t *msg, int skippedFieldBits)
{
	if (skippedFieldBits == 1)
	{
		int skipped = 0;
		do
			++skipped;
		while (!MSG_ReadBit(msg));
		return skipped;
	}
	if (MSG_ReadBit(msg))
		return 1;
	int skipped = 1;
	int value = MSG_ReadBits(msg, skippedFieldBits);
	const int most = (1 << skippedFieldBits) - 1;
	while (value == most)
	{
		skipped += most;
		value = MSG_ReadBits(msg, skippedFieldBits);
	}
	return skipped + value;
}

// 006CC3E0  qcommon/msg.cpp:1991 (1403ADF90): a field of a size other than 1, 2, 4 and 8 is left alone
void MSG_CopyFieldOver(const NetField *stateFields, const void *from, void *to, int fieldNum)
{
	const NetField *field = &stateFields[fieldNum];
	const void *source = (const unsigned char *)from + field->offset;
	void *dest = (unsigned char *)to + field->offset;
	switch (field->size)
	{
	case 1:
		*(unsigned char *)dest = *(const unsigned char *)source;
		break;
	case 2:
		*(unsigned short *)dest = *(const unsigned short *)source;
		break;
	case 4:
		*(unsigned int *)dest = *(const unsigned int *)source;
		break;
	case 8:
		*(unsigned long long *)dest = *(const unsigned long long *)source;
		break;
	}
}

// 006CC8F0  qcommon/msg.cpp:2254 (1403AE300): 1 when the client is gone
int MSG_ReadDeltaClient(msg_t *msg, int time, const clientState_s *from, clientState_s *to, int number)
{
	const NetField *stateFields =
		MSG_GetNetFieldList(NET_FIELD_TYPE_CLIENT_STATE, demo.state == DEMO_STATE_PLAYING)->array;
	const int numFields = (int)MSG_GetNetFieldList(NET_FIELD_TYPE_CLIENT_STATE, demo.state == DEMO_STATE_PLAYING)->count;
	clientState_s dummy;
	if (!from)
	{
		memset(&dummy, 0, sizeof(dummy));
		from = &dummy;
	}
	if (MSG_ReadBit(msg) == 1)
		return 1;
	to->clientIndex = number;
	MSG_ReadDeltaFields(msg, time, from, to, numFields, stateFields, 1);
	return 0;
}

// 006CC9D0  qcommon/msg.cpp:2290 (1403AE3E0)
int MSG_ReadDeltaActor(msg_t *msg, int time, const actorState_s *from, actorState_s *to, int number)
{
	const NetField *stateFields = MSG_GetNetFieldList(NET_FIELD_TYPE_ACTORSTATE, demo.state == DEMO_STATE_PLAYING)->array;
	const int numFields = (int)MSG_GetNetFieldList(NET_FIELD_TYPE_ACTORSTATE, demo.state == DEMO_STATE_PLAYING)->count;
	actorState_s dummy;
	if (!from)
	{
		memset(&dummy, 0, sizeof(dummy));
		from = &dummy;
	}
	if (MSG_ReadBit(msg) == 1)
		return 1;
	to->actorIndex = number;
	MSG_ReadDeltaFields(msg, time, from, to, numFields, stateFields, 3);
	return 0;
}

// 006DBD70  qcommon/sv_msg_write.cpp:2513 (1403BD910)
void MSG_WriteEntityRemoval(SnapshotInfo_s *snapInfo, msg_t *msg, unsigned char *from, int indexBits, bool changeBit)
{
	if (changeBit)
		MSG_WriteBit1(msg);
	MSG_WriteEntityIndex(snapInfo, msg, *(int *)from, indexBits);
	MSG_WriteBit1(msg);
}

// 006DC0E0  qcommon/sv_msg_write.cpp:2699 (1403BDAC0)
void MSG_WriteDeltaClient(SnapshotInfo_s *snapInfo, msg_t *msg, int time, const clientState_s *from,
                          const clientState_s *to, int force)
{
	const NetField *stateFields = MSG_GetNetFieldList(NET_FIELD_TYPE_CLIENT_STATE, snapInfo->demoSnapshot)->array;
	const int numFields = (int)MSG_GetNetFieldList(NET_FIELD_TYPE_CLIENT_STATE, snapInfo->demoSnapshot)->count;
	clientState_s dummy;
	if (!from)
	{
		memset(&dummy, 0, sizeof(dummy));
		from = &dummy;
	}
	if (!to)
	{
		MSG_WriteEntityRemoval(snapInfo, msg, (unsigned char *)from, 5, true);
		return;
	}
	MSG_WriteDeltaStruct(snapInfo, msg, time, (const unsigned char *)from, (const unsigned char *)to, force, numFields,
	                     5, stateFields, 1, 1);
}

// 006DC240  qcommon/sv_msg_write.cpp:2756 (1403BDBB0)
void MSG_WriteDeltaActor(SnapshotInfo_s *snapInfo, msg_t *msg, int time, const actorState_s *from,
                         const actorState_s *to, int force)
{
	const NetField *stateFields = MSG_GetNetFieldList(NET_FIELD_TYPE_ACTORSTATE, snapInfo->demoSnapshot)->array;
	const int numFields = (int)MSG_GetNetFieldList(NET_FIELD_TYPE_ACTORSTATE, snapInfo->demoSnapshot)->count;
	actorState_s dummy;
	if (!from)
	{
		memset(&dummy, 0, sizeof(dummy));
		from = &dummy;
	}
	if (!to)
	{
		MSG_WriteEntityRemoval(snapInfo, msg, (unsigned char *)from, 5, true);
		return;
	}
	MSG_WriteDeltaStruct(snapInfo, msg, time, (const unsigned char *)from, (const unsigned char *)to, force, numFields,
	                     5, stateFields, 1, 3);
}
#endif
