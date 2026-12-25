// live/live_twitch.cpp (Store builds): the player's Twitch account
#define T6_SOURCE "live/live_twitch.cpp"
#ifdef T6_STORE

#include <string.h>

#include "universal/com_tasks_store.h"

struct twitchUser_t  // name made up
{
	unsigned long long xuid;
	unsigned char unknown8[0x18 - 8];
	char account[0x502];  // m_token[1025], m_username[257]
	unsigned char unknown51A[0x520 - 0x51A];
	bool registered;  // these three: the server has status, retryCount and nextRetryTime
	unsigned char unknown521[7];
	int status;
	unsigned char unknown52C[4];
};
static_assert(sizeof(twitchUser_t) == 0x530, "twitchUser_t");
extern twitchUser_t s_twitch[1];

void LUI_TwitchUnlinkComplete(ControllerIndex_t controllerIndex, bool error);  // name made up, after its event

// 00699250  live/live_twitch.cpp:238 (inlined)
static inline void LiveTwitch_ClearAccount(ControllerIndex_t controllerIndex)
{
	s_twitch[controllerIndex].xuid = 0;
	memset(&s_twitch[controllerIndex].registered, 0, 8);
	s_twitch[controllerIndex].status = 0;
	memset(s_twitch[controllerIndex].account, 0, sizeof(s_twitch[controllerIndex].account));
}

// 00699480  live/live_twitch.cpp:372 (140363810)
bool LiveTwitch_UnregisterAccountSuccess(TaskRecord *task)
{
	if (!task)
		return false;
	LiveTwitch_ClearAccount(task->controllerIndex);
	LUI_TwitchUnlinkComplete(task->controllerIndex, false);
	return true;
}
#endif
