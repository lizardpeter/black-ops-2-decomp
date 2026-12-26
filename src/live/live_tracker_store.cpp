// live/live_tracker.cpp (Store builds): counts kept for the online service's statistics, by the columns of
// mp/trackercolumns.csv
#define T6_SOURCE "live/live_tracker.cpp"
#ifdef T6_STORE

#include <stdlib.h>

#include "live/live_user_store.h"
#include "universal/com_stringtable_store.h"

enum { TRACKER_MAX_COLS = 200 };
extern const StringTable *s_trackerColumns;  // CORE_TABLE_TRACKER_COLUMNS

int LiveTracker_WriteByID(int col, unsigned long long entityID, int val);

// 008ECCD0  live/live_tracker.cpp:230 (1405B06A0)
int LiveTracker_WriteByName(const char *colName, unsigned long long entityID, int val)
{
	if (!s_trackerColumns)
		StringTable_GetAsset("mp/trackercolumns.csv", &s_trackerColumns);
	const StringTable *table = s_trackerColumns;
	if (!table)
		return 0;
	const char *cell = StringTable_Lookup(table, 1, colName, 0);
	if (!*cell)
		return 0;
	const int col = atoi(cell);
	if ((unsigned int)col >= TRACKER_MAX_COLS)
		return 0;
	return LiveTracker_WriteByID(col, entityID, val);
}

// 008ECDF0  live/live_tracker.cpp:266 (1405B0760): 1 too when nobody is signed in. The Store's callers
// all pass 1, and it no longer reads the value.
int LiveTracker_WriteForAllLocalUsers(int col, int)
{
	int result = 1;
	if (Live_IsUserSignedInToDemonware(CONTROLLER_INDEX_0) && !LiveTracker_WriteByID(col, s_winUserData[CONTROLLER_INDEX_0].xuid, 1))
		result = 0;
	return result;
}

enum { TRACKER_QUEUE_SIZE = 96 };
enum trackerColType_e
{
	TRACKER_COLTYPE_INVALID = -1,
	TRACKER_COLTYPE_AUTOTIMESTAMP = 0,  // the names of the values are made up, but this one
	TRACKER_COLTYPE_SET = 1,
	TRACKER_COLTYPE_ADD = 2,
	TRACKER_COLTYPE_MAX = 3,
};
struct trackerItem_s
{
	short col;
	unsigned long long ent;
	int val;
	int writeType;
};
static_assert(sizeof(trackerItem_s) == 0x18, "trackerItem_s");
struct trackerQueue_s
{
	trackerItem_s items[TRACKER_QUEUE_SIZE];
	bool pending;  // these two names made up
	int pendingSince;
};
extern trackerQueue_s s_trackerQueue;
char *va(const char *format, ...);
int Sys_Milliseconds();

static inline const StringTable *LiveTracker_GetColumns()  // name made up: written out at each use
{
	if (!s_trackerColumns)
		StringTable_GetAsset("mp/trackercolumns.csv", &s_trackerColumns);
	return s_trackerColumns;
}

// 008EC8F0  live/live_tracker.cpp:70 (1405B03B0)
trackerColType_e LiveTracker_GetColType(int col)
{
	const StringTable *table = LiveTracker_GetColumns();
	if (!table)
		return TRACKER_COLTYPE_INVALID;
	const char *cell = StringTable_Lookup(table, 0, va("%d", col), 2);
	if (!*cell)
		return TRACKER_COLTYPE_INVALID;
	const int type = atoi(cell);
	return (unsigned int)type < 4 ? (trackerColType_e)type : TRACKER_COLTYPE_INVALID;
}

// 008EC970  live/live_tracker.cpp:98 (1405B0450)
int LiveTracker_SetItem(int queuePos, int col, unsigned long long entityID, int val)
{
	if ((unsigned int)col >= TRACKER_MAX_COLS || (unsigned int)queuePos >= TRACKER_QUEUE_SIZE)
		return 0;
	const trackerColType_e type = LiveTracker_GetColType(col);
	if (type == TRACKER_COLTYPE_INVALID)
		return 0;
	trackerItem_s *item = &s_trackerQueue.items[queuePos];
	switch (type)
	{
	case TRACKER_COLTYPE_ADD:
		item->val += val;
		item->writeType = 2;
		break;
	case TRACKER_COLTYPE_MAX:
		item->writeType = 3;
		if (val > item->val)
			item->val = val;
		break;
	default:
		item->writeType = 1;
		item->val = val;
		break;
	}
	item->col = (short)col;
	item->ent = entityID;
	if (!s_trackerQueue.pending)
		s_trackerQueue.pendingSince = Sys_Milliseconds();
	s_trackerQueue.pending = true;
	return 1;
}

// 008ECB10  live/live_tracker.cpp:145 (1405B0550)
int LiveTracker_GetColumnByName(const char *name)
{
	const StringTable *table = LiveTracker_GetColumns();
	if (!table)
		return -1;
	const char *cell = StringTable_Lookup(table, 1, name, 0);
	if (!*cell)
		return -1;
	const int col = atoi(cell);
	return (unsigned int)col < TRACKER_MAX_COLS ? col : -1;
}

// 008ECBD0  live/live_tracker.cpp:175 (1405B05E0): over the same column's earlier value, else in the first free place
int LiveTracker_WriteByID(int col, unsigned long long entityID, int val)
{
	if (!entityID)
		return 0;
	int freeLoc = -1;
	int result = 0;
	for (int i = 0; i < TRACKER_QUEUE_SIZE; ++i)
	{
		const trackerItem_s &item = s_trackerQueue.items[i];
		if (item.ent == entityID && item.col == col)
		{
			result = LiveTracker_SetItem(i, col, entityID, val);
			break;
		}
		if (freeLoc == -1 && !item.ent)
			freeLoc = i;
	}
	if (!result)
	{
		if (freeLoc == -1)
			return 0;
		result = LiveTracker_SetItem(freeLoc, col, entityID, val);
		if (!result)
			return 0;
	}
	if (col < TRACKER_MAX_COLS - 1)
		LiveTracker_GetColType(col + 1);  // the server reports a time stamp's column after it
	return result;
}
#endif
