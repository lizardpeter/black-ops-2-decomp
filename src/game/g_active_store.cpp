// game/g_active.cpp (CoDMPServer_PC: g_active.obj)
//
// What the clients' commands do on the server. So far a spectator's, Store builds.
#ifdef T6_STORE

#include "bgame/bg_pmove_store.h"
#include "server/server.h"
#include "t6_static.h"
#include <string.h>

T6_GLOBAL pmove_t g_pmove[18];
extern server_t sv;

void CM_UnlinkEntity(svEntity_s *ent);
void StopFollowing(gentity_t *ent);
int Cmd_FollowCycle_f(gentity_t *ent, int dir);

enum
{
	// usercmd_s.button_bits as bitarray numbers them; the names are descriptive, from what a spectator does with them
	SPECTATOR_BUTTON_NEXT = 13,
	SPECTATOR_BUTTON_PREVIOUS = 1,
	SPECTATOR_BUTTON_STOP = 2,

	NO_SPECTATE_FREE = 0x400,  // gclient_t.noSpectate: may not fly about (name descriptive)
	POF_FOLLOW = 0x2,          // playerState_s.otherFlags: sees what another player does (name descriptive)

	SPECTATOR_SPEED = 400,
	SPECTATOR_TRACEMASK = 0x800811,
};

// 006EB750  server/sv_game.cpp:121, inlined
static svEntity_s *SV_SvEntityForGentity(const gentity_t *gEnt)
{
	if (gEnt->s.number >= MAX_GENTITIES)
		Com_Error(ERR_DROP, "\x15SV_SvEntityForGentity: bad gEnt %d", gEnt->s.number);
	return &sv.svEntities[gEnt->s.number];
}

// 006FFF50  server/sv_world.cpp:60, inlined
static void SV_UnlinkEntity(gentity_t *gEnt)
{
	svEntity_s *ent = SV_SvEntityForGentity(gEnt);
	gEnt->r.linked = 0;
	CM_UnlinkEntity(ent);
}

// 005AE6C0  g_active.cpp:656 (140259DB0)
void SpectatorThink(gentity_t *ent, usercmd_s *ucmd)
{
	gclient_t *client = ent->client;
	pmove_t *pm = &g_pmove[client->ps.clientNum];
	client->oldbutton_bits = client->button_bits;
	client->button_bits = client->cmd.button_bits;
	for (int i = 0; i < 2; ++i)
		client->button_bitsSinceLastFrame.array[i] |= client->button_bits.array[i] & ~client->oldbutton_bits.array[i];

	if (client->forceSpectatorClient < 0 && !(client->noSpectate & NO_SPECTATE_FREE) && client->spectatorClient >= 0 &&
	    client->button_bits.testBit(SPECTATOR_BUTTON_STOP) != client->oldbutton_bits.testBit(SPECTATOR_BUTTON_STOP))
		StopFollowing(ent);

	if (client->button_bits.testBit(SPECTATOR_BUTTON_NEXT) && !client->oldbutton_bits.testBit(SPECTATOR_BUTTON_NEXT))
		Cmd_FollowCycle_f(ent, 1);
	else if (client->button_bits.testBit(SPECTATOR_BUTTON_PREVIOUS) && !client->oldbutton_bits.testBit(SPECTATOR_BUTTON_PREVIOUS))
		Cmd_FollowCycle_f(ent, -1);

	if (client->ps.otherFlags & POF_FOLLOW)
		return;
	client->ps.pm_type = PM_SPECTATOR;
	client->ps.viewmodelIndex = 0;
	client->ps.speed = client->noSpectate & NO_SPECTATE_FREE ? 0 : SPECTATOR_SPEED;
	memset(static_cast<void *>(pm), 0, __builtin_offsetof(pmove_t, proximity_data));  // what is near stays
	pm->localClientNum = -1;
	pm->ps = &client->ps;
	pm->cmd = *ucmd;
	pm->tracemask = SPECTATOR_TRACEMASK;
	pm->handler = PMOVE_HANDLER_SERVER;
	Pmove(pm);
	ent->currentOrigin = client->ps.origin;
	SV_UnlinkEntity(ent);
}
#endif
