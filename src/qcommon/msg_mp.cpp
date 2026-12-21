// qcommon/msg_mp.cpp (CoDMPServer_PC: msg_mp.obj)
//
// The multiplayer parts of the network message code: the HUD element and player-state delta readers.
#define T6_SOURCE "qcommon/msg_mp.cpp"

#include <string.h>

#include "qcommon/qcommon.h"
#include "bgame/bg_public.h"
#include "demo/demo.h"
#include "client/client.h"

#ifdef T6_STORE
// 1403B0EF0  qcommon/msg_mp.cpp:1549 (the Store's four-argument form: the count, always 31, is gone). Reads the
// delta of 31 HUD elements: how many are in use, then for each its last changed field (6 bits, plus one) and a skip
// count per changed field (MSG_ReadNumFieldsSkipped(msg, 3), inlined); the rest are copied from from. The elements
// after the last in use are cleared until the first already clear. Nothing checks the last changed field against the
// HUD element field count, or that the skips land on it (the server's two bounds are asserts), so a host can walk
// MSG_ReadDeltaField past the field array; and an in-use count read past the end of the message is -1, which clears
// the element before the array (records/bugs.tsv B0163). The enhanced build rejects all three.
void MSG_ReadDeltaHudElems(msg_t *msg, int time, const hudelem_s *const from, hudelem_s *const to)
{
	const NetField *stateFields = MSG_GetNetFieldList(NET_FIELD_TYPE_HUDELEMS, demo.state == DEMO_STATE_PLAYING)->array;
	const int numFields = (int)MSG_GetNetFieldList(NET_FIELD_TYPE_HUDELEMS, demo.state == DEMO_STATE_PLAYING)->count;
	const int inuse = MSG_ReadBits(msg, 5);
	for (int i = 0; i < inuse; ++i)
	{
		const int lcField = MSG_ReadBits(msg, 6);
		int fieldNum = -1;
		if (lcField != 0)
		{
			const int lc = lcField - 1;
			if (lc > -1)
			{
				int nextChanged;
				do
				{
					nextChanged = fieldNum + MSG_ReadNumFieldsSkipped(msg, 3);  // inlined
					for (++fieldNum; fieldNum < nextChanged; ++fieldNum)
						MSG_CopyFieldOver(stateFields, &from[i], &to[i], fieldNum);
					MSG_ReadDeltaField(msg, time, &from[i], &to[i], &stateFields[nextChanged], 0, false);
					fieldNum = nextChanged;
				} while (nextChanged < lc);
			}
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

// 1403B1150  qcommon/msg_mp.cpp:1664 (the Store has no shownet, dump or demo-analysis prints, and inlines
// MSG_CopyFieldOver, MSG_ReadNumFieldsSkipped(msg, 4), MSG_Discard, MSG_ReadFloat, the objective field list lookup
// and CL_GetPredictedPlayerInformationForServerTime / CL_GetPredictedVehicleForServerTime, without their prints).
// Reads the delta of the local player's state: the fields, by a baseline row of changed fields plus toggles or by a
// last-changed index and skips; the predicted origin and vehicle the snapshot leaves out, from the client's archive;
// then stats, held weapons, ammo, objectives and HUD elements. Nothing bounds the toggled field index against the
// stack set, the baseline row against bitFields.count, or the skips against the last-changed index (which may be
// numFields + 1), the ammo indices are 4-bit values into 15-entry arrays (or -1), and the toggle, unary and ammo loops
// never end once the message runs out (records/bugs.tsv B0162). clientNum is not used.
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

	if (stateFieldList->bitFields.array && MSG_ReadBit(msg))
	{
		// MSG_ReadRiceGolomb(msg, bitFields.mbits), inlined
		const unsigned int mbits = stateFieldList->bitFields.mbits;
		int quotient = 0;
		while (MSG_ReadBit(msg))
			++quotient;
		const unsigned int bitFieldIndex = (unsigned int)(quotient << mbits) | (unsigned int)MSG_ReadBits(msg, (int)mbits);
		unsigned int bitFieldsChanged[7];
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
		for (int i = 0; i < numFields; ++i)
		{
			const NetField *field = &psFields[i];
			if (bitFieldsChanged[i >> 5] & (1u << (i & 31)))
			{
				const bool readPredictedField = (recvOriginAndVelocity && field->changeHints == 3) ||
				                                (recvVehicleState && field->changeHints == 6);
				MSG_ReadDeltaField(msg, time, from, to, field, 0, predictedFieldsIgnoreXor && readPredictedField);
			}
			else
			{
				MSG_CopyFieldOver(psFields, from, to, i);  // inlined
			}
		}
	}
	else
	{
		// MSG_ReadLastChangedField(msg, numFields + 1), inlined
		const int totalFields = numFields + 1;
		int lc = MSG_ReadBits(msg, totalFields ? 32 - __builtin_clz((unsigned int)totalFields) : 0);
		if (lc > totalFields)
		{
			// MSG_Discard, inlined
			msg->cursize = msg->readcount;
			msg->overflowed = 1;
			msg->splitSize = 0;
			return;
		}
		int lastChanged = -1;
		if (lc > 0)
		{
			--lc;
			int nextChanged;
			do
			{
				nextChanged = lastChanged + MSG_ReadNumFieldsSkipped(msg, 4);  // inlined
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
			} while (nextChanged < lc);
		}
		for (int i = lastChanged + 1; i < numFields; ++i)
			MSG_CopyFieldOver(psFields, from, to, i);  // inlined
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
	while (MSG_ReadBit(msg))
	{
		const int index = MSG_ReadBits(msg, 4);  // inlined, as is the next
		to->ammoNotInClip[index].count = MSG_ReadBits(msg, 10);
	}
	while (MSG_ReadBit(msg))
	{
		const int index = MSG_ReadBits(msg, 4);
		to->ammoInClip[index].count = MSG_ReadBits(msg, 10);
	}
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
