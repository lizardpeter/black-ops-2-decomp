// client_mp/cl_parse_mp.cpp, enhanced: CL_ParsePacketEntities keeps the host's entity list within its arrays.
//
// P0080 (B0164): a snapshot whose snapFlags has 0x10 (no delta base; the host sets the flags) puts its entities in
// cls.noDeltaEntities[cls.nextNoDeltaEntity++], and nothing stopped a host sending more than its 1024 entries, or
// entity numbers outside [0, 0x3FF), so a host could write entity states past the array into the rest of cls. Here
// either marks the message overflowed and stops; CL_ParseSnapshot drops an overflowed snapshot. A well-formed
// snapshot is merged exactly as the original merges it.
#include <string.h>

#include "client/client.h"

#ifdef T6_STORE
// The entity a snapshot's old frame holds at index: in the no-delta buffer for a frame without a delta base
// (snapFlags 0x10), else in the parse-entity ring (CL_GetEntityStateForFrame, inlined).
static entityState_s *OldFrameEntity(clientActive_t *cl, const clSnapshot_t *oldframe, int index)
{
	if (oldframe->snapFlags & 0x10)
		return &cls.noDeltaEntities[index];  // index < numEntities <= 1024: the override caps what it writes
	return &cl->parseEntitiesBuf[(oldframe->parseEntitiesIndex + index) % cl->numParseEntities];
}

// 1401BB1D0 (P0080): the faithful merger (src/client_mp/cl_parse_mp.cpp) with entity numbers kept below 0x3FF and
// a frame without a delta base kept to cls.noDeltaEntities' 1024 entries.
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
		// an entity number outside [0, 0x3FF), or one more entity than a frame without a delta base holds: corrupt
		const int noDeltaEntityCount = (int)(sizeof(cls.noDeltaEntities) / sizeof(cls.noDeltaEntities[0]));
		if (newnum < 0 || newnum > 0x3FF ||
		    ((newframe->snapFlags & 0x10) && cls.nextNoDeltaEntity >= noDeltaEntityCount))
		{
			msg->overflowed = 1;
			break;
		}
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
