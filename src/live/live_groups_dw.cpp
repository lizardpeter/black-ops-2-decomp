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

// 008D1BF0  live/live_groups_dw.cpp:717 (140585CB0): "set/group", or a whole set's
unsigned int LiveGroups_GetCount(const char *path)
{
	int offset;
	GroupSet *gs = nullptr;
	if (!LiveGroups_GetGroupID(path, &offset, &gs))
		return 0;
	s_touchedCounts = true;
	if (offset >= 0)
		return s_groupCounts[gs->start + offset];
	unsigned int count = 0;
	for (int i = 0; i < gs->capacity; ++i)
		count += s_groupCounts[gs->start + i];
	return count;
}
#endif
