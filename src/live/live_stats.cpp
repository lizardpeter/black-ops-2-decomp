// live/live_stats.cpp (t6mp_msstore and t6zm_msstore): LiveStats_SetStatChangedInternal, the host-to-client stat-update reader.
//
// Only this function is reconstructed here. The Store inlines its message reads, its session-mode gate (a flag byte
// where the server calls Com_SessionMode_Is*), DDL_SetRawBytes (reconstructed in src/ddl/) and the anti-cheat body
// LiveStats_CheckVsOriginalValues; it calls DDL_GetValue, LiveStats_SecurityErrorDetected and
// LiveStats_StoreOriginalValues as real functions (named in records/names.tsv). records/bugs.tsv B0148: the field
// size is bounded only against the bytes left in the message, not against tmpData; the enhanced build adds the bound.
#define T6_ASSERT_FILE "c:\\t6\\code\\src\\live\\live_stats.cpp"
#define T6_SOURCE "live/live_stats.cpp"

#ifdef T6_STORE

#include <stdlib.h>
#include <string.h>

#include "ddl/ddl.h"
#include "universal/dvar.h"

enum ControllerIndex_t : int;
enum statsLocation : int
{
	STATS_LOCATION_NORMAL = 0,
};
struct ddlState_t;
union ddlValue_t;

// The stat-delta row the anti-cheat loop walks (Store stride 0x48). Only the fields the loop reads are named; the
// rest is padded. The loop's field pointer runs &s_statDeltas[0] + 0x18 .. end.
struct statsDeltaRow_t
{
	unsigned char ddlState[0x18];   // searchState (ddlState_t, widened on x64)
	int result;                     // 0x18: DDL_GetValue's output slot / error code
	unsigned char mid[0x1C - 0x4];  // 0x1C..0x34
	int reportMin;                  // 0x34
	int reportMax;                  // 0x38
	unsigned char pad2[0x3C - 0x3C];
	bool isValid;                   // 0x3C
	bool isValueValid;              // 0x3D
	unsigned char tail[0x48 - 0x3E];
};

extern "C" int LiveStats_CanPerformStatOperation(ControllerIndex_t controllerIndex);
extern bool LiveStorage_VerifyStatsPresent(ControllerIndex_t controllerIndex, statsLocation location,
                                           const char *file, const char *func, int line);
extern unsigned char *LiveStorage_GetStatsBufferWithCaller(ControllerIndex_t controllerIndex, const char *file,
                                                           const char *func, int line, statsLocation location,
                                                           bool create);
extern int DDL_GetValue(ddlState_t *searchState, ddlValue_t *result, unsigned char *buffer);
extern void LiveStats_SecurityErrorDetected(ControllerIndex_t controllerIndex);
extern void LiveStats_StoreOriginalValues(ControllerIndex_t controllerIndex, unsigned char *buffer);
extern "C" void MSG_InitHuffman();

extern int msgInit __asm__("t6s@qcommon/msg.cpp@@msgInit");
extern statsDeltaRow_t s_statDeltas[64];
#ifdef T6_STORE_ZM
extern "C" unsigned char s_liveStatsSessionFlagsA;  // 143ED62A4: bit 0x20 must be clear
extern "C" unsigned char s_liveStatsSessionFlagsB;  // 143ED7A94: bit 0x04 must be set
#else
extern "C" unsigned char s_liveStatsSessionFlags;   // 143ED9A14: bit 0x04 set, bit 0x08 clear
#endif
extern const dvar_t *live_disablestatsupload;

// The Store reads a dvar's bool inline: a bool dvar's byte, else the virtual getter. (Same shape as cl_parse.cpp.)
static bool StoreDvarBool(const dvar_t *dvar)
{
	if (!dvar)
		return false;
	if (dvar->type == DVAR_TYPE_BOOL)
		return dvar->current.enabled;
	return atoi(dvar->current.string) != 0;
}

// Returns false when the online-stats gate says to stop (the inlined VerifyStatsPresent / dvar check the Store runs
// before the read loop and again before the anti-cheat pass).
static bool StatsGateOpen(ControllerIndex_t controllerIndex, const char *func, int line)
{
	if (LiveStorage_VerifyStatsPresent(controllerIndex, STATS_LOCATION_NORMAL, T6_ASSERT_FILE, func, line))
		return true;
	return !StoreDvarBool(live_disablestatsupload);
}

// 140591C60  live/live_stats.cpp  (server 008DFB30)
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

	unsigned char *buffer = LiveStorage_GetStatsBufferWithCaller(
		controllerIndex, T6_ASSERT_FILE, "LiveStats_SetStatChangedInternal", 0x556, STATS_LOCATION_NORMAL, true);
	if (!buffer)
		return;
	if (!msgInit)
		MSG_InitHuffman();

	unsigned char tmpData[0x3D];
	int readcount = 0;
	for (;;)
	{
		if (readcount + 2 > msgLen)
			break;  // can't read the field id; the size read below would fail too
		// the field id, read through _BigShort (1441C4FA8), which this build sets to ShortNoSwap: a little-endian word.
		const int fieldId = statsMsg[readcount] | (statsMsg[readcount + 1] << 8);
		readcount += 2;
		if (readcount >= msgLen)
			break;
		const int size = statsMsg[readcount++];
		if (size < 1 || size > msgLen - readcount)
			break;
		memcpy(tmpData, statsMsg + readcount, size);  // B0148: size is not bounded against sizeof(tmpData)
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
			// the inlined LiveStats_CheckVsOriginalValues
			if (!StatsGateOpen(controllerIndex, "LiveStats_CheckVsOriginalValues", 0x12d2))
				return;
			unsigned char *check = LiveStorage_GetStatsBufferWithCaller(
				controllerIndex, T6_ASSERT_FILE, "LiveStats_CheckVsOriginalValues", 0x12b5, STATS_LOCATION_NORMAL,
				true);
			if (!check)
				return;
			for (int i = 0; i < 64; ++i)
			{
				statsDeltaRow_t *row = &s_statDeltas[i];
				if (row->isValid && row->isValueValid)
				{
					ddlValue_t *result = (ddlValue_t *)&row->result;
					if (DDL_GetValue((ddlState_t *)row->ddlState, result, check))
					{
						const int delta = row->result;  // vs original; the delta bound check (inlined CheckValidDelta)
						const bool ok = delta == 0
							|| ((row->reportMin == 0 || row->reportMin < delta)
							    && (row->reportMax == 0 || delta < row->reportMax));
						if (!ok)
							LiveStats_SecurityErrorDetected(controllerIndex);
					}
				}
			}
			LiveStats_StoreOriginalValues(controllerIndex, check);
			return;
		}
	}
}

#endif
