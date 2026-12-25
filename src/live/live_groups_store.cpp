// live/live_groups_dw.cpp (Store builds): which group a path names
#define T6_SOURCE "live/live_groups_dw.cpp"
#ifdef T6_STORE

#include <stdlib.h>
#include <string.h>

#include "live/live_groups.h"
#include "universal/q_shared.h"

extern GroupSet s_groupSets[];
extern int s_groupSetCount;

// 008D16C0  live/live_groups_dw.cpp:503 (140585580): "set" or "set/group", the group by its name, or by its number in a
// set without names. A number one past the last is taken (B0464), and one below 0.
bool LiveGroups_GetGroupID(const char *path, int *offset, GroupSet **groupSet)
{
	const char *groupName = nullptr;
	const char *slash = strchr(path, '/');
	int length;
	if (slash)
	{
		length = (int)(slash - path);
		if (slash[1])
			groupName = slash + 1;
	}
	else
		length = (int)strlen(path);
	for (int i = 0; i < s_groupSetCount; ++i)
	{
		if (length != (int)strlen(s_groupSets[i].name) || I_strnicmp(path, s_groupSets[i].name, length) != 0)
			continue;
		*groupSet = &s_groupSets[i];
		if (!groupName)
		{
			*offset = -1;
			return true;
		}
		if (s_groupSets[i].groupNames)
		{
			for (int j = 0; j < s_groupSets[i].capacity; ++j)
			{
				if (I_stricmp(groupName, s_groupSets[i].groupNames[j]) == 0)
				{
					*offset = j;
					return true;
				}
			}
			return false;
		}
		*offset = atoi(groupName);
		return *offset <= (*groupSet)->capacity;
	}
	return false;
}
#endif
