// client_mp/cl_parse_mp.cpp (CoDMPServer_PC: cl_parse_mp.obj)
//
// The multiplayer half of the client's snapshot parsing: the entities of a snapshot.
#define T6_SOURCE "client_mp/cl_parse_mp.cpp"

#include <string.h>

#include "client/client.h"

#ifdef T6_STORE
// The entity a snapshot's old frame holds at index: in the no-delta buffer for a frame without a delta base
// (snapFlags 0x10), else in the parse-entity ring (CL_GetEntityStateForFrame, inlined).
static entityState_s *OldFrameEntity(clientActive_t *cl, const clSnapshot_t *oldframe, int index)
{
	if (oldframe->snapFlags & 0x10)
		return &cls.noDeltaEntities[index];
	return &cl->parseEntitiesBuf[(oldframe->parseEntitiesIndex + index) % cl->numParseEntities];
}

// client_mp/cl_parse_mp.cpp (1401B91F0): an entity the message leaves out is as it was. Only the parse-entity ring gets
// it, even in a frame without a delta base (whose own buffer never holds copied ones).
void CL_CopyOldEntity(clientActive_t *cl, clSnapshot_t *frame, entityState_s *old)
{
	cl->parseEntitiesBuf[cl->parseEntitiesIndex % cl->numParseEntities] = *old;
	++cl->parseEntitiesIndex;
	++frame->numEntities;
}

// client_mp/cl_parse_mp.cpp (1401BB110): reads an entity as a delta from old. -1 when it was removed, else its type.
// B0164: no bound on the no-delta buffer.
int CL_DeltaEntity(clientActive_t *cl, msg_t *msg, int time, clSnapshot_t *frame, int newnum, entityState_s *old)
{
	entityState_s *state = (frame->snapFlags & 0x10) ? &cls.noDeltaEntities[cls.nextNoDeltaEntity]
	                                                 : &cl->parseEntitiesBuf[cl->parseEntitiesIndex % cl->numParseEntities];
	if (MSG_ReadDeltaEntity(msg, time, old, state, newnum))
		return -1;
	if (frame->snapFlags & 0x10)
		++cls.nextNoDeltaEntity;
	else
		++cl->parseEntitiesIndex;
	++frame->numEntities;
	return state->eType;
}

// 1401BB1D0  client_mp/cl_parse_mp.cpp:124 (the Store's five-argument form, without shownet, dumpEnts or
// clientNum; it inlines MSG_ReadEntityIndex(msg, 10) and, for entities read from the baseline, CL_DeltaEntity).
// Merges the old frame's entities with the message's: entities the message skips are copied, the ones it names are
// read as deltas, from the old frame's state when it has that entity and from a zeroed baseline otherwise, until the
// 0x3FF entity number. Returns how many the message named. A frame without a delta base (snapFlags 0x10, set by the
// host) is written to cls.noDeltaEntities[cls.nextNoDeltaEntity++] with no bound on the 1024 entries, and nothing
// keeps the entity numbers in [0, 0x3FF) (the server's check is an assert): a host can send any number of entities
// in such a frame and write past the array (records/bugs.tsv B0164). The enhanced build stops both.
int CL_ParsePacketEntities(clientActive_t *cl, msg_t *msg, int time, clSnapshot_t *oldframe, clSnapshot_t *newframe)
{
	entityState_s *oldstate = 0;
	newframe->parseEntitiesIndex = cl->parseEntitiesIndex;
	newframe->numEntities = 0;
	int oldindex = 0;
	int oldnum;
	if (!oldframe || oldframe->numEntities <= 0)
	{
		oldnum = 99999;
	}
	else
	{
		oldstate = OldFrameEntity(cl, oldframe, 0);
		oldnum = oldstate->number;
	}
	entityState_s baseline;
	memset(&baseline, 0, sizeof(baseline));
	int numChanged = 0;
	while (!msg->overflowed)
	{
		// MSG_ReadEntityIndex(msg, 10), inlined: +1, +4 bits, or a full 10-bit number
		int newnum;
		if (MSG_ReadBit(msg))
		{
			newnum = ++msg->lastEntityRef;
		}
		else if (!MSG_ReadBit(msg))
		{
			msg->lastEntityRef += MSG_ReadBits(msg, 4);
			newnum = msg->lastEntityRef;
		}
		else
		{
			newnum = MSG_ReadBits(msg, 10);
			msg->lastEntityRef = newnum;
		}
		if (msg->overflowed || newnum == 0x3FF)
			break;
		if (msg->readcount > msg->cursize)
			Com_Error(ERR_DROP, "\x15" "CL_ParsePacketEntities: end of message");

		while (oldnum < newnum && !msg->overflowed)
		{
			// one the message left out: unchanged
			CL_CopyOldEntity(cl, newframe, oldstate);
			++oldindex;
			if (oldindex >= oldframe->numEntities)
			{
				oldnum = 99999;
			}
			else
			{
				oldstate = OldFrameEntity(cl, oldframe, oldindex);
				oldnum = oldstate->number;
			}
		}
		if (oldnum == newnum)
		{
			// a delta from the previous frame
			CL_DeltaEntity(cl, msg, time, newframe, newnum, oldstate);
			++oldindex;
			if (oldindex >= oldframe->numEntities)
			{
				oldnum = 99999;
			}
			else
			{
				oldstate = OldFrameEntity(cl, oldframe, oldindex);
				oldnum = oldstate->number;
			}
		}
		else
		{
			// a delta from the baseline (CL_DeltaEntity, inlined)
			entityState_s *state = (newframe->snapFlags & 0x10)
			                           ? &cls.noDeltaEntities[cls.nextNoDeltaEntity]
			                           : &cl->parseEntitiesBuf[cl->parseEntitiesIndex % cl->numParseEntities];
			if (!MSG_ReadDeltaEntity(msg, time, &baseline, state, newnum))
			{
				if (newframe->snapFlags & 0x10)
					++cls.nextNoDeltaEntity;
				else
					++cl->parseEntitiesIndex;
				++newframe->numEntities;
			}
		}
		++numChanged;
	}
	// the old frame's entities after the last the message named: unchanged
	while (oldnum != 99999 && !msg->overflowed)
	{
		CL_CopyOldEntity(cl, newframe, oldstate);
		++oldindex;
		if (oldindex >= oldframe->numEntities)
			break;
		oldstate = OldFrameEntity(cl, oldframe, oldindex);
		oldnum = oldstate->number;
	}
	return numChanged;
}
#endif
