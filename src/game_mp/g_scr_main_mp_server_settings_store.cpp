// game_mp/g_scr_main_mp.cpp: server settings and announcements from script.
#ifdef T6_STORE
#include "game/g_script_args_store.h"
#include "bgame/bg_animstatedef_store.h"
#include "bgame/bg_clientfields_store.h"

int SV_MapExists(const char *name);
const char *Scr_GetGameTypeNameForScript(const char *gameTypeScript);
void SV_SetGameEndTime(int time);
scr_animtree_t Scr_GetAnimTree(scriptInstance_t inst, unsigned index, unsigned user);
void BG_AnimStateDef_Precache(int aiIndex, scr_animtree_t tree, unsigned short name);

static void SetVisionConfigstring(int index)
{
	unsigned count = Scr_GetNumParam(SCRIPTINSTANCE_SERVER);
	if (count != 1 && count != 2)
		return;
	int duration = count == 2 ? RoundHalfUp(Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1) * 1000.0f) : 1000;
	SV_SetConfigstring(index, va("\"%s\" %i", Scr_GetString(SCRIPTINSTANCE_SERVER, 0), duration));
}

// 00621C30  g_scr_main_mp.cpp:9980 (1402E2AD0)
void Scr_SetCullDist()
{
	SV_SetConfigstring(7, va("%g", Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0)));
}

// 00621C60  g_scr_main_mp.cpp:9986 (1402E2B10)
void Scr_VisionSetNaked()
{
	SetVisionConfigstring(0x424);
}

// 00621CE0  g_scr_main_mp.cpp:10005 (1402E2BD0)
void Scr_VisionSetNight()
{
	SetVisionConfigstring(0x425);
}

// 00621D60  g_scr_main_mp.cpp:10034 (1402E2C90)
void Scr_VisionSetLastStand()
{
	SetVisionConfigstring(0xAF2);
}

// 00621FA0  g_scr_main_mp.cpp:10162 (1402E2FF0)
void GScr_Announcement()
{
	char message[1024];
	Scr_ConstructMessageString(0, Scr_GetNumParam(SCRIPTINSTANCE_SERVER) - 2, "Announcement", message, sizeof(message));
	int value = Scr_GetInt(SCRIPTINSTANCE_SERVER, Scr_GetNumParam(SCRIPTINSTANCE_SERVER) - 1);
	const char *command = va("%c \"%s\" %i", ')', message, value);
	SV_SendServerCommand(nullptr, SV_CMD_CAN_IGNORE, "%s", command);
}

// 00622020  g_scr_main_mp.cpp:10182 (1402E3060)
void GScr_ClientAnnouncement()
{
	gentity_t *entity = Scr_GetEntity(0);
	char message[1024];
	Scr_ConstructMessageString(1, Scr_GetNumParam(SCRIPTINSTANCE_SERVER) - 2, "Announcement", message, sizeof(message));
	int value = Scr_GetInt(SCRIPTINSTANCE_SERVER, Scr_GetNumParam(SCRIPTINSTANCE_SERVER) - 1);
	const char *command = va("%c \"%s\" %i", ')', message, value);
	SV_GameSendServerCommand(static_cast<ClientNum_t>(entity->s.number), SV_CMD_CAN_IGNORE, command);
}

// 00623BB0  g_scr_main_mp.cpp:11415 (1402E63E0)
void GScr_AllClientsPrint()
{
	const char *command = va("%c \"%s\"", 'O', Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	SV_SendServerCommand(nullptr, SV_CMD_CAN_IGNORE, "%s", command);
}

// 00623BE0  g_scr_main_mp.cpp:11434 (1402E6440)
void GScr_MapExists()
{
	Scr_AddInt(SCRIPTINSTANCE_SERVER, SV_MapExists(Scr_GetString(SCRIPTINSTANCE_SERVER, 0)) != 0);
}

// 006301D0  g_scr_main_mp.cpp:11455 (1402E6500)
void GScr_IsValidGameType()
{
	Scr_AddInt(SCRIPTINSTANCE_SERVER, Scr_GetGameTypeNameForScript(Scr_GetString(SCRIPTINSTANCE_SERVER, 0)) != nullptr);
}

// 00623D90  g_scr_main_mp.cpp:11610 (1402E67B0)
void GScr_ClientPrint()
{
	gentity_t *entity = Scr_GetEntity(0);
	const char *command = va("%c \"%s\"", 'O', Scr_GetString(SCRIPTINSTANCE_SERVER, 1));
	SV_GameSendServerCommand(static_cast<ClientNum_t>(entity - g_entities), SV_CMD_CAN_IGNORE, command);
}

// 00625E90  g_scr_main_mp.cpp:13662 (1402E9E00)
void GScr_SetGameEndTime()
{
	SV_SetGameEndTime(Scr_GetInt(SCRIPTINSTANCE_SERVER, 0));
}

// 0062AD00  g_scr_main_mp.cpp:17418 (1402F12D0)
void GScr_PrecacheAnimStateDef()
{
	int aiIndex = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	scr_animtree_t tree = Scr_GetAnimTree(SCRIPTINSTANCE_SERVER, 1, 1);
	unsigned short name = static_cast<unsigned short>(Scr_GetConstString(SCRIPTINSTANCE_SERVER, 2));
	BG_AnimStateDef_Precache(aiIndex, tree, name);
}

// 0062B3B0  g_scr_main_mp.cpp:17787 (1402F1F60)
void GScr_GetClientFieldVersion()
{
	const char *setName = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	const char *fieldName = Scr_GetString(SCRIPTINSTANCE_SERVER, 1);
	Scr_AddInt(SCRIPTINSTANCE_SERVER, BG_GetClientFieldVersion(setName, fieldName));
}
#endif
