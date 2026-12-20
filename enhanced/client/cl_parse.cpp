// client/cl_parse.cpp, enhanced: CL_ParseGamestate bounds its inlined Destructible_ReadGameState (P0063/B0145).
//
// The original writes s_destructible_gamestates[localClientNum][count] with no bound on count (32 entries), writes
// health[0..numPieces-1] with a byte count up to 255 (32 entries fit) and never checks msg->overflowed, so a host can
// write past the table or hang a client with a cut message. Here the list is parsed into a temporary 32-entry array:
// a 33rd entry, a piece count above 32, or any MSG_ReadShort/byte read that overruns the message drops the whole
// list, marks the message overflowed and returns from CL_ParseGamestate before the rope/glass/gametype tail. Every
// well-formed list is committed field by field, byte for byte as the original writes it.
#define T6_SOURCE "client/cl_parse.cpp"

#ifdef T6_STORE

#include <stdlib.h>
#include <string.h>

#include "client/cl_parse.h"
#include "client_mp/party.h"

// The Store's sscanf is the MSVC inline wrapper the linker folded to one address (1400B9A70).
extern "C" int sscanf(const char *string, const char *format, ...);

// 1400B200-ish's "the dvar's bool value" inlined everywhere in the Store: a bool's byte, or atoi of a string.
static bool StoreDvarBool(const dvar_t *dvar)
{
	if (!dvar)
		return false;
	if (dvar->type == DVAR_TYPE_BOOL)
		return dvar->current.enabled;
	return atoi(dvar->current.string) != 0;
}

// The byte read CL_ParseGamestate and its inlined destructible reader perform: readcount advances, or the message is
// marked overflowed and -1 is returned (the byte stored is 0xFF, the loop test sees -1).
static int ReadRawByte(msg_t *msg)
{
	const int at = msg->readcount;
	if (at < msg->cursize + msg->splitSize)
	{
		const unsigned char b = at < msg->cursize ? msg->data[at] : msg->splitData[at - msg->cursize];
		msg->readcount = at + 1;
		return b;
	}
	msg->overflowed = 1;
	return -1;
}

// The skipped byte after the gamestate sections.
static void SkipGamestateByte(msg_t *msg)
{
	if (msg->readcount < msg->cursize + msg->splitSize)
		msg->readcount = msg->readcount + 1;
	else
		msg->overflowed = 1;
}

// An unknown command or running past the end: cursize moves to readcount, the split is dropped and the message
// counts as overflowed (CL_ParseGamestate's exit paths).
static void EndGamestate(msg_t *msg)
{
	msg->cursize = msg->readcount;
	msg->splitSize = 0;
	msg->overflowed = 1;
}

// 1401BA0C0  client/cl_parse.cpp:210 (StoreConfigString): stores one parsed config string in cls.gameState.
static void StoreConfigString(int index, const char *s)
{
	int len = 0;
	while (s[len] != '\0')
		++len;
	if (cls.gameState.dataCount + len + 1 > 0x10000)
		Com_Error(ERR_DROP, "\x15MAX_GAMESTATE_CHARS exceeded");
	cls.gameState.stringOffsets[index] = cls.gameState.dataCount;
	memcpy(cls.gameState.stringData + cls.gameState.dataCount, s, (size_t)(len + 1));
	cls.gameState.dataCount = cls.gameState.dataCount + len + 1;
	cls.gameState.stringChecksums[index] = (unsigned int)com_frameNumber;
}

// The inlined string comparisons in CL_ParseGamestate: compare up to max bytes, treating a NUL as equality.
static bool StoreStringEqual(const char *a, const char *b, int max)
{
	int left = max;
	for (int i = 0; left != 0; ++i)
	{
		const unsigned char ca = (unsigned char)a[i];
		const unsigned char cb = (unsigned char)b[i];
		if (ca != cb)
			return false;
		--left;
		if (ca == 0)
			return true;
	}
	return false;
}

