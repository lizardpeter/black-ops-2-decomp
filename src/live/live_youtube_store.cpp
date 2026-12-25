// live/live_youtube.cpp (Store builds): the player's YouTube account
#define T6_SOURCE "live/live_youtube.cpp"
#ifdef T6_STORE

#include <string.h>

#include "universal/com_tasks_store.h"

struct youTubeUser_t  // name made up; only what is used here is named
{
	unsigned long long xuid;
	int status;
	int retryCount;
	unsigned char token;  // the account's name follows
	unsigned char unknown11[0x18E0 - 0x11];
	bool registered;
	unsigned char unknown18E1[7];
};
static_assert(sizeof(youTubeUser_t) == 0x18E8, "youTubeUser_t");
extern youTubeUser_t s_youTube[1];

void LUI_YouTubeUnlinkComplete(ControllerIndex_t controllerIndex, bool error);  // name made up, after its event

// 0069A510  live/live_youtube.cpp:88 (inlined)
static inline void LiveYouTube_ClearAccount(ControllerIndex_t controllerIndex)
{
	s_youTube[controllerIndex].xuid = 0;
	s_youTube[controllerIndex].status = 0;
	memset(&s_youTube[controllerIndex].token, 0, 8);
	s_youTube[controllerIndex].registered = false;
}

// 0069AA80  live/live_youtube.cpp:384 (140366120)
bool LiveYouTube_UnregisterAccountSuccess(TaskRecord *task)
{
	if (task)
		LiveYouTube_ClearAccount(task->controllerIndex);
	LUI_YouTubeUnlinkComplete(task->controllerIndex, false);
	return true;
}
#endif
