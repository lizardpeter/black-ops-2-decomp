// game/linkto.cpp, Store build: entities and players linked to a tag of another. Each comment gives the server's address
// and the Store MP's.
#define T6_SOURCE "game/linkto.cpp"
#ifdef T6_STORE
#include "game_mp/g_local_mp.h"

void G_CalcTagParentAxis(gentity_t *ent, vec3_t *const parentAxis);
void AxisToAngles(const vec3_t *const axis, vec3_t &angles);
void G_UpdateViewAngleClamp(gclient_t *client, const vec3_t &worldAnglesCenter);

// 00678F30  game/linkto.cpp:892 (14033A770)
void G_InitPlayerLinkAngles(gentity_t *ent)
{
	vec3_t parentAxis[4];
	G_CalcTagParentAxis(ent, parentAxis);
	gclient_t *client = ent->client;
	vec3_t relativeAxis[3] = {parentAxis[0], parentAxis[1], parentAxis[2]};
	if (client->link_useTagAnglesForViewAngles)
	{
		AxisToAngles(relativeAxis, client->ps.linkAngles);
		G_UpdateViewAngleClamp(ent->client, ent->client->ps.linkAngles);
	}
	else
	{
		client->ps.linkAngles.x = 0.0f;
		client->ps.linkAngles.y = 0.0f;
		client->ps.linkAngles.z = 0.0f;
		vec3_t worldAngles;
		AxisToAngles(relativeAxis, worldAngles);
		G_UpdateViewAngleClamp(ent->client, worldAngles);
	}
}
#endif
