// enhanced/live/live_friends.cpp (P0182; Store MP 140583DA0, ZM 140585460): the friends list from the online server.
//
// The original asks Xbox's social service for the player's friends, at most every 15 seconds, and fills the menus'
// table from the answer. There is no Xbox user in the enhanced build, so the list was always empty. Here the online
// server answers (online_account.cpp): the players that online_friends names, or with "*", the default, those on it.
// What follows is the original's own: a friend's presence comes from the rich presence service (0x44), which the
// server answers too, the list is sorted and the menus are told. Without a server the list stays empty.
#ifdef T6_STORE
#include "enhanced/online_service.h"

#include <string.h>

struct LiveGDKFriendProfile
{
	unsigned long long xuid;
	char gamertag[0x64 - 8];
	int state;  // 1 online, 2 away, 3 busy, 0 offline
	unsigned titleId;
	unsigned char unknown6C[0xA0 - 0x6C];
	bool playing;  // titleId is what the friend plays now
};
static_assert(sizeof(LiveGDKFriendProfile) == 0xA8);

struct FriendInfo
{
	int status;
	unsigned long long xuid;
	char name[16];
	char presence[128];
	unsigned char sessionInfo[0x40];
	int timeInviteReceived;
	bool hasInvite;
};
static_assert(sizeof(FriendInfo) == 0xE8);

constexpr int maxFriends = 100;
struct FriendsGlob
{
	FriendInfo friends[maxFriends];
	int count;
};
static_assert(sizeof(FriendsGlob) == 0x5AA8);

extern "C"
{
extern FriendsGlob s_xfriends;  // one for each controller
extern unsigned s_gdkTitleId;
bool LiveFriends_FromProfile(const LiveGDKFriendProfile *, FriendInfo *);
void LiveFriends_SetPresenceText(int controllerIndex, FriendInfo *);
void FriendsUnified_UpdateList(int controllerIndex);
void FriendsUnified_SortList(int controllerIndex);
void LiveFriends_NotifyMenus(int controllerIndex);
}

extern "C" bool Live_UpdateFriendsList(int controllerIndex)
{
	static OnlineFriend friends[maxFriends];  // (the menus' thread alone comes here)
	const int count = controllerIndex ? -1 : OnlineAccount_Friends(friends, maxFriends);
	if (count < 0)
		return true;
	FriendsGlob &list = s_xfriends;
	for (int i = 0; i < count; ++i)
	{
		LiveGDKFriendProfile profile{};
		profile.xuid = friends[i].userId;
		memcpy(profile.gamertag, friends[i].name, sizeof(friends[i].name));
		profile.state = friends[i].online;
		profile.playing = friends[i].online && friends[i].title == onlineTitle;
		profile.titleId = s_gdkTitleId;
		LiveFriends_FromProfile(&profile, &list.friends[i]);
		LiveFriends_SetPresenceText(controllerIndex, &list.friends[i]);
	}
	if (count < list.count)
		memset(&list.friends[count], 0, (list.count - count) * sizeof(FriendInfo));
	list.count = count;
	FriendsUnified_UpdateList(controllerIndex);
	if (count)
		FriendsUnified_SortList(controllerIndex);
	LiveFriends_NotifyMenus(controllerIndex);
	return true;
}

// For the friends' leaderboards (live_leaderboard_dw.cpp): their user IDs
extern "C" int LiveFriends_List(unsigned long long *ids, int most)
{
	int count = 0;
	for (; count < s_xfriends.count && count < most; ++count)
		ids[count] = s_xfriends.friends[count].xuid;
	return count;
}
#endif
