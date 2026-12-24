// live/live_stats.cpp, enhanced (P0067, B0148; Store MP and ZM): LiveStats_SetStatChangedInternal bounds the per-field size against
// tmpData before the copy.
//
// The faithful reader (src/live/live_stats.cpp) copies a one-byte field size into a 0x3D-byte stack buffer, checking
// the size only against the bytes left in the message, never against sizeof(tmpData). A peer's stat-sync message with
// a field size of 0x3E..0xFF overruns the stack. The override adds the missing bound: a field larger than the buffer
// is treated as corruption, exactly as the original already treats a field larger than the remaining message (the
// loop stops). Everything else is the faithful code.
#define T6_ASSERT_FILE "c:\\t6\\code\\src\\live\\live_stats.cpp"
#define T6_SOURCE "live/live_stats.cpp"

#ifdef T6_STORE

#include <stdlib.h>
#include <string.h>

#include "ddl/ddl.h"
#include "live/live_stats_store.h"
#include "universal/dvar.h"

int LiveStats_CanPerformStatOperation(ControllerIndex_t controllerIndex);
extern void LiveStats_SecurityErrorDetected(ControllerIndex_t controllerIndex);
extern void LiveStats_StoreOriginalValues(ControllerIndex_t controllerIndex, unsigned char *buffer);
extern "C" void MSG_InitHuffman();

extern int msgInit __asm__("t6s@qcommon/msg.cpp@@msgInit");
#ifdef T6_STORE_ZM
extern "C" unsigned char s_liveStatsSessionFlagsA;  // 143ED62A4: bit 0x20 must be clear
extern "C" unsigned char s_liveStatsSessionFlagsB;  // 143ED7A94: bit 0x04 must be set
#else
extern "C" unsigned char s_liveStatsSessionFlags;   // 143ED9A14: bit 0x04 set, bit 0x08 clear
#endif

static bool StatsGateOpen(ControllerIndex_t controllerIndex, const char *func, int line)
{
	if (LiveStorage_VerifyStatsPresent(controllerIndex, STATS_LOCATION_NORMAL, T6_ASSERT_FILE, func, line))
		return true;
	return !Store_DvarGetBool(tu8_nullStatsBuffer);
}

// 008D79C0  live/live_stats.cpp:4763 (inlined): whether a stat changed by no more than its limits
static bool LiveStats_CheckValidDelta(const statsDelta_t *range, int delta)
{
	if (!delta)
		return true;
	return (!range->minDelta || range->minDelta < delta) && (!range->maxDelta || delta < range->maxDelta);
}

void LiveStats_SetStatChangedInternal(ControllerIndex_t controllerIndex, unsigned char *statsMsg, int msgLen,
                                      int isMoreComing)
{
	if (!LiveStats_CanPerformStatOperation(controllerIndex))
		return;
#ifdef T6_STORE_ZM
	if ((s_liveStatsSessionFlagsA & 0x20) || !(s_liveStatsSessionFlagsB & 4))
		return;
#else
	const unsigned char flags = s_liveStatsSessionFlags;
	if (!(flags & 4) || (flags & 8))
		return;
#endif
	if (!StatsGateOpen(controllerIndex, "LiveStats_SetStatChangedInternal", 0x563))
		return;

	unsigned char *buffer = LiveStorage_GetStatsBufferWithCaller(controllerIndex, STATS_LOCATION_NORMAL, true);
	if (!buffer)
		return;
	if (!msgInit)
		MSG_InitHuffman();

	unsigned char tmpData[0x3D];
	int readcount = 0;
	for (;;)
	{
		if (readcount + 2 > msgLen)
			break;
		const int fieldId = statsMsg[readcount] | (statsMsg[readcount + 1] << 8);
		readcount += 2;
		if (readcount >= msgLen)
			break;
		const int size = statsMsg[readcount++];
		// B0148: a field larger than tmpData is rejected here, as corruption, before the copy. The original checks
		// the size only against the bytes left in the message.
		if (size < 1 || size > msgLen - readcount || size > (int)sizeof(tmpData))
			break;
		memcpy(tmpData, statsMsg + readcount, size);
		readcount += size;
		// DDL_SetRawBytes, as the Store inlines it: write each byte as 8 bits at the field's bit offset, then mark dirty.
		int bit = fieldId * 8;
		for (int k = 0; k < size; ++k)
		{
			DDL_Buffer_WriteBits(buffer, bit, 8, tmpData[k]);
			bit += 8;
		}
		buffer[8] |= 1;
		if (readcount >= msgLen)
		{
			if (isMoreComing != 0)
				return;
			if (!StatsGateOpen(controllerIndex, "LiveStats_CheckVsOriginalValues", 0x12d2))
				return;
			unsigned char *check = LiveStorage_GetStatsBufferWithCaller(controllerIndex, STATS_LOCATION_NORMAL, true);
			if (!check)
				return;
			for (int i = 0; i < MAX_STATS_DELTAS; ++i)
			{
				statsDeltaRow_t *row = &s_statDeltas[i];
				ddlValue_t result;
				if (row->isValid && row->isValueValid && DDL_GetValue(&row->searchState, &result, check) &&
				    !LiveStats_CheckValidDelta(&row->dropDelta, result.intValue - row->oldValue[controllerIndex]))
					LiveStats_SecurityErrorDetected(controllerIndex);
			}
			LiveStats_StoreOriginalValues(controllerIndex, check);
			return;
		}
	}
}

#endif
