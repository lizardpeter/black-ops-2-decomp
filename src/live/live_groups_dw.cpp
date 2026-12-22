// live/live_groups_dw.cpp (t6mp_msstore and t6zm_msstore)
//
// How many players are in each group ("online", one per playlist and so on), as the online service answers. So far only
// what runs when the answer is in. B0159: the group IDs are the server's and aren't checked.
#define T6_SOURCE "live/live_groups_dw.cpp"

#ifdef T6_STORE

#include <string.h>

#include "live/live_groups.h"

bool LiveGroups_GetGroupCountsComplete(TaskRecord *task)
{
	memset(s_groupCounts, 0, sizeof(s_groupCounts));
	for (unsigned i = 0; i < task->remoteTask->numResults; ++i)
		s_groupCounts[s_bdGroupCounts[i].groupID] = s_bdGroupCounts[i].count;
	s_groupCountsFetched = true;
	return true;
}

#endif
