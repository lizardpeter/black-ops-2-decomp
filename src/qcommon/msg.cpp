// qcommon/msg.cpp (CoDMPServer_PC: msg.obj)
//
// Reading and writing network messages. So far the float reader the join request uses.
#define T6_SOURCE "qcommon/msg.cpp"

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