// 1401BA390  client/cl_parse.cpp:951 (the Store build's CL_ParseGamestate; the checks and the destructible/rope
// readers are inlined). The destructible list has no bounds on its entry index or piece count and the read loop
// never tests overflowed: 33+ entries or a piece count above 32 write past s_destructible_gamestates, and a cut
// message loops on MSG_ReadShort's -1 (records/bugs.tsv B0145). The enhanced build bounds it.
void CL_ParseGamestate(LocalClientNum_t localClientNum, msg_t *msg)
{
	Con_Close(localClientNum);

	// The online splitscreen guard: Com_SessionMode_IsPublicOnlineGame (online and not private) and
	// cl_splitscreenGamestateHack, with another local client not yet CA_PRIMED.
	if ((store_sessionModeFlags & 4) && !(store_sessionModeFlags & 8) && cl_splitscreenGamestateHack != nullptr)
	{
		if (StoreDvarBool(cl_splitscreenGamestateHack) && primaryLocalClient != localClientNum &&
		    (int)clientUIActives[0].connectionState < CA_PRIMED)
			return;
	}

	clientConnection_t *conn = clientConnections;
	clientActive_t *clientsBase = clients;
	conn->connectPacketCount = 0;

	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	const bool stanceHeld = cl->stanceHeld;
	const StanceState stance = cl->stance;
	const StanceState stancePosition = cl->stancePosition;
	const int stanceTime = cl->stanceTime;
	const Weapon userCmdWeapon = cl->cgameUserCmdWeapon;
	const Weapon userCmdOffHandWeapon = cl->cgameUserCmdOffHandWeapon;

	// CL_ClearState inlined: clear from gameStateMarker to the end, and every client DObj's skel cache.
	if ((int)localClientNum < cl_maxLocalClients && clientsBase != nullptr)
		memset((unsigned char *)clientsBase + 0x58, 0, 0x8a3a8);
	for (int i = 0; i < 0x701; ++i)
	{
		const short handle = clientObjMap[(long long)localClientNum * 0x701 + i];
		if (handle != 0)
			memset(objBuf + (long long)handle * 0x90 + 0x18, 0, 0x48);
	}
	if (clientUIActives[0].migrationState != CMSTATE_INACTIVE)
	{
		unsigned char *lcBytes = (unsigned char *)clients + (long long)localClientNum * 0x8a400;
		clientActive_t *skelCl = (clientActive_t *)lcBytes;
		skelCl->skelTimeStamp = skelCl->skelTimeStamp + 1;
		if (skelCl->skelTimeStamp == 0)
			skelCl->skelTimeStamp = skelCl->skelTimeStamp + 1;
		skelCl->skelMemPos = 0;
		skelCl->skelMemoryStart = (char *)(((unsigned long long)(lcBytes + 0x2cc7)) & ~0xFULL);
		cl->stanceHeld = stanceHeld;
		cl->stance = stance;
		cl->stancePosition = stancePosition;
		cl->stanceTime = stanceTime;
		cl->cgameUserCmdWeapon = userCmdWeapon;
		cl->cgameUserCmdOffHandWeapon = userCmdOffHandWeapon;
	}

	msg->lastEntityRef = -1;
	cls.mapCenter.x = 0.0f;
	cls.mapCenter.y = 0.0f;
	cls.mapCenter.z = 0.0f;

	conn->serverCommandSequence = MSG_ReadLong(msg);
	char mapname[0x20];
	char gametype[0x20];
	MSG_ReadString(msg, mapname, 0x20);
	MSG_ReadString(msg, gametype, 0x20);

	cls.gameState.scr_checksum[0] = MSG_ReadLong(msg);
	cls.gameState.scr_checksum[1] = MSG_ReadLong(msg);
	cls.gameState.scr_checksum[2] = MSG_ReadLong(msg);

	// CL_CheckBSPCheckSum inlined: Demo_IsVersionAtLeast(8) (not playing, or demo header version >= 8).
	if (demo.state != DEMO_STATE_PLAYING || demo.header.version > 7)
	{
		const int serverBspChecksum = MSG_ReadLong(msg);
		const int localBspChecksum = CCS_GetChecksum();
		if (demo.state != DEMO_STATE_PLAYING && localBspChecksum != serverBspChecksum &&
		    cl_bspmismatchFatal != nullptr && StoreDvarBool(cl_bspmismatchFatal))
			Com_Error(ERR_DROP, "BSP checksum mismatch");
	}
	cls.gameState.clientfield_hash = (unsigned int)MSG_ReadLong(msg);
	cls.gameState.server_highest_clientfield_version = (unsigned int)MSG_ReadLong(msg);

	// The controller's live XUID (Live_Base_IsConnected + Live_GetXuid inlined) XORs into the three checksums.
	int clientIndex = -1;
	if (clientGameStates[localClientNum].localClientNum == localClientNum)
		clientIndex = clientGameStates[localClientNum].controllerIndex;
	winUserData_t *user = &s_winUserData[0] + clientIndex;
	if (user->signInState > 0)
	{
		const unsigned int xuidLow = (unsigned int)user->xuid;
		cls.gameState.scr_checksum[0] ^= xuidLow;
		cls.gameState.scr_checksum[1] ^= xuidLow;
		cls.gameState.scr_checksum[2] ^= xuidLow;
	}

	int serverConfigChecksum = MSG_ReadLong(msg);
	bool configMatchesUi = StoreStringEqual(mapname, "ui_mp", 0x7fffffff) ||
	                       StoreStringEqual(mapname, "ui_zm", 0x7fffffff);
	int localConfigChecksum;
	if (configMatchesUi)
	{
		// The menu levels skip the constant config string table: pointer and checksum both cleared.
		configStringTable = nullptr;
		configStringTableChecksum = 0;
		localConfigChecksum = 0;
	}
	else
	{
		CCS_LoadConstantConfigStrings(mapname);
		localConfigChecksum = configStringTableChecksum;
	}
	if (serverConfigChecksum == 0)
	{
		if (localConfigChecksum != 0)
			Com_Error(ERR_DROP, "EXE_CONFIGSTRINGMISMATCH2");
	}
	else if (localConfigChecksum == 0)
	{
		Com_Error(ERR_DROP, "EXE_CONFIGSTRINGMISMATCH3");
	}
	else if (serverConfigChecksum != localConfigChecksum)
	{
		Com_Error(ERR_DROP, "EXE_CONFIGSTRINGMISMATCH");
	}

	memset(cls.gameState.stringOffsets, 0, 0x2bd4);
	unsigned char nullstate[0xf8];
	memset(nullstate, 0, sizeof(nullstate));
	clientActive_t *clGame = CL_GetLocalClientGlobals(localClientNum);
	cls.gameState.dataCount = 1;

	for (;;)
	{
		const int total = msg->cursize + msg->splitSize;
		const int at = msg->readcount;
		if (at >= total)
		{
			EndGamestate(msg);
			return;
		}
		const unsigned char command =
		    at < msg->cursize ? msg->data[at] : msg->splitData[at - msg->cursize];
		msg->readcount = at + 1;

		if (command == 0x0e)
		{
			conn->clientNum = (ClientNum_t)MSG_ReadLong(msg);
			if ((unsigned int)conn->clientNum < 0x12)
			{
				conn->checksumFeed = MSG_ReadLong(msg);
				R_BeginRemoteScreenUpdate();
				Sys_SyncDatabase();
				R_EndRemoteScreenUpdate();
				Sys_GumpLoaded();
				if (!conn->serverIdSet)
				{
					cls.serverId = atoi(cls.gameState.stringData +
					                    cls.gameState.stringOffsets[CS_SERVERID]);
					cl->serverId = cls.serverId;
				}
				CL_SystemInfoChanged();
				CL_DownloadsComplete(localClientNum);
				SkipGamestateByte(msg);  // svc_dynentstate marker
				DynEnt_ReadGameState(*msg, localClientNum);
				SkipGamestateByte(msg);  // svc_destructiblestate marker

				// Destructible_ReadGameState inlined, bounded (P0063): validate into a temporary array and commit
				// only a complete in-range list; a 33rd entry, numPieces > 32 or an overrun drops the list and
				// aborts the gamestate parse before the rest of the tail.
				if ((unsigned int)localClientNum >= MAX_LOCAL_CLIENTS)
				{
					EndGamestate(msg);
					return;
				}
				int *destructibleCount = &s_num_destructible_gamestates[0];
				*destructibleCount = 0;
				if (msg->overflowed)
				{
					EndGamestate(msg);
					return;
				}
				destructible_gamestate parsed[32];
				int parsedCount = 0;
				int entityId = MSG_ReadShort(msg);
				if (msg->overflowed)
				{
					EndGamestate(msg);
					return;
				}
				while (entityId != 0x3ff)
				{
					if (parsedCount >= 32)
					{
						EndGamestate(msg);
						return;
					}
					const int rawPieceCount = ReadRawByte(msg);
					if (msg->overflowed || rawPieceCount < 0 || rawPieceCount > 32)
					{
						EndGamestate(msg);
						return;
					}
					destructible_gamestate &entry = parsed[parsedCount];
					entry.entityNum = (short)entityId;
					entry.numPieces = (unsigned char)rawPieceCount;
					for (int i = 0; i < rawPieceCount; ++i)
					{
						const int health = MSG_ReadShort(msg);
						if (msg->overflowed)
						{
							EndGamestate(msg);
							return;
						}
						entry.health[i] = (short)health;
					}
					++parsedCount;
					entityId = MSG_ReadShort(msg);
					if (msg->overflowed)
					{
						EndGamestate(msg);
						return;
					}
				}
				destructible_gamestate *table = &s_destructible_gamestates[0][0];
				for (int i = 0; i < parsedCount; ++i)
				{
					table[i].entityNum = parsed[i].entityNum;
					table[i].numPieces = parsed[i].numPieces;
					for (int j = 0; j < parsed[i].numPieces; ++j)
						table[i].health[j] = parsed[i].health[j];
				}
				*destructibleCount = parsedCount;

				R_BeginRemoteScreenUpdate();
				SkipGamestateByte(msg);  // svc_ropestate marker
				// Rope_ReadGameState inlined.
				for (int i = 0; i < cm.num_constraints; ++i)
				{
					PhysConstraint *c = cm.constraints + i;
					if (c->type == 8)
					{
						if (c->attach_point_type1 == 2)
							c->target_index1 = MSG_ReadLong(msg);
						if (c->attach_point_type2 == 2)
							c->target_index2 = MSG_ReadLong(msg);
					}
				}
				CreateRopes(localClientNum);
				R_EndRemoteScreenUpdate();
				const int oldReadcount = msg->readcount;
				SkipGamestateByte(msg);  // svc_glassstate marker
				if (clGlasses != nullptr)
					GlassesClient_ParseSnapshot(oldReadcount, localClientNum, msg, true);
				const unsigned long long lanResponse = MSG_ReadInt64(msg);
				// The System Link lanChallengeResponse check inlined: a changed response disconnects.
				if (lanChallengeResponse != nullptr)
				{
					const bool lanChecks = StoreDvarBool(lanChallengeResponse);
					if (lanChecks && (store_sessionModeFlags & 2))
					{
						bool skipLanCheck = false;
						if (sv_running != nullptr && StoreDvarBool(sv_running))
							skipLanCheck = true;
						if (!skipLanCheck && g_lobbyData.areWeHost == 0)
						{
							if (s_lanChallengeResponses[0].response == 0)
								s_lanChallengeResponses[0].response = lanResponse;
							else if (lanResponse != s_lanChallengeResponses[0].response)
							{
								CL_AddReliableCommand(localClientNum, "disconnect");
								CL_WritePacket(localClientNum);
								CL_WritePacket(localClientNum);
								CL_WritePacket(localClientNum);
								Com_Error(ERR_DISCONNECT, "EXE_DISCONNECTED");
							}
						}
					}
				}
				if (!Com_GametypeSettings_Read(msg))
					Com_Error(ERR_DROP, "EXE_GAMESETTINGS");
				const int luaChecksum = MSG_ReadLong(msg);
				if (lui_checksum_enabled != nullptr &&
				    StoreDvarBool(lui_checksum_enabled) && (store_143ED8224 & 0x20) == 0 &&
				    luaChecksum != (int)s_luiChecksum && luaChecksum != 0x30a5f3)
					Com_Error(ERR_DROP, "EXE_WRONGLUACHECKSUM");

				// CL_LoadMigrationPers inlined: the migration state goes back into the client and the cgame.
				if (clientUIActives[0].migrationState != CMSTATE_INACTIVE)
				{
					const MigrationPers &mp = clientUIActives[0].migrationPers;
					cl->stanceHeld = mp.stanceHeld;
					cl->stance = mp.stance;
					cl->stancePosition = mp.stancePosition;
					cl->stanceTime = mp.stanceTime;
					cl->cgameUserCmdWeapon = mp.cgameUserCmdWeapon;
					cl->cgameUserCmdOffHandWeapon = mp.cgameUserCmdOffHandWeapon;
					cg_t *cg = cgArray;
					cg->time = mp.time;
					cg->weaponSelect = mp.weaponSelect;
					cg->weaponSelectTime = mp.weaponSelectTime;
					cg->weaponLatestPrimary = mp.weaponLatestPrimary;
					cg->holdBreathTime = mp.holdBreathTime;
					cg->holdBreathInTime = mp.holdBreathInTime;
					cg->holdBreathDelay = mp.holdBreathDelay;
					cg->holdBreathFrac = mp.holdBreathFrac;
				}

				// BG_FactionData_Init inlined: the ten team colors from the map/faction tables.
				if (!s_factionData.initialized)
				{
					memset(&s_factionData, 0, sizeof(s_factionData));
					for (int i = 0; i < 10; ++i)
					{
						vec4_t color;
						const char *faction = BG_GetFactionForTeam((team_t)i, mapname);
						if (BG_GetFactionColor(faction, color))
						{
							s_factionData.factionColor[i].x = color.v[0];
							s_factionData.factionColor[i].y = color.v[1];
							s_factionData.factionColor[i].z = color.v[2];
						}
					}
					s_factionData.initialized = true;
				}
				Dvar_SetIntFromSource(cl_paused, 0, DVAR_SOURCE_INTERNAL);
				return;
			}
			// The client number is outside 0..17: clear it, drop the message.
			conn->clientNum = CLIENT_INDEX_0;
			EndGamestate(msg);
			return;
		}
		if (command == 0x02)
		{
			// The callee ignores its local-client argument; the Store's caller leaves the cached message total
			// in its register (the differential test observes that).
			CL_ParseConfigStrings_Internal((LocalClientNum_t)total, msg, StoreConfigString);
			sscanf(cls.gameState.stringData + cls.gameState.stringOffsets[CS_MAPCENTER], "%f %f %f",
			       &cls.mapCenter.x, &cls.mapCenter.y, &cls.mapCenter.z);
		}
		else if (command == 0x04)
		{
			int baseline;
			if (MSG_ReadBit(msg) != 0)
			{
				msg->lastEntityRef = msg->lastEntityRef + 1;
				baseline = msg->lastEntityRef;
			}
			else if (MSG_ReadBit(msg) == 0)
			{
				msg->lastEntityRef = msg->lastEntityRef + MSG_ReadBits(msg, 4);
				baseline = msg->lastEntityRef;
			}
			else
			{
				baseline = MSG_ReadBits(msg, 10);
				msg->lastEntityRef = baseline;
			}
			if ((unsigned int)baseline > 0x3ff)
				Com_Error(ERR_DROP, "\x15" "Baseline number out of range: %i", baseline);
			MSG_ReadDeltaEntity(msg, 0, nullstate, &clGame->entityBaselines[baseline], baseline);
		}
		else if (command == 0x03)
		{
			cls.gameState.matchUIVisibilityFlags = MSG_ReadLong(msg);
		}
		else
		{
			EndGamestate(msg);
			return;
		}
	}
}

#endif
