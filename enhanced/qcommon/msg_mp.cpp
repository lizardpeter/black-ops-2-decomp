// qcommon/msg_mp.cpp, enhanced: MSG_ReadDeltaHudElems bounds the field indices it takes from the message.
//
// P0078 (B0163): the HUD element delta reader in each player state of a host snapshot takes, per element, the last
// changed field (6 bits) and a skip count per changed field, and checks neither against the HUD element field list,
// so a host could walk MSG_ReadDeltaField past the field array; an in-use count read past the end of the message
// (-1) cleared the element before the array. Here a last changed field outside the list, a skip that does not land
// on it, or a count or field read past the end marks the message overflowed and stops; CL_ParseSnapshot drops an
// overflowed snapshot. A well-formed set of elements is read exactly as the original reads it.
//
// P0079 (B0162): MSG_ReadDeltaPlayerstate, the reader of the local player's state in every host snapshot, has the
// same holes as the entity and state readers (an unbounded changed-field toggle on its stack set, an unchecked
// baseline row, a last-changed index up to numFields + 1 and skips that need not land on it) and indexes the
// 15-entry ammo arrays with 4-bit values; its toggle, unary and ammo loops never end once the message runs out. Here
// each of these marks the message overflowed and stops (a last-changed index past the fields discards the rest of
// the message, as the original already does for one past numFields + 1). A well-formed player state is read
// exactly as the original reads it.
#ifdef T6_STORE
#include <string.h>

#include "qcommon/qcommon.h"
#include "bgame/bg_public.h"
#include "demo/demo.h"
#include "client/client.h"

// 1403B0EF0 (P0078): the faithful reader (src/qcommon/msg_mp.cpp) with every message-chosen index bounded.
void MSG_ReadDeltaHudElems(msg_t *msg, int time, const hudelem_s *const from, hudelem_s *const to)
{
	const NetField *stateFields = MSG_GetNetFieldList(NET_FIELD_TYPE_HUDELEMS, demo.state == DEMO_STATE_PLAYING)->array;
	const int numFields = (int)MSG_GetNetFieldList(NET_FIELD_TYPE_HUDELEMS, demo.state == DEMO_STATE_PLAYING)->count;
	const int inuse = MSG_ReadBits(msg, 5);
	if (inuse < 0)
	{
		msg->overflowed = 1;
		return;
	}
	for (int i = 0; i < inuse; ++i)
	{
		const int lcField = MSG_ReadBits(msg, 6);
		if (lcField < 0 || lcField > numFields)
		{
			msg->overflowed = 1;
			return;
		}
		int fieldNum = -1;
		const int lc = lcField - 1;
		while (fieldNum < lc)
		{
			const int skip = MSG_ReadNumFieldsSkipped(msg, 3);
			if (skip < 1 || skip > lc - fieldNum)
			{
				msg->overflowed = 1;
				return;
			}
			const int nextChanged = fieldNum + skip;
			for (++fieldNum; fieldNum < nextChanged; ++fieldNum)
				MSG_CopyFieldOver(stateFields, &from[i], &to[i], fieldNum);
			MSG_ReadDeltaField(msg, time, &from[i], &to[i], &stateFields[nextChanged], 0, false);
			fieldNum = nextChanged;
		}
		for (++fieldNum; fieldNum < numFields; ++fieldNum)
			MSG_CopyFieldOver(stateFields, &from[i], &to[i], fieldNum);
	}
	for (int i = inuse; i < 31 && to[i].type; ++i)
		memset(&to[i], 0, sizeof(hudelem_s));
}

// client/cl_parse.cpp:110, inlined: the newest archived prediction at or before serverTime, searching the 256-entry
// ring back from the newest.
static bool CL_GetClientArchiveIndexForServerTime(const clientActive_t *cl, int serverTime, int *resultIndex)
{
	for (int n = 0; n < 256; ++n)
	{
		const int index = (cl->clientArchiveIndex + 0xFF - n) % 256;
		if (cl->clientArchive[index].serverTime <= serverTime)
		{
			*resultIndex = index;
			return true;
		}
	}
	return false;
}

