// client/cl_main.cpp and cl_main_dw.cpp (CoDMPServer_PC: cl_main.obj, cl_main_dw.obj), the Store build's functions:
// console commands and small helpers.
#ifdef T6_STORE
#define T6_SOURCE "client/cl_main.cpp"

#include <stdlib.h>

#include "client/cl_main_store.h"
#include "client_mp/party_local.h"
#include "t6_static.h"
#include "universal/q_shared.h"

struct LaunchData  // win32/win_main.cpp: what the next process is started with; only this is read here
{
	bool mpZombieMode;
};
extern LaunchData g_launchData;
extern bool s_dontUnlockControllers;  // com_clients.cpp
extern bool g_acceptingInvite;        // live
extern char store_quitCommandLine[1024];  // name made up: win32's command line for after the game quits

extern "C" __declspec(dllimport) unsigned long __stdcall GetCurrentDirectoryA(unsigned long nBufferLength, char *lpBuffer);
const char *Win_GetTheOtherExeName(const char *mode);
void Sys_QuitAndStartProcess(const char *exeName, const char *parameters);
void FS_LoadedIwds(const char **checksums, const char **names);
void FS_ReferencedIwds(const char **checksums, const char **names);
const char *Dvar_InfoString(LocalClientNum_t localClientNum, int bit);
void Info_Print(const char *s);
void DB_FlushGump(int slot);
void DB_LoadGump(const char *fastfileName, unsigned int slot, int flags);
void Sys_GumpPrint(const char *fmt, ...);
void Session_DeleteSession(SessionData *session);
void PartyHost_StartMatch(PartyData_s *party, ControllerIndex_t localControllerIndex);
const char *Clan_GetName(ControllerIndex_t controllerIndex);
bool LiveStats_SetClanTagText(ControllerIndex_t controllerIndex, const char *clanTag);
extern "C" void StoreLiveStatsReset(ControllerIndex_t controllerIndex, bool resetPrestige, int reason);
void LiveStorage_WriteBackupStats(ControllerIndex_t controllerIndex);

static inline bool Com_LocalClient_IsPrimary(LocalClientNum_t localClientNum)
{
	return primaryLocalClient == localClientNum;
}

// 00501920  client/cl_main.cpp:462 (1401A79B0)
void CL_Command_DisableAllButPrimaryClients()
{
	if (Com_LocalClient_IsPrimary(LOCAL_CLIENT_0))
		return;
	CL_LocalClient_SetActive(LOCAL_CLIENT_0, false);
	if (!s_dontUnlockControllers)
		StoreSetControllerInUse(CONTROLLER_INDEX_0, false);
}

// client/cl_main.cpp (1401A7A20)
void CL_Command_SetClientNotBeingUsed()
{
	CL_LocalClient_SetActive(LOCAL_CLIENT_0, false);
	StoreSetControllerInUse(CONTROLLER_INDEX_0, false);
}

// 00501970  client/cl_main.cpp:515 (1401A7A70)
void CL_Command_SetClientBeingUsedAndPrimary()
{
	StoreSetControllerInUse(CONTROLLER_INDEX_0, true);
	Com_LocalClient_SetPrimary(LOCAL_CLIENT_0);
}

// 00501990  client/cl_main.cpp:522 (1401A7A90)
void CL_Command_SetClientBeingUsedAndPrimaryAndActive()
{
	StoreSetControllerInUse(CONTROLLER_INDEX_0, true);
	Com_LocalClient_SetPrimary(LOCAL_CLIENT_0);
	CL_LocalClient_SetActive(LOCAL_CLIENT_0, true);
}

// 005019D0  client/cl_main.cpp:542 (1401A7B00)
void CL_Command_SetClientBeingUsedAndActive()
{
	StoreSetControllerInUse(CONTROLLER_INDEX_0, true);
	CL_LocalClient_SetActive(LOCAL_CLIENT_0, true);
}

// 00501CE0  client/cl_main.cpp:891 (1401A8260). The server prints the names; the Store has no prints.
void CL_OpenedIWDList_f()
{
	const char *checksums;
	const char *names;
	FS_LoadedIwds(&checksums, &names);
}

// 00501D10  client/cl_main.cpp:907 (1401A8280), likewise
void CL_ReferencedIWDList_f()
{
	const char *checksums;
	const char *names;
	FS_ReferencedIwds(&checksums, &names);
}

// 00501E10  client/cl_main.cpp:1041 (1401A82A0), likewise
void CL_Clientinfo_f()
{
	Info_Print(Dvar_InfoString(LOCAL_CLIENT_0, 2));
}

