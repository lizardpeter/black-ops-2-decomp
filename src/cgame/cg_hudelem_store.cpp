// cgame/cg_hudelem.cpp, Store build: the HUD elements the scripts make. Each comment gives the server's address and line
// and the Store MP's address.
#ifdef T6_STORE
#include "universal/q_shared.h"

union GfxColor
{
	unsigned int packed;
	unsigned char array[4];
};
struct GfxViewInfo;
struct Material;
void RB_DrawWaypoint(const GfxViewInfo *viewInfo, Material *material, GfxColor color, vec3_t &origin, float size,
                     bool flag0, bool flag1, bool flag2);

enum { MAX_WAYPOINTS = 41 };  // descriptive
struct RbWaypoint  // name made up: what the renderer draws of a waypoint, copied from the HUD element
{
	vec3_t origin;
	Material *material;
	GfxColor color;
	float size;
	bool flags[3];  // RB_DrawWaypoint's last three arguments
};
static_assert(sizeof(RbWaypoint) == 0x28, "RbWaypoint");
extern int s_rbWaypointCount[4];
extern RbWaypoint s_rbWaypoints[4][MAX_WAYPOINTS];  // name made up

// cgame/cg_hudelem.cpp's RB_DrawWaypoints (inlined in the server's renderer), 1400F7AC0
void RB_DrawWaypoints_Client(int localClientNum, const GfxViewInfo *viewInfo)
{
	const int count = s_rbWaypointCount[localClientNum];
	for (int i = 0; i < count; ++i)
	{
		RbWaypoint &w = s_rbWaypoints[localClientNum][i];
		RB_DrawWaypoint(viewInfo, w.material, w.color, w.origin, w.size, w.flags[0], w.flags[1], w.flags[2]);
	}
}
#endif
