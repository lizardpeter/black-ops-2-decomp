#pragma once
// live/live_groups_dw.cpp's data (Store): the player counts per group.
#include "universal/com_tasks_store.h"

constexpr unsigned MAX_GROUPS = 1024;

// bdGroupCount: a task result
struct GroupCount
{
	void *vtable;
	unsigned groupID;
	unsigned count;
};

static_assert(sizeof(GroupCount) == 0x10);

extern GroupCount s_bdGroupCounts[MAX_GROUPS] __asm__("t6s@live/live_groups_dw.cpp@@s_bdGroupCounts");
extern unsigned s_groupCounts[MAX_GROUPS] __asm__("t6s@live/live_groups_dw.cpp@@s_groupCounts");
extern bool s_groupCountsFetched __asm__("t6s@live/live_groups_dw.cpp@@s_groupCountsFetched");

bool LiveGroups_GetGroupCountsComplete(TaskRecord *task);
