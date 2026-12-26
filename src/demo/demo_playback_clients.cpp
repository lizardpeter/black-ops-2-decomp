// demo/demo_playback.cpp (CoDMPServer_PC: demo_playback.obj), Store playback clients and clip player tags.
#ifdef T6_STORE
#include <string.h>

#include "cgame_mp/cg_local_mp.h"
#include "client/client.h"
#include "demo/demo.h"
#include "live/live_user_store.h"
#include "universal/dvar.h"

extern const dvar_t *demo_client;
bool CG_CanSeeFriendlyHead(LocalClientNum_t localClientNum, const centity_t *cent);

// 0091FDB0  demo/demo_ui.cpp:523, inlined into the Store's playback code. Negative time means any
// connection for this client. The returned index is the position in the footer, not the playerIndex byte.
static int Demo_GetPlayerIndexForClientNum(ClientNum_t clientNum, int serverTime)
{
	for (int i = 0; i < demo.footer.numConnectedPlayers; ++i)
	{
		const demoConnectedPlayers &player = demo.footer.connectedPlayers[i];
		if (player.clientNum == clientNum &&
		    (serverTime < 0 || (player.connectTime <= serverTime && serverTime <= player.disconnectTime)))
			return i;
	}
	return -1;
}

// 0090FE90  Demo_TagPlayer and its callers' duplicate checks, inlined. Neither the visible-player loop nor
// the clip-wide merge rechecks the 30-player capacity at the append (records/bugs.tsv B0852, B0853).
static void Demo_TagPlayer(demoTaggedPlayers *tags, int playerIndex)
{
	for (int i = 0; i < tags->count; ++i)
		if (tags->playerIndex[i] == playerIndex)
			return;
	if (playerIndex >= 0)
		tags->playerIndex[tags->count++] = playerIndex;
}

// 0090FEC0  demo/demo_playback.cpp:287 (MP 1405DF560, ZM 1405DEBD0)
void Demo_TagPlayers(LocalClientNum_t localClientNum, demoTaggedPlayers *taggedPlayers)
{
	if (taggedPlayers->count >= 29)
		return;
	const cg_t *cgameGlob = CG_GetLocalClientGlobals(localClientNum);
	Demo_TagPlayer(taggedPlayers, Demo_GetPlayerIndexForClientNum((ClientNum_t)cgameGlob->clientNum, cgameGlob->time));
	for (int i = 0; i < demo.header.maxClients; ++i)
	{
		const centity_t *cent = CG_GetEntity(localClientNum, i);
		if ((cent->packed_bits[0] & 2) && i != cgameGlob->clientNum && CG_CanSeeFriendlyHead(localClientNum, cent))
			Demo_TagPlayer(taggedPlayers, Demo_GetPlayerIndexForClientNum((ClientNum_t)i, cgameGlob->time));
	}
}

// 00911140  demo/demo_playback.cpp:2812 (MP 1405E24D0, ZM 1405E1C30)
void Demo_PopulateClipPlayerTags()
{
	demoTaggedPlayers *tags = &demo.playback->clipRecordInfo.taggedPlayers;
	memset(tags, 0, sizeof(*tags));
	for (int i = 0; i < demo.playback->segmentCount; ++i)
	{
		const demoTaggedPlayers &segment = demo.playback->segments[i].taggedPlayers;
		for (int j = 0; j < segment.count; ++j)
			Demo_TagPlayer(tags, segment.playerIndex[j]);
	}
}

// 00910570  demo/demo_playback.cpp:1133 (MP 1405E0940, ZM 1405E00A0)
// The Store omits the server's demo_playbackClientXUID override (records/bugs.tsv B0854).
unsigned long long Demo_GetPlayerXUID(ControllerIndex_t controllerIndex)
{
	return Live_Base_IsConnectedInline(controllerIndex) ? s_winUserData[controllerIndex].xuid : 0;
}

// 00915C50  demo/demo_playback.cpp:734 (MP 1405E0620, ZM 1405DFD80)
void Demo_SetDefaultClient(LocalClientNum_t localClientNum, ClientNum_t defaultClient)
{
	const clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	const ControllerIndex_t controllerIndex = Com_LocalClient_GetControllerIndex(localClientNum);
	if (demo.state == DEMO_STATE_PLAYING && demo.header.isDemoClip)
		return;

	ClientNum_t clientNum = demo.header.defaultClient;
	if (Live_Base_IsConnectedInline(controllerIndex) && demo.footer.numConnectedPlayers > 0)
	{
		const unsigned long long xuid = Demo_GetPlayerXUID(controllerIndex);
		for (int i = 0; i < demo.footer.numConnectedPlayers; ++i)
		{
			if (demo.footer.connectedPlayers[i].xuid == xuid)
			{
				clientNum = demo.footer.connectedPlayers[i].clientNum;
				break;
			}
		}
	}
	if (defaultClient >= 0)
		clientNum = defaultClient;
	if (clientNum != INVALID_CLIENT_INDEX)
	{
		// A client absent from the footer gives index -1, used unchecked (records/bugs.tsv B0855).
		const int index = Demo_GetPlayerIndexForClientNum(clientNum, -1);
		if (cl->snap.serverTime < demo.footer.connectedPlayers[index].connectTime)
			clientNum = demo.header.defaultClient;
	}

	if (clientNum == INVALID_CLIENT_INDEX)
	{
		// A dedicated server film has no default client. Take the first active connection, otherwise
		// the closest upcoming connection with an XUID. Here the connection endpoints are excluded.
		int firstClient = -1;
		int firstClientConnectTimeDifferenceSinceServerTime = -1;
		for (int i = 0; i < demo.footer.numConnectedPlayers; ++i)
		{
			const demoConnectedPlayers &player = demo.footer.connectedPlayers[i];
			if (player.connectTime < cl->snap.serverTime && cl->snap.serverTime < player.disconnectTime)
			{
				clientNum = player.clientNum;
				break;
			}
			const int difference = player.connectTime - cl->snap.serverTime;
			if (player.xuid && difference >= 0 &&
			    (firstClient == -1 || difference < firstClientConnectTimeDifferenceSinceServerTime))
			{
				firstClient = i;
				firstClientConnectTimeDifferenceSinceServerTime = difference;
			}
		}
		if (clientNum == INVALID_CLIENT_INDEX && firstClient != -1)
			clientNum = demo.footer.connectedPlayers[firstClient].clientNum;
	}
	Dvar_SetIntFromSource(demo_client, clientNum, DVAR_SOURCE_INTERNAL);
}

// 009106A0  demo/demo_playback.cpp:1196 (MP 1405E0970, ZM 1405E00D0)
// A set mask bit hides this entity from the followed client. The index is taken straight from demo_client
// even when no default client was found (records/bugs.tsv B0856).
bool Demo_ShouldEntityBeVisibleToClient(int entNum)
{
	const int client = Dvar_GetInt(demo_client);
	return !(demo.snapshot.entClientMask[entNum][client >> 5] & (1u << (client & 31)));
}
#endif