// 00501F00  client/cl_main.cpp:1117 (1401A83F0)
void CL_Live_StopPrivateParty()
{
	Party_StopParty(&g_partyData, false);
	g_acceptingInvite = false;
	if (g_partyData.party_systemActive)  // Party_Sleep, inlined
	{
		g_partyData.party_systemActive = 0;
		if (g_partyData.joiningAnotherParty)
			Party_JoinAttemptFailed(&g_partyData, CONTROLLER_INDEX_0, "@XBOXLIVE_CANTJOINSESSION");
	}
	if (g_partyData.presenceSession)
		Session_DeleteSession(g_partyData.presenceSession);
}

// 00505670  client/cl_main.cpp:5157 (1401AF060): quits into the campaign's exe
void CL_startSingleplayer_f()
{
	g_launchData.mpZombieMode = false;
	const char *exeName = Win_GetTheOtherExeName("sp");
	// Sys_QuitAndStartProcess, inlined
	char directory[260];
	GetCurrentDirectoryA(sizeof(directory), directory);
	Com_sprintf(store_quitCommandLine, sizeof(store_quitCommandLine), "\"%s\\%s\"", directory, exeName);
	Cbuf_AddText(Com_LocalClients_GetPrimary(), "quit\n");
}

// 005056C0  client/cl_main.cpp:5300 (1401AF0D0)
void CL_startZombies_f()
{
	g_launchData.mpZombieMode = true;
	Sys_QuitAndStartProcess(Win_GetTheOtherExeName("zm"), "+zm");
}

// 00505710  client/cl_main.cpp:5307 (1401AF100)
void CL_startMultiplayer_f()
{
	g_launchData.mpZombieMode = false;
	Sys_QuitAndStartProcess(Win_GetTheOtherExeName("mp"), nullptr);
}

// 00505A80  client/cl_main.cpp:5538 (1401AF4E0): tells the host that a client can't hear this one
void CL_ForceVoiceFail_f()
{
	const int clientNum = atoi(Cmd_Argv(1));
	const PartyData_s *party = Party_InParty(&g_partyData) ? &g_partyData : &g_lobbyData;
	NET_OutOfBandPrint(NS_MAXCLIENTS, party->currentHost.addr, va("%icanthear %i", party->partyId, clientNum));
}

// 00505D50  client/cl_main.cpp:5799 (1401AF950): loadgump <name> [flags] [slot]
void CL_LoadGump()
{
	const char *fastfileName = Cmd_Argc() > 1 ? Cmd_Argv(1) : nullptr;
	if (!fastfileName || !*fastfileName)
	{
		Sys_GumpPrint("CL_LoadGump called with NULL as gump name\n");
		return;
	}
	const int flags = Cmd_Argc() < 3 ? 0 : atoi(Cmd_Argv(2));
	const int slot = Cmd_Argc() > 3 ? atoi(Cmd_Argv(3)) : 0;
	DB_LoadGump(fastfileName, slot, flags);
}

// 00505D40  client/cl_main.cpp:5789 (1401AF930)
void CL_FlushGumps()
{
	for (int slot = 0; slot < 4; ++slot)
		DB_FlushGump(slot);
}

// 00507150  client/cl_main.cpp:6853 (1401B3510)
// Sets the clan tag to the name of the player's clan with letters, digits and (for ^) spaces only. The name isn't
// bounded: more than four of these overrun the five-byte buffer.
void CL_SanitizeClanName(ControllerIndex_t controllerIndex)
{
	char saneNameBuf[5] = {};
	char *saneName = saneNameBuf;
	const char *name = Clan_GetName(controllerIndex);
	if (!name)
		return;
	int length = 0;
	while (name[length])
		++length;
	for (int i = 0; i < length; ++i)
	{
		unsigned char c = name[i];
		if (c == '^')
			c = ' ';
		else if (c < 0x20 || c == 0xBC || c == 0xBD ||
			!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')))
			continue;
		*saneName++ = c;
	}
	LiveStats_SetClanTagText(controllerIndex, saneNameBuf);
}

// 00508460  client/cl_main_dw.cpp:16 (1401B3B10): starts the match; an online lobby only when nobody else is in it
void CL_Live_PartyPlay()
{
	if (Com_SessionMode_IsPublicOnlineGame() &&
		!(g_lobbyData.party_systemActive && PartyClient_CountMembers(&g_lobbyData) == 1))
		return;
	PartyHost_StartMatch(&g_lobbyData, CONTROLLER_INDEX_0);
}

// 00508C90  client_mp/cl_main_mp.cpp:850 (1401B51A0)
void CL_ResetStats_f()
{
	StoreLiveStatsReset(CONTROLLER_INDEX_0, false, 3);  // STATSRESET_EXEC_RESET_COMMAND
	LiveStorage_WriteBackupStats(CONTROLLER_INDEX_0);
	Com_Error(ERR_DROP, "MENU_STATS_RESET");
}
#endif
