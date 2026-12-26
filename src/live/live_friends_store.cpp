// live/live_friends.cpp (Store builds): the one list of friends the menus show
#define T6_SOURCE "live/live_friends.cpp"
#ifdef T6_STORE

#include <stdlib.h>
#include <string.h>

#include "qcommon/qcommon.h"

enum { MAX_FRIENDS = 100, FRIEND_STATUS_NONE = 8 };  // names made up

struct FriendInfo  // only what is used here is named
{
	int status;
	unsigned char unknown4[0xE8 - 4];
};
struct FriendsList  // name made up
{
	FriendInfo friends[MAX_FRIENDS];
	int count;
	unsigned char unknown5AA4[4];
};
static_assert(sizeof(FriendsList) == 0x5AA8, "FriendsList");
struct UnifiedFriendsList  // name made up
{
	FriendInfo *friends[MAX_FRIENDS];
	int count;
	int flags;  // bit 0: there is a list to take them from
};
static_assert(sizeof(UnifiedFriendsList) == 0x328, "UnifiedFriendsList");
extern "C" FriendsList s_xfriends[];           // by controller
extern UnifiedFriendsList s_unifiedFriends[];  // by controller

int SortStatusFriendsUnifiedFunc(const void *a, const void *b);
int SortNameFriendsUnifiedFunc(const void *a, const void *b);  // name made up

static inline FriendInfo *Friends_GetFriendInfoByIndex(ControllerIndex_t controllerIndex, int index)
{
	return index < s_xfriends[controllerIndex].count ? &s_xfriends[controllerIndex].friends[index] : nullptr;
}

// 008D0C20  live/live_friends.cpp:357 (140583230)
void FriendsUnified_UpdateList(ControllerIndex_t controllerIndex)
{
	UnifiedFriendsList *list = &s_unifiedFriends[controllerIndex];
	memset(list->friends, 0, sizeof(list->friends));
	list->count = 0;
	if (!(list->flags & 1))
		return;
	list->count = s_xfriends[controllerIndex].count;
	for (int i = 0; i < list->count; ++i)
		list->friends[i] = Friends_GetFriendInfoByIndex(controllerIndex, i);
}

static inline int FriendsUnified_GetStatus(const FriendInfo *friendInfo)  // name made up
{
	return friendInfo ? friendInfo->status : FRIEND_STATUS_NONE;
}

// 008D0B20  live/live_friends.cpp:318 (140583140): by status, and those of one status by name
void FriendsUnified_SortList(ControllerIndex_t controllerIndex)
{
	UnifiedFriendsList *list = &s_unifiedFriends[controllerIndex];
	qsort(list->friends, list->count, sizeof(list->friends[0]), SortStatusFriendsUnifiedFunc);
	const int count = list->count;
	int first = 0;
	int status = FriendsUnified_GetStatus(list->friends[0]);
	for (int i = 1; i < count; ++i)
	{
		const int nextStatus = FriendsUnified_GetStatus(list->friends[i]);
		if (status != nextStatus)
		{
			qsort(&list->friends[first], i - first, sizeof(list->friends[0]), SortNameFriendsUnifiedFunc);
			first = i;
			status = nextStatus;
		}
	}
	qsort(&list->friends[first], count - first, sizeof(list->friends[0]), SortNameFriendsUnifiedFunc);
}
#endif
