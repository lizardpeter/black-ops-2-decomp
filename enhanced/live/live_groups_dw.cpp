// live/live_groups_dw.cpp, enhanced (P0111, B0159; Store MP and ZM)
//
// A player count for a group past the table is left out: the original writes it wherever the server's 32-bit ID leads.
// The number of answers is held to the array's size too, whatever the task says (P0112 does the same at the source).
#define T6_SOURCE "live/live_groups_dw.cpp"

#ifdef T6_STORE

#include <string.h>

#include "live/live_groups.h"

bool LiveGroups_GetGroupCountsComplete(TaskRecord *task)
{
	memset(s_groupCounts, 0, sizeof(s_groupCounts));
	for (unsigned i = 0; i < task->remoteTask->numResults && i < MAX_GROUPS; ++i)
		if (s_bdGroupCounts[i].groupID < MAX_GROUPS)
			s_groupCounts[s_bdGroupCounts[i].groupID] = s_bdGroupCounts[i].count;
	s_groupCountsFetched = true;
	return true;
}

#endif
