// enhanced/client/cl_upload_stats.cpp (P0190, B0234): CL_UploadStatsForController (1401B35B0), the original's, with the
// leaderboards kept from the same stats (enhanced/live/live_leaderboard_dw.cpp). It runs as the game leaves a match,
// after a finished one and an abandoned one alike; the server's 'n' command, which saves the stats too, comes as a
// player joins.
#if defined(T6_STORE) && !defined(T6_STORE_ZM) && !defined(T6_STORE_SP)
#include "live/live_stats_store.h"
void LiveLeaderboard_UploadPlayerStats(ControllerIndex_t controllerIndex);
#define T6_STATS_UPLOADED(controller) LiveLeaderboard_UploadPlayerStats(controller)
#include "../../src/client/cl_upload_stats_store.cpp"
#endif
