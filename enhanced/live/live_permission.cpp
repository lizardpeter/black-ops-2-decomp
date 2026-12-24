// enhanced/live/live_permission.cpp (P0184; Store MP 14034E270, ZM 14034EA20): may this player talk to that one?
//
// The original asks Xbox's privacy service (XblPrivacyCheckPermissionAsync, permission 1002, communicate by voice)
// and keeps the answer for 15 seconds. The voice chat asks it, and so does an invitation that arrives, which is
// dropped without a word when the answer is no. There is no Xbox user in the enhanced build, so it always was no.
// Between players of the online server it is yes; the game's own list of blocked players still holds, and it still
// takes invitations from friends alone. Without a server the answer stays no.
#ifdef T6_STORE
#include "enhanced/online_service.h"

extern "C" bool Live_MayCommunicateWith(const unsigned long long *userId)
{
	return *userId && OnlineService_Active();
}
#endif