static void MSG_ReadDeltaPlayerstateCorrupt(msg_t *msg)
{
	msg->overflowed = 1;
}

// A Rice-Golomb value as the reader inlines it, its quotient at most maxQuotient; -1 past the end or past the bound.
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

// The two ammo loops: (4-bit index, 10-bit count) pairs while a continue bit is set; false on an index past the
// 15 entries or a read past the end.
static bool MSG_ReadAmmoCounts(msg_t *msg, int *counts)
{
	for (;;)
	{
		const int more = MSG_ReadBit(msg);
		if (more < 0)
			return false;
		if (!more)
			return true;
		const int index = MSG_ReadBits(msg, 4);
		if (index < 0 || index >= 15)
			return false;
		counts[index] = MSG_ReadBits(msg, 10);
	}
}

// 1403B1150 (P0079): the faithful reader (src/qcommon/msg_mp.cpp) with every message-chosen index bounded.
void MSG_ReadDeltaPlayerstate(LocalClientNum_t localClientNum, msg_t *msg, int time, const playerState_s *from,
                              playerState_s *to, bool predictedFieldsIgnoreXor, ClientNum_t clientNum)
{
	(void)clientNum;
	playerState_s localFrom;
	if (!from)
	{
		memset(&localFrom, 0, sizeof(localFrom));
		from = &localFrom;
	}
	memcpy(to, from, sizeof(playerState_s));
	const bool recvOriginAndVelocity = MSG_ReadBit(msg) > 0;
	const bool recvVehicleState = MSG_ReadBit(msg) > 0;
	const NetField *psFields = MSG_GetNetFieldList(NET_FIELD_TYPE_PLAYERSTATE, demo.state == DEMO_STATE_PLAYING)->array;
	const int numFields = (int)MSG_GetNetFieldList(NET_FIELD_TYPE_PLAYERSTATE, demo.state == DEMO_STATE_PLAYING)->count;
	const NetFieldList *stateFieldList = MSG_GetNetFieldList(NET_FIELD_TYPE_PLAYERSTATE, demo.state == DEMO_STATE_PLAYING);

	const int byBaseline = stateFieldList->bitFields.array ? MSG_ReadBit(msg) : 0;
	if (byBaseline < 0)
		return MSG_ReadDeltaPlayerstateCorrupt(msg);
	if (byBaseline)
	{
		unsigned int bitFieldsChanged[7];
		const BitField &bitFields = stateFieldList->bitFields;
		const unsigned int maxFields = sizeof(bitFieldsChanged) * 8;
		const unsigned int rowSize = bitFields.rowSize;
		if (bitFields.count == 0 || bitFields.mbits >= 32 || rowSize > sizeof(bitFieldsChanged) / 4)
			return MSG_ReadDeltaPlayerstateCorrupt(msg);
		const int bitFieldIndex =
			MSG_ReadRiceGolombBounded(msg, bitFields.mbits, (bitFields.count - 1) >> bitFields.mbits);
		if (bitFieldIndex < 0 || (unsigned int)bitFieldIndex >= bitFields.count)
			return MSG_ReadDeltaPlayerstateCorrupt(msg);
		memcpy(bitFieldsChanged, bitFields.array + rowSize * (unsigned int)bitFieldIndex, (size_t)rowSize * 4);
		const unsigned int fieldCount =
			numFields < 0 ? 0 : (unsigned int)numFields < maxFields ? (unsigned int)numFields : maxFields;
		unsigned int fieldNum = 0;
		int more = MSG_ReadBit(msg);
		while (more)
		{
			if (more < 0 || fieldNum >= fieldCount)
				return MSG_ReadDeltaPlayerstateCorrupt(msg);
			const int distance = MSG_ReadRiceGolombBounded(msg, 3, (fieldCount - fieldNum) >> 3);
			if (distance < 0 || (unsigned int)distance >= fieldCount - fieldNum)
				return MSG_ReadDeltaPlayerstateCorrupt(msg);
			const unsigned int bit = fieldNum + (unsigned int)distance;
			bitFieldsChanged[bit >> 5] ^= 1u << (bit & 31);
			fieldNum = bit + 1;
			more = MSG_ReadBit(msg);
		}
		for (int i = 0; i < numFields; ++i)
		{
			const NetField *field = &psFields[i];
			// a list longer than the set (none in the game) keeps its later fields
			if ((unsigned int)i < maxFields && (bitFieldsChanged[i >> 5] & (1u << (i & 31))))
			{
				const bool readPredictedField = (recvOriginAndVelocity && field->changeHints == 3) ||
				                                (recvVehicleState && field->changeHints == 6);
				MSG_ReadDeltaField(msg, time, from, to, field, 0, predictedFieldsIgnoreXor && readPredictedField);
			}
			else
			{
				MSG_CopyFieldOver(psFields, from, to, i);
			}
		}
	}
	else
	{
		const int totalFields = numFields + 1;
		int lc = MSG_ReadBits(msg, totalFields ? 32 - __builtin_clz((unsigned int)totalFields) : 0);
		// lc - 1 is the last changed field: above numFields - 1, or a read past the end, is corrupt (the original
		// discards the rest of the message only above numFields + 1)
		if (lc < 0 || lc > numFields)
		{
			msg->cursize = msg->readcount;
			msg->overflowed = 1;
			msg->splitSize = 0;
			return;
		}
		int lastChanged = -1;
		if (lc > 0)
		{
			--lc;
			while (lastChanged < lc)
			{
				const int skip = MSG_ReadNumFieldsSkipped(msg, 4);
				if (skip < 1 || skip > lc - lastChanged)
					return MSG_ReadDeltaPlayerstateCorrupt(msg);
				const int nextChanged = lastChanged + skip;
				for (int i = lastChanged + 1; i < nextChanged; ++i)
				{
					if (psFields[i].changeHints != 2)
						MSG_CopyFieldOver(psFields, from, to, i);
				}
				const NetField *field = &psFields[nextChanged];
				const bool readPredictedField = (recvOriginAndVelocity && field->changeHints == 3) ||
				                                (recvVehicleState && field->changeHints == 6);
				MSG_ReadDeltaField(msg, time, from, to, field, 0, predictedFieldsIgnoreXor && readPredictedField);
				lastChanged = nextChanged;
			}
		}
		for (int i = lastChanged + 1; i < numFields; ++i)
			MSG_CopyFieldOver(psFields, from, to, i);
		for (int i = 0; i < lc; ++i)
		{
			if (psFields[i].changeHints == 2)
				MSG_ReadDeltaField(msg, time, from, to, &psFields[i], 0, false);
		}
	}
	if (!recvOriginAndVelocity)
	{
		// CL_GetPredictedPlayerInformationForServerTime, inlined (on failure the server prints "Unable to find the
		// origin we sent, delta is not going to work")
		const clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
		int index;
		if (CL_GetClientArchiveIndexForServerTime(cl, to->commandTime, &index))
		{
			const ClientArchiveData &archive = cl->clientArchive[index];
			to->origin = archive.origin;
			to->velocity = archive.velocity;
			to->bobCycle = archive.bobCycle;
			to->movementDir = archive.movementDir;
		}
		else
		{
			to->origin = from->origin;
			to->velocity = from->velocity;
			to->bobCycle = from->bobCycle;
			to->movementDir = from->movementDir;
		}
	}
	if (!recvVehicleState && to->vehicleState.entity != 0x3FF)
	{
		// CL_GetPredictedVehicleForServerTime, inlined
		const clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
		int index;
		const PlayerVehicleState *source = &from->vehicleState;
		if (CL_GetClientArchiveIndexForServerTime(cl, to->commandTime, &index))
			source = &cl->clientArchive[index].playerVehStateClientArchive;
		to->vehicleState.flags = source->flags;
		to->vehicleState.origin = source->origin;
		to->vehicleState.angles = source->angles;
		to->vehicleState.velocity = source->velocity;
		to->vehicleState.angVelocity = source->angVelocity;
		to->vehicleState.tilt[0] = source->tilt[0];
		to->vehicleState.tilt[1] = source->tilt[1];
		to->vehicleState.tiltVelocity[0] = source->tiltVelocity[0];
		to->vehicleState.tiltVelocity[1] = source->tiltVelocity[1];
	}

	if (MSG_ReadBit(msg))
	{
		const int statsBits = MSG_ReadBits(msg, 4);
		if (statsBits & 1)
			to->stats[0] = MSG_ReadShort(msg);
		if (statsBits & 2)
			to->stats[1] = MSG_ReadShort(msg);
		if (statsBits & 4)
			to->stats[2] = MSG_ReadShort(msg);
		if (statsBits & 8)
			to->stats[3] = MSG_ReadByte(msg);  // inlined
	}
	if (MSG_ReadBit(msg))
	{
		for (int i = 0; i < 15; ++i)
		{
			PlayerHeldWeapon *weapon = &to->heldWeapons[i];
			if (!MSG_ReadBit(msg))
				continue;
			if (MSG_ReadBit(msg))
				weapon->weapon.weaponData = (unsigned int)MSG_ReadBits(msg, 26);
			if (MSG_ReadBit(msg))
				weapon->model = (unsigned char)MSG_ReadBits(msg, 4);
			if (MSG_ReadBit(msg))  // Demo_IsVersionAtLeast(2) ? 27 : 20
				weapon->options = (unsigned int)MSG_ReadBits(
					msg, demo.state == DEMO_STATE_PLAYING && demo.header.version < 2 ? 20 : 27);
			if (MSG_ReadBit(msg))
				weapon->heatPercent = MSG_ReadFloat(msg);  // inlined
			if (MSG_ReadBit(msg))
				weapon->fuelTankTime = MSG_ReadBits(msg, 32);
			if (MSG_ReadBit(msg))
				weapon->adsZoomSelect = MSG_ReadBits(msg, 3);
			weapon->overHeating = MSG_ReadBit(msg) != 0;
			weapon->needsRechamber = MSG_ReadBit(msg) != 0;
			weapon->heldBefore = MSG_ReadBit(msg) != 0;
			weapon->quickReload = MSG_ReadBit(msg) != 0;
		}
	}
	static_assert(sizeof(AmmoPool) == sizeof(int) && sizeof(AmmoClip) == sizeof(int), "ammo counts");
	if (!MSG_ReadAmmoCounts(msg, &to->ammoNotInClip[0].count) || !MSG_ReadAmmoCounts(msg, &to->ammoInClip[0].count))
		return MSG_ReadDeltaPlayerstateCorrupt(msg);
	if (MSG_ReadBit(msg))
	{
		const NetField *objFields = MSG_GetNetFieldList(NET_FIELD_TYPE_OBJECTIVE, demo.state == DEMO_STATE_PLAYING)->array;
		const int numObjFields =
			(int)MSG_GetNetFieldList(NET_FIELD_TYPE_OBJECTIVE, demo.state == DEMO_STATE_PLAYING)->count;
		for (int i = 0; i < 32; ++i)
		{
			to->objective[i].state = MSG_ReadBits(msg, 3);  // inlined
			MSG_ReadDeltaFields(msg, time, &from->objective[i], &to->objective[i], numObjFields, objFields, 1);
		}
	}
	if (MSG_ReadBit(msg))
	{
		MSG_ReadDeltaHudElems(msg, time, from->hud.archival, to->hud.archival);
		MSG_ReadDeltaHudElems(msg, time, from->hud.current, to->hud.current);
	}
}
#endif
