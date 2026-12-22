#pragma once
// live/live_groups_dw.cpp's data (Store): the player counts per group.
#include "demonware/bd_remote_task.h"

constexpr unsigned MAX_GROUPS = 1024;

// The PDB has only the server's 32-bit layout; of the Store's only what is used here is named.
struct TaskRecord
{
	unsigned char beforeRemoteTask[0x38];
	RemoteTask *remoteTask;
};

// bdGroupCount: a task result
struct GroupCount
{
	void *vtable;
	unsigned groupID;
	unsigned count;
};

static_assert(__builtin_offsetof(TaskRecord, remoteTask) == 0x38);
static_assert(sizeof(GroupCount) == 0x10);

extern GroupCount s_bdGroupCounts[MAX_GROUPS] __asm__("t6s@live/live_groups_dw.cpp@@s_bdGroupCounts");
extern unsigned s_groupCounts[MAX_GROUPS] __asm__("t6s@live/live_groups_dw.cpp@@s_groupCounts");
extern bool s_groupCountsFetched __asm__("t6s@live/live_groups_dw.cpp@@s_groupCountsFetched");

bool LiveGroups_GetGroupCountsComplete(TaskRecord *task);
