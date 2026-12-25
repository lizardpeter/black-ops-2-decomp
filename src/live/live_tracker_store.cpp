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
#endif
