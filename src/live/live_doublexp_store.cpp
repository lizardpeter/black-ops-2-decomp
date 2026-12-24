// live/live_doublexp.cpp (Store builds)
#define T6_SOURCE "live/live_doublexp.cpp"
#ifdef T6_STORE

#include "live/live_user_store.h"

int Live_IsAnyUserInGame();
void Live_DoubleXPSetGroupMaskForController(ControllerIndex_t controllerIndex, bool includeKeyArchive);
extern bool s_doubleXPContentPacksChecked[4];  // name made up: s_doubleXPData.contentPacksChecked

// 0068EE40  live/live_doublexp.cpp:222 (140353DC0)
void Live_DoubleXPUpdateMapPackInfoCmd()
{
	if (!Live_IsAnyUserInGame() && Live_IsUserSignedInToDemonware(CONTROLLER_INDEX_0) &&
	    !s_doubleXPContentPacksChecked[CONTROLLER_INDEX_0])
		Live_DoubleXPSetGroupMaskForController(CONTROLLER_INDEX_0, false);
}
#endif
