// live/live_twitch.cpp (Store builds): the player's Twitch account
#define T6_SOURCE "live/live_twitch.cpp"
#ifdef T6_STORE

#include <string.h>

#include "live/live_accounts_store.h"
#include "universal/com_tasks_store.h"

void LUI_TwitchUnlinkComplete(ControllerIndex_t controllerIndex, bool error);  // name made up, after its event

// 00699250  live/live_twitch.cpp:238 (inlined)
static inline void LiveTwitch_ClearAccount(ControllerIndex_t controllerIndex)
{
	s_twitch[controllerIndex].xuid = 0;
	s_twitch[controllerIndex].status = 0;
	s_twitch[controllerIndex].retryCount = 0;
	s_twitch[controllerIndex].nextRetryTime = 0;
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
