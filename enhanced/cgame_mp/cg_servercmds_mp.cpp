// enhanced/cgame_mp/cg_servercmds_mp.cpp: CG_DeployServerCommand with the four unchecked indices a host sends made
// safe (P0087, records/bugs.tsv B0174-B0177). The faithful file is src/cgame_mp/cg_servercmds_mp.cpp; everything
// here is its copy except the four handlers, which the Store built without the server's range asserts:
// - '7' (DynEntCl_DestroyEvent): the dynent draw type is bounded to {0,1} and the id below cm.dynEntCount[drawType]
//   before any list is indexed, as the server's asserts required (B0174).
// - '0' (CG_ParseClientSystemStateChange): the client-system index is bounded so index+1000 is a valid config
//   string, which the inlined CL_GetConfigString no longer checks (B0175).
// - '\\' (CG_SetEquippedOffHand path): the weapon index is checked to name a loaded weapon (its variant def
//   and weapDef non-null, which the zeroed table gives for every unloaded index) before the def is
//   dereferenced (B0176).
// - 'i' (CG_SetTeamScore): the team is bounded to [0, TEAM_NUM_TEAMS) before teamScores is written (B0177).
// A rejected command is dropped; the rest of the dispatcher is the faithful one.
#define T6_SOURCE "cgame_mp/cg_servercmds_mp.cpp"

#ifdef T6_STORE

#include <stdlib.h>
#include <string.h>

#include "t6_static.h"
#include "bgame/bg_public.h"
#include "cgame_mp/cg_local_mp.h"
#include "client/client.h"
#include "client/cl_parse.h"
#include "clientscript/cscr_stringlist.h"
#include "clientscript/cscr_variable.h"
#include "live/live.h"
#include "qcommon/qcommon.h"
#include "ui/ui.h"
#include "universal/dvar.h"
#include "universal/q_shared.h"
#include "universal/win_common.h"

// ---- what the handlers call -------------------------------------------------------------------------------------

// client/cl_console.cpp: the Store's inlined CL_ConsolePrint (under the console's lock)
void CL_ConsolePrint(LocalClientNum_t localClientNum, int channel, const char *txt, int duration, int pixelWidth,
                     int flags);
// stringed/stringed_hooks.cpp
enum msgLocErrType_t
{
	LOCMSG_SAFE = 0,
};
const char *SEH_LocalizeTextMessage(const char *pszInputBuffer, const char *pszMessageType,
                                    msgLocErrType_t errType);
// cgame/cg_hudelem.cpp: one [{directive}] of a hud message replaced; false when none is left
bool ReplaceDirective(LocalClientNum_t localClientNum, unsigned int *searchPos, unsigned int *dstLen,
                      char *dstString);
// cgame_mp/cg_servercmds_mp.cpp
void CG_ConfigStringModified(LocalClientNum_t localClientNum);
void CG_AddToTeamChat(LocalClientNum_t localClientNum, const char *text);
void CG_MapRestart(LocalClientNum_t localClientNum, int savepersist);
void CG_MenuShowNotify(LocalClientNum_t localClientNum, int menuToShow);
void CG_SetClientDvarFromServer(cg_t *cgameGlob, int dvar, const char *value);
void CG_ScrCamera(LocalClientNum_t localClientNum, int cameraMode);
// name made up: the Store's in-game menu opener (its "open_ingame_menu" LUI event), a command the server lacks
void store_UI_OpenInGameMenu(LocalClientNum_t localClientNum);
// cgame/cg_sound.cpp
union SndEntHandle  // snd.h
{
	unsigned int handle;
};
SndEntHandle CG_SndEntHandle(LocalClientNum_t localClientNum, int entityNum);
void CG_PlaySound(LocalClientNum_t localClientNum, int entitynum, const vec3_t *origin, int fadeMs, bool doNotify,
                  float attenuation, unsigned int id);
// sound/snd_public_async.cpp
struct SndCommand
{
	SndCommand *next;
	int type;  // SndCommandType
	union alignas(8)  // SndCommandContext (holds pointers)
	{
		struct
		{
			SndEntHandle ent;
			unsigned int alias_name;
		} stop_alias;
		unsigned char unknown[0x90];
	} context;
};
static_assert(__builtin_offsetof(SndCommand, type) == 8 && __builtin_offsetof(SndCommand, context) == 0x10,
              "SndCommand (x64)");
enum
{
	SND_COMMAND_STOP_ALIAS = 3,
};
SndCommand *SND_GetNewCommand();
void SND_CommandPush(SndCommand *cmd);
// name made up: g_snd.init, the server's SndLocal field SND_Active returns (g_snd's Store base isn't mapped)
extern "C" int g_snd_init;
// cgame_mp/cg_draw_mp.cpp
enum BlurTime
{
	BLUR_TIME_RELATIVE = 0,
	BLUR_TIME_ABSOLUTE = 1,
};
enum BlurPriority
{
	BLUR_PRIORITY_NONE = 0,
	BLUR_PRIORITY_SCRIPT = 1,
};
struct ScreenBlur
{
	BlurPriority priority;
	BlurTime time;
	int timeStart;
	int timeEnd;
	float start;
	float end;
	float radius;
};
static_assert(sizeof(ScreenBlur) == 0x1C, "ScreenBlur");
struct ScreenBurn  // also each client's electrified state
{
	int startTime;
	int endTime;
	LocalClientNum_t localClientNum;
};
static_assert(sizeof(ScreenBurn) == 0xC, "ScreenBurn");
T6_STATIC ScreenBurn s_screenBurn[1] T6_AT("", "s_screenBurn");
T6_STATIC ScreenBurn s_screenElectrified[1] T6_AT("", "s_screenElectrified");
T6_STATIC ScreenBlur s_screenBlur[1] T6_AT("", "s_screenBlur");
void CG_Blur(LocalClientNum_t localClientNum, int time, float endBlur, BlurTime timeType, BlurPriority priority);
void CG_ClearBurn(LocalClientNum_t localClientNum);
void CG_ClearElectrified(LocalClientNum_t localClientNum);
void CG_SetupFlameFX(LocalClientNum_t localClientNum, int enable);
void CG_SetupElectrifiedFX(LocalClientNum_t localClientNum, int enable);
// cgame/cg_view.cpp, cgame/cg_main.cpp
float CG_GetDefaultFovForView(LocalClientNum_t localClientNum);
extern const dvar_t *cg_fov;
bool CG_VisionSetStartLerp_To(LocalClientNum_t localClientNum, int mode, int style, const char *name, int duration);
// cgame_mp/cg_weapons_mp.cpp, cgame/cg_weapons.cpp
void CG_SelectWeaponIndex(LocalClientNum_t localClientNum, const playerState_s *ps, Weapon weapon);
void CG_SetEquippedOffHand(LocalClientNum_t localClientNum, Weapon weapon);
// ui/ui_main.cpp
void UI_CloseFocusedMenu(LocalClientNum_t localClientNum);
void UI_CloseInGameMenu(LocalClientNum_t localClientNum);
// name made up: the Store's script menu opener (its "popup_script_menu" LUI event), where the server's
// CG_OpenScriptMenu records the waiting menu and opens it through the old UI
void store_LUI_OpenScriptMenu(LocalClientNum_t localClientNum, const char *menuName, bool useMouse);
// The script menu the client waits on an answer for (name made up: an unnamed struct in the server PDB, 0x48 bytes
// in the Store).
struct WaitingScriptMenu
{
	char name[64];
	unsigned char unknown40[8];
};
static_assert(sizeof(WaitingScriptMenu) == 0x48, "WaitingScriptMenu (Store)");
T6_STATIC WaitingScriptMenu cg_waitingScriptMenu[1] T6_AT("", "cg_waitingScriptMenu");
// DynEntity/DynEntity_client.cpp, DynEntity_pieces.cpp, EffectsCore/fx_system.cpp
bool DynEntCl_EventNeedsProcessed(LocalClientNum_t localClientNum, int sourceEntityNum);
// name made up: the Store's unlink of a destroyed dynent (DynEnt_UnlinkEntity, then R_UnlinkDynEnt's world bits)
void DynEntCl_Unlink(unsigned short dynEntId, int drawType);
void DynEntCl_TurnOffLight(DynEntityDef *dynEntDef);
// name made up: one piece of DynEntPieces_SpawnPieces' loop, which the Store keeps out of line
void DynEntPieces_SpawnPiece(LocalClientNum_t localClientNum, XModel *model, const vec3_t *offset,
                             const vec3_t *origin, const vec3_t *axis, const vec3_t *hitPos, const vec3_t *hitDir);
void FX_PlayOrientedEffect(LocalClientNum_t localClientNum, const FxEffectDef *def, int startMsec,
                           const vec3_t *origin, const vec3_t *axis);
void UnitQuatToAxis(const float *quat, float (*axis)[3]);
bool CL_LocalClient_IsActive(LocalClientNum_t localClientNum);  // client/splitscreen.cpp
// clientscript/cscr_vm.cpp: the Store's VM state per instance (0x4440 bytes; a value is 8 bytes there)
struct VariableValue
{
	int type;
	union
	{
		int intValue;
		float floatValue;
		unsigned int stringValue;
	} u;
};
static_assert(sizeof(VariableValue) == 8, "VariableValue (Store)");
enum
{
	VAR_STRING = 2,
	VAR_FLOAT = 6,
	VAR_INTEGER = 7,
};
struct scrVmPub_t
{
	unsigned int *localVars;
	VariableValue *maxstack;
	int function_count;
	void *function_frame;
	VariableValue *top;
	bool debugCode;
	bool abort_on_error;
	bool terminal_error;
	bool block_execution;
	unsigned int inparamcount;
	unsigned int outparamcount;
	unsigned char unknown34[0x4440 - 0x34];
};
static_assert(sizeof(scrVmPub_t) == 0x4440, "scrVmPub_t (Store)");
static_assert(__builtin_offsetof(scrVmPub_t, top) == 0x20, "scrVmPub_t.top");
static_assert(__builtin_offsetof(scrVmPub_t, inparamcount) == 0x2C, "scrVmPub_t.inparamcount");
extern scrVmPub_t gScrVmPub[SCRIPT_INSTANCE_MAX];
void Scr_ClearOutParams(scriptInstance_t inst);
void Scr_AddString(scriptInstance_t inst, const char *value);
unsigned short Scr_ExecThread(scriptInstance_t inst, unsigned __int64 handle, unsigned int paramcount);
void Scr_FreeThread(scriptInstance_t inst, unsigned short handle);
void Sys_Error(const char *error, ...);
// cgame_mp/cg_scr_main_mp.cpp, cgame/cg_scr_main.cpp: the client scripts' callbacks (8 bytes each in the Store)
struct cscr_mp_data_t
{
	unsigned __int64 airsupport;
	unsigned __int64 demo_jump;
	unsigned __int64 playerSwitch;
	unsigned __int64 killcam_begin;
	unsigned __int64 killcam_end;
	unsigned __int64 activateexploder;
	unsigned __int64 deactivateexploder;
};
struct cscr_data_t
{
	unsigned __int64 delete_;
	unsigned __int64 initstructs;
	unsigned __int64 createstruct;
	unsigned __int64 findstruct;
	unsigned __int64 levelscript;
	unsigned __int64 clientsysstatechange;
};
extern cscr_mp_data_t cg_scr_mp_data;
extern cscr_data_t cg_scr_data;
// live/
void store_Live_GiveAchievement(const char *achievementName);  // name made up: the Store's, by name only
int League_ApplyOutcome(ControllerIndex_t controllerIndex, int outcome, int teamScore);
void LiveStats_SetCheckSumFromServer(const char *checksum);
bool LiveStats_CompareStatsVsStableBuffer(ControllerIndex_t controllerIndex, bool printErrors);
void LiveStats_SetStatChangedInternal(ControllerIndex_t controllerIndex, unsigned char *statsMsg, int msgLen,
                                      int isMoreComing);
void LiveStorage_WritePlayerStats(ControllerIndex_t controllerIndex);
// name made up: the stats-ready half of LiveStorage_UploadStatsForController's test, which the Store keeps out of line
bool LiveStorage_StatsReadyToWrite(ControllerIndex_t controllerIndex);
int LiveTracker_WriteForAllLocalUsers(int col, int val);
void *dwGetTwitchService(int controllerIndex);  // the service Live_IsUserSignedInToDemonware asks
int bdLobbyService_getStatus(void *service);                // name made up: 2 when connected
struct cachedStatsMsg_t
{
	unsigned char msgBuf[64];
	int bufLen;
};
struct cachedStats_t
{
	cachedStatsMsg_t cachedStatsChanges[64];
	int nextFreeCachedStat;
};
static_assert(sizeof(cachedStats_t) == 0x1104, "cachedStats_t");
T6_STATIC cachedStats_t s_cachedStatsChanges[4] T6_AT("", "s_cachedStatsChanges");
extern const dvar_t *live_statscaching;
extern "C" unsigned int store_143ED8224;  // the game mode bits Com_GameMode_IsMode tests

// ---- inlined helpers -------------------------------------------------------------------------------------------

// The Store reads a bool dvar inline: a bool dvar's byte, else its string as a number.
static bool StoreDvarBool(const dvar_t *dvar)
{
	if (!dvar)
		return false;
	if (dvar->type == DVAR_TYPE_BOOL)
		return dvar->current.enabled;
	return atoi(dvar->current.string) != 0;
}

// 004F0860  client_mp/cl_cgame_mp.cpp:998 (inlined, without its bound assert: B0187)
static const char *CL_GetConfigString(int configStringIndex)
{
	return cls.gameState.stringData + cls.gameState.stringOffsets[configStringIndex];
}

// 006B7DC0  qcommon/com_gamemodes.cpp:119 (inlined): the Store's mode word, a bit per mode
enum GameModes
{
	GAMEMODE_PUBLIC_MATCH = 0,
	GAMEMODE_LEAGUE_MATCH = 6,
};
static bool Com_GameMode_IsMode(GameModes mode)
{
	return (store_143ED8224 & (1u << mode)) != 0;
}

// 00982F30  client/splitscreen.cpp:60 (inlined): one local client, so the first is 0
static bool CL_LocalClient_IsFirstActive(LocalClientNum_t localClientNum)
{
	return localClientNum == LOCAL_CLIENT_0;
}

// 008ADA60  sound/snd.cpp:2576 (inlined)
static int SND_Active()
{
	return g_snd_init;
}

// 008C0D30  sound/snd_public_async.cpp:454 (inlined, without its PIX events)
static void SND_StopSoundAliasOnEnt(SndEntHandle ent, unsigned int alias_name)
{
	if (!SND_Active())
		return;
	SndCommand *cmd = SND_GetNewCommand();
	if (!cmd)
		return;
	cmd->type = SND_COMMAND_STOP_ALIAS;
	cmd->context.stop_alias.ent = ent;
	cmd->context.stop_alias.alias_name = alias_name;
	SND_CommandPush(cmd);
}

// 004B6A20  cgame/cg_sound.cpp:613 (inlined)
static void CG_StopSoundAlias(LocalClientNum_t localClientNum, int entityNum, unsigned int aliasName)
{
	if (aliasName)
		SND_StopSoundAliasOnEnt(CG_SndEntHandle(localClientNum, entityNum), aliasName);
}

// 00847450  clientscript/cscr_vm.cpp:5283 (inlined, without its asserts): room for a value pushed for the next thread
static VariableValue *IncInParam(scriptInstance_t inst)
{
	Scr_ClearOutParams(inst);
	scrVmPub_t *vm = &gScrVmPub[inst];
	if (vm->top == vm->maxstack)
		Sys_Error("Internal script stack overflow");
	++vm->inparamcount;
	return ++vm->top;
}

// 008478E0  clientscript/cscr_vm.cpp (inlined)
static void Scr_AddInt(scriptInstance_t inst, int value)
{
	VariableValue *top = IncInParam(inst);
	top->type = VAR_INTEGER;
	gScrVmPub[inst].top->u.intValue = value;
}

// 00847920  clientscript/cscr_vm.cpp (inlined)
static void Scr_AddFloat(scriptInstance_t inst, float value)
{
	VariableValue *top = IncInParam(inst);
	top->type = VAR_FLOAT;
	gScrVmPub[inst].top->u.floatValue = value;
}

// 00847BB0  clientscript/cscr_vm.cpp (inlined where the Store pushes a stack buffer)
static void Scr_AddStringInline(scriptInstance_t inst, const char *value)
{
	VariableValue *top = IncInParam(inst);
	top->type = VAR_STRING;
	gScrVmPub[inst].top->u.stringValue = SL_GetStringOfSize(value, 0, (unsigned int)strlen(value) + 1);
}

// 00455480  cgame/cg_hudelem.cpp:426 (inlined): the message localized, then its directives replaced. P0118 (B0188): too
// long a message is cut to the string's size, before a directive that wouldn't fit whole. The original left
// hudElemString as it was, whatever that held.
static void CG_TranslateHudElemMessage(LocalClientNum_t localClientNum, const char *message, const char *messageType,
                                       char *hudElemString)
{
	const char *translated = SEH_LocalizeTextMessage(message, messageType, LOCMSG_SAFE);
	unsigned int dstLen = (unsigned int)strlen(translated);
	if (dstLen + 1 > 0x100)
	{
		dstLen = 0xFF;
		for (unsigned int i = dstLen; i-- > 0;)
		{
			if (i + 1 < dstLen && translated[i] == '}' && translated[i + 1] == ']')
				break;
			if (translated[i] == '[' && translated[i + 1] == '{')
			{
				dstLen = i;
				break;
			}
		}
	}
	memcpy(hudElemString, translated, dstLen);
	hudElemString[dstLen] = 0;
	unsigned int searchPos = 0;
	while (ReplaceDirective(localClientNum, &searchPos, &dstLen, hudElemString))
	{
	}
}

// 00466DC0  cgame_mp/cg_main_mp.cpp:1007 (inlined; the Store's cg_gameMessageWidth is the constant 455)
static void CG_GameMessage(LocalClientNum_t localClientNum, const char *msg)
{
	CL_ConsolePrint(localClientNum, 2, msg, 0, 455, 0);
}

// 00466DF0  cgame_mp/cg_main_mp.cpp:1013 (inlined; the Store's cg_gameBoldMessageWidth is the constant 390)
static void CG_BoldGameMessage(LocalClientNum_t localClientNum, const char *msg, int duration)
{
	CL_ConsolePrint(localClientNum, 3, msg, duration, 390, 0);
}

// 004AC720  cgame_mp/cg_servercmds_mp.cpp:1100 (inlined): drops the 0x19 escape characters from a chat line
static void CG_RemoveChatEscapeChar(char *text)
{
	int out = 0;
	for (const char *in = text; *in; ++in)
	{
		if (*in != 0x19)
			text[out++] = *in;
	}
	text[out] = 0;
}

// 006B5D10  qcommon/com_clients.cpp (inlined)
ControllerIndex_t Com_LocalClient_GetControllerIndex(LocalClientNum_t localClientNum);

// 00417790  cgame/cg_ammocounter.cpp:405 (inlined): the slot holding a weapon, or null
static const PlayerHeldWeapon *BG_GetHeldWeaponConst(const playerState_s *ps, Weapon weapon)
{
	if (!weapon.weaponIdx)
		return nullptr;
	for (int slot = 0; slot < 15; ++slot)
	{
		if (ps->heldWeapons[slot].weapon.weaponData == weapon.weaponData)
			return &ps->heldWeapons[slot];
	}
	return nullptr;
}

// 0056CBF0  DynEntity/DynEntity_client.cpp:2833 (inlined, without its asserts: the id and draw type are the host's,
// unchecked: B0174)
static void DynEntCl_DestroyEvent(LocalClientNum_t localClientNum, unsigned short dynEntId, int drawType,
                                  const vec3_t *hitPos, const vec3_t *hitDir)
{
	// P0087 (B0174): the id and draw type come straight from the server command. The server asserts the draw type
	// is a valid DynEntityDrawType (0 or 1) and the id is below cm.dynEntCount[drawType]; the Store built the
	// asserts out, so an out-of-range value would index the def, client and pose lists far outside their bounds.
	if (drawType < 0 || drawType > 1 || dynEntId >= cm.dynEntCount[drawType])
		return;
	if (!DynEntCl_EventNeedsProcessed(localClientNum, 0x3FF))
		return;
	DynEntityDef *dynEntDef = &cm.dynEntDefList[drawType][dynEntId];
	DynEntityClient *dynEntClient = &cm.dynEntClientList[drawType][dynEntId];
	dynEntClient->flags &= ~2;
	DynEntCl_Unlink(dynEntId, drawType);
	DynEntityPose *pose = &cm.dynEntPoseList[drawType][dynEntId];
	vec3_t axis[3];
	if (dynEntDef->destroyFx || dynEntDef->destroyPieces)
		UnitQuatToAxis(pose->quat, (float (*)[3])axis);
	if (dynEntDef->destroyFx && CL_LocalClient_IsActive(LOCAL_CLIENT_0))
		FX_PlayOrientedEffect(LOCAL_CLIENT_0, dynEntDef->destroyFx, cgArray->time, (const vec3_t *)pose->origin, axis);
	if (XModelPieces *pieces = dynEntDef->destroyPieces)
	{
		// DynEntPieces_SpawnPieces 005763F0 (inlined)
		for (int pieceIndex = 0; pieceIndex < pieces->numpieces; ++pieceIndex)
			DynEntPieces_SpawnPiece(localClientNum, pieces->pieces[pieceIndex].model,
			                        &pieces->pieces[pieceIndex].offset, (const vec3_t *)pose->origin, axis, hitPos,
			                        hitDir);
	}
	if (dynEntDef->destroySound)
		CG_PlaySound(localClientNum, 0x3FE, (const vec3_t *)pose->origin, 0, false, 1.0f, dynEntDef->destroySound);
	DynEntCl_TurnOffLight(dynEntDef);
}

// 004AD1B0  cgame_mp/cg_servercmds_mp.cpp:1887 (inlined)
static void CG_ParseExploderCommand(LocalClientNum_t localClientNum, int exploderId)
{
	const unsigned __int64 activate = cg_scr_mp_data.activateexploder;
	unsigned __int64 handle = cg_scr_mp_data.deactivateexploder;
	if (!CL_LocalClient_IsFirstActive(localClientNum) || !activate || !handle)
		return;
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, exploderId < 0 ? -exploderId : exploderId);
	if (exploderId > 0)
		handle = activate;
	Scr_FreeThread(SCRIPTINSTANCE_CLIENT, Scr_ExecThread(SCRIPTINSTANCE_CLIENT, handle, 1));
}

// 004AC450  cgame_mp/cg_servercmds_mp.cpp:826 (inlined)
static void CG_ParseAirsupport(LocalClientNum_t localClientNum, float x, float y, float z, int yaw, const char *type,
                               const char *teamFaction, const char *team, int owner, const char *exitType,
                               int serverTime, int height)
{
	if (!cg_scr_mp_data.airsupport)
		return;
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, height);
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, serverTime);
	Scr_AddString(SCRIPTINSTANCE_CLIENT, exitType);
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, owner);
	Scr_AddString(SCRIPTINSTANCE_CLIENT, teamFaction);
	Scr_AddString(SCRIPTINSTANCE_CLIENT, team);
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, yaw);
	Scr_AddString(SCRIPTINSTANCE_CLIENT, type);
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, z);
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, y);
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, x);
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, localClientNum);
	Scr_FreeThread(SCRIPTINSTANCE_CLIENT, Scr_ExecThread(SCRIPTINSTANCE_CLIENT, cg_scr_mp_data.airsupport, 12));
}

// 004AC330  cgame_mp/cg_servercmds_mp.cpp:764 (inlined; the system's index is the host's, unchecked: B0175)
static void CG_ParseClientSystemStateChange(LocalClientNum_t localClientNum, int sysIndex, const char *pState)
{
	if (!cg_scr_data.clientsysstatechange || !gScrVarPub[SCRIPTINSTANCE_CLIENT].timeArrayId)
		return;
	// P0087 (B0175): sysIndex comes from the server command and reaches CL_GetConfigString as sysIndex + 1000,
	// which the Store inlines without its MAX_CONFIGSTRINGS assert (B0187). Reject an index that wouldn't name a
	// valid config string (0 .. MAX_CONFIGSTRINGS), as the server's assert required.
	if (sysIndex < 0 || sysIndex + 1000 >= 0xAF5)
		return;
	const char *state = Info_ValueForKey(pState, "s");
	char str[1024];
	str[0] = 0;
	if (state)
	{
		I_strncpyz(str, state, sizeof(str));
		for (unsigned int i = 0; i < strlen(str); ++i)
		{
			if (str[i] == '!')
				str[i] = ' ';
		}
	}
	Scr_AddStringInline(SCRIPTINSTANCE_CLIENT, str);
	Scr_AddString(SCRIPTINSTANCE_CLIENT, Info_ValueForKey(CL_GetConfigString(sysIndex + 1000), "n"));
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, localClientNum);
	Scr_FreeThread(SCRIPTINSTANCE_CLIENT,
	               Scr_ExecThread(SCRIPTINSTANCE_CLIENT, cg_scr_data.clientsysstatechange, 3));
}

// 004AD490  cgame_mp/cg_servercmds_mp.cpp:1986 (inlined, CG_ClearBlur 00437580 with it)
static void CG_BlurServerCommand(LocalClientNum_t localClientNum)
{
	const int time = atoi(Cmd_Argv(1));
	const float endBlur = (float)atof(Cmd_Argv(2));
	const BlurTime timeType = (BlurTime)atoi(Cmd_Argv(3));
	const BlurPriority priority = (BlurPriority)atoi(Cmd_Argv(4));
	if (!time && endBlur <= 0.0f && timeType == BLUR_TIME_RELATIVE && priority == BLUR_PRIORITY_NONE)
	{
		ScreenBlur *blur = &s_screenBlur[localClientNum];
		blur->timeStart = 0;
		blur->timeEnd = 0;
		blur->start = 0.0f;
		blur->end = 0.0f;
		blur->radius = 0.0f;
		blur->priority = BLUR_PRIORITY_NONE;
		return;
	}
	CG_Blur(localClientNum, time, endBlur, timeType, priority);
}

// 004AD580  cgame_mp/cg_servercmds_mp.cpp:2011 (inlined, CG_StartFadingBlur 004374F0 with it)
static void CG_StartFadingBlurServerCommand(LocalClientNum_t localClientNum)
{
	const int time = atoi(Cmd_Argv(1));
	const float blurValue = (float)atof(Cmd_Argv(2));
	ScreenBlur *blur = &s_screenBlur[localClientNum];
	if (blur->priority > BLUR_PRIORITY_SCRIPT)
		return;
	const cg_t *cgameGlob = cgArray;
	blur->timeStart = cgameGlob->time;
	blur->start = blurValue;
	blur->timeEnd = cgameGlob->time + 50 + time;
	blur->end = 0.0f;
	blur->priority = BLUR_PRIORITY_SCRIPT;
	blur->time = BLUR_TIME_RELATIVE;
}

// 004AD0F0  cgame_mp/cg_servercmds_mp.cpp:1857 (inlined, CG_Burn 004375C0 with it, its print gone)
static void CG_BurnServerCommand(LocalClientNum_t localClientNum)
{
	const int durationMS = atoi(Cmd_Argv(1));
	if (!durationMS)
	{
		CG_ClearBurn(localClientNum);
		return;
	}
	const cg_t *cgameGlob = cgArray;
	s_screenBurn[localClientNum].startTime = cgameGlob->time;
	s_screenBurn[localClientNum].endTime = cgameGlob->time + durationMS;
	s_screenBurn[localClientNum].localClientNum = localClientNum;
	CG_SetupFlameFX(localClientNum, 1);
}

// 004AD150  cgame_mp/cg_servercmds_mp.cpp:1872 (inlined, CG_Electrified 004372B0 with it, its print gone)
static void CG_ElectrifiedServerCommand(LocalClientNum_t localClientNum)
{
	const int durationMS = atoi(Cmd_Argv(1));
	if (!durationMS)
	{
		CG_ClearElectrified(localClientNum);
		return;
	}
	const cg_t *cgameGlob = cgArray;
	s_screenElectrified[localClientNum].startTime = cgameGlob->time;
	s_screenElectrified[localClientNum].endTime = cgameGlob->time + durationMS;
	s_screenElectrified[localClientNum].localClientNum = localClientNum;
	CG_SetupElectrifiedFX(localClientNum, 1);
}

// 004AD220  cgame_mp/cg_servercmds_mp.cpp:1919 (inlined)
static void CG_WaterDropsServerCommand(LocalClientNum_t localClientNum)
{
	const int count = atoi(Cmd_Argv(1));
	cg_t *cgameGlob = CG_GetLocalClientGlobals(localClientNum);
	int stopTime = cgameGlob->time;
	if (count > 0)
	{
		cgameGlob->waterDropStartTime = stopTime;
		stopTime = 0x7FFFFFFF;
		cgameGlob->waterDropCount = count;
	}
	cgameGlob->waterDropStopTime = stopTime;
}

// 00741C70  universal/com_encode.cpp:61 (inlined): Com_DecodeYEnc: '=' escapes the next character (less 0x40), every character is stored less
// 0x2A; 0 when the message overflows maxLen.
static int Com_DecodeYEnc(const char *in, unsigned char *out, int maxLen)
{
	int len = 0;
	bool escaped = false;
	for (; *in; ++in)
	{
		char c = *in;
		if (!escaped && c == '=')
		{
			escaped = true;
			continue;
		}
		if (len == maxLen)
			return 0;
		if (escaped)
		{
			c -= 0x40;
			escaped = false;
		}
		out[len++] = (unsigned char)(c - 0x2A);
	}
	return len;
}

// 008DFD50  live/live_stats.cpp:1434 (inlined, without its high-water mark)
static void LiveStats_SetStatChanged(ControllerIndex_t controllerIndex, const char *hexMsg, int isMoreComing)
{
	cachedStats_t *cache = &s_cachedStatsChanges[controllerIndex];
	if (cache->nextFreeCachedStat < 64)
	{
		cachedStatsMsg_t *msg = &cache->cachedStatsChanges[cache->nextFreeCachedStat++];
		msg->bufLen = Com_DecodeYEnc(hexMsg + 1, msg->msgBuf, 64);  // past the 'y'
	}
	else
	{
		Com_Error(ERR_DROP, "EXE_PATCH_STATSOVERFLOW");
	}
	if (isMoreComing)
		return;
	for (int i = 0; i < cache->nextFreeCachedStat; ++i)
		LiveStats_SetStatChangedInternal(controllerIndex, cache->cachedStatsChanges[i].msgBuf,
		                                 cache->cachedStatsChanges[i].bufLen, i != cache->nextFreeCachedStat - 1);
	cache->nextFreeCachedStat = 0;
}

// 008DFE60  live/live_stats.cpp:1467 (inlined)
static void LiveStats_SetStatChangedNoCache(ControllerIndex_t controllerIndex, const char *hexMsg, int isMoreComing)
{
	unsigned char tmpBuf[64];
	const int msgLen = Com_DecodeYEnc(hexMsg, tmpBuf, 64);
	LiveStats_SetStatChangedInternal(controllerIndex, tmpBuf, msgLen, isMoreComing);
}

// 0068DD90  live/live_dedicated.cpp:896 and 008C9A70  live/live.cpp:788 (inlined): the controller signed in, and its DemonWare lobby connected. The
// lobby's state is 8 bytes before each controller's s_winUserData record (store_primaryDemonwareState for controller
// 0): the record's true start isn't mapped, so it is read at that offset.
static bool Live_Base_IsConnectedInline(ControllerIndex_t controllerIndex)
{
	return s_winUserData[controllerIndex].signInState > 0;
}
static bool Live_IsUserSignedInToDemonware(ControllerIndex_t controllerIndex)
{
	if (s_winUserData[controllerIndex].signInState != 2)
		return false;
	if (reinterpret_cast<const int *>(&s_winUserData[controllerIndex])[-2] != 6)
		return false;
	return bdLobbyService_getStatus(dwGetTwitchService(controllerIndex)) == 2;
}

// 008E8DE0  live/live_storage.cpp:5168 (inlined)
static void LiveStorage_UploadStatsForController(ControllerIndex_t controllerIndex)
{
	if (Live_Base_IsConnectedInline(controllerIndex) && Live_IsUserSignedInToDemonware(controllerIndex) &&
	    LiveStorage_StatsReadyToWrite(controllerIndex))
		LiveStorage_WritePlayerStats(controllerIndex);
}

// ---- the dispatcher --------------------------------------------------------------------------------------------

// 004AEA10  cgame_mp/cg_servercmds_mp.cpp:2079 (Store MP 140155C50, ZM 140158DB0)
// Runs the reliable command the server sent: its first character picks the handler.
void CG_DeployServerCommand(LocalClientNum_t localClientNum)
{
	cg_t *cgameGlob = CG_GetLocalClientGlobals(localClientNum);
	char hudElemString[0x400];
	char text[0x80];
	switch (*Cmd_Argv(0))
	{
	case '#':
		store_Live_GiveAchievement(Cmd_Argv(1));
		break;
	case '(':
		CG_BlurServerCommand(localClientNum);
		break;
	case ')':
		CG_TranslateHudElemMessage(localClientNum, Cmd_Argv(1), "announcement message", hudElemString);
		if (Cmd_Argc() > 2)
			CG_BoldGameMessage(localClientNum, hudElemString, atoi(Cmd_Argv(2)));
		else
			CG_BoldGameMessage(localClientNum, hudElemString, 0);
		break;
	case '+':
	case 'j':
		// the Store drops the server's cg_teamChatsOnly test and its echo to the console
		I_strncpyz(text,
		           SEH_LocalizeTextMessage(Cmd_Argv(1), *Cmd_Argv(0) == '+' ? "chat message" : "team chat message",
		                                   LOCMSG_SAFE),
		           sizeof(text));
		CG_RemoveChatEscapeChar(text);
		CG_AddToTeamChat(localClientNum, text);
		break;
	case '0':
		CG_ParseClientSystemStateChange(localClientNum, atoi(Cmd_Argv(1)), Cmd_Argv(2));
		break;
	case '2':
		CG_ConfigStringModified(localClientNum);
		break;
	case '7':
	{
		const unsigned short dynEntId = (unsigned short)atoi(Cmd_Argv(1));
		const int drawType = atoi(Cmd_Argv(2));
		vec3_t pos, dir;
		pos.v[2] = (float)atof(Cmd_Argv(5));
		pos.v[1] = (float)atof(Cmd_Argv(4));
		pos.v[0] = (float)atof(Cmd_Argv(3));
		dir.v[2] = (float)atof(Cmd_Argv(8));
		dir.v[1] = (float)atof(Cmd_Argv(7));
		dir.v[0] = (float)atof(Cmd_Argv(6));
		DynEntCl_DestroyEvent(localClientNum, dynEntId, drawType, &pos, &dir);
		break;
	}
	case ':':
		CG_ParseExploderCommand(localClientNum, atoi(Cmd_Argv(1)));
		break;
	case ';':
		CG_TranslateHudElemMessage(localClientNum, Cmd_Argv(1), "game message", hudElemString);
		CG_GameMessage(localClientNum, hudElemString);
		break;
	case '<':
		CG_TranslateHudElemMessage(localClientNum, Cmd_Argv(1), "bold game message", hudElemString);
		CG_BoldGameMessage(localClientNum, hudElemString, 0);
		break;
	case '?':
		CG_MenuShowNotify(localClientNum, atoi(Cmd_Argv(1)));
		break;
	case '@':
		UI_CloseInGameMenu(localClientNum);
		break;
	case 'B':
		// LocalSound 004ACDF0 (inlined): the Store neither prints a wrong count nor dumps the reliable commands
		if (Cmd_Argc() == 2)
			CG_PlaySound(localClientNum, cgArray->nextSnap->ps.clientNum, nullptr, 0, false, 1.0f,
			             atoi(Cmd_Argv(1)));
		break;
	case 'C':
		// LocalSoundStop 004ACE90 (inlined)
		if (Cmd_Argc() == 2)
		{
			const unsigned int aliasName = atoi(Cmd_Argv(1));
			if (aliasName)
				CG_StopSoundAlias(localClientNum, cgArray->nextSnap->ps.clientNum, aliasName);
		}
		break;
	case 'D':
		store_UI_OpenInGameMenu(localClientNum);
		break;
	case 'J':
		CG_MapRestart(localClientNum, 0);
		break;
	case 'M':
		// CG_CloseScriptMenu 004ACB20 (inlined, UI_ClosePopupScriptMenu 007118C0 with it)
		if (uiInfoArray[0].currentMenuType == UIMENU_SCRIPT_POPUP)
		{
			uiInfoArray[0].allowScriptMenuResponse = true;
			UI_CloseFocusedMenu(localClientNum);
			uiInfoArray[0].allowScriptMenuResponse = true;
		}
		cg_waitingScriptMenu[localClientNum].name[0] = 0;
		break;
	case 'N':
	{
		// CG_OpenScriptMenu 004AC960 (inlined): the Store opens the menu through the LUI and prints nothing
		const int menuIndex = atoi(Cmd_Argv(1));
		if ((unsigned int)menuIndex <= 0x1F)
		{
			const char *menuName = CL_GetConfigString(menuIndex + 0x80A);
			if (*menuName)
			{
				const char *mouse = Cmd_Argc() > 2 ? Cmd_Argv(2) : nullptr;
				store_LUI_OpenScriptMenu(localClientNum, menuName, !(mouse && *mouse));
				break;
			}
		}
		Cbuf_AddText(localClientNum, va("cmd mr %i bad\n", menuIndex));
		break;
	}
	case 'O':
		if (Cmd_Argc() > 2 && !I_stricmp(Cmd_Argv(2), "TO") &&
		    (Com_GameMode_IsMode(GAMEMODE_PUBLIC_MATCH) || Com_GameMode_IsMode(GAMEMODE_LEAGUE_MATCH)))
			LiveTracker_WriteForAllLocalUsers(0x5A - Com_GameMode_IsMode(GAMEMODE_PUBLIC_MATCH), 1);
		CG_TranslateHudElemMessage(localClientNum, Cmd_Argv(1), "game message", hudElemString);
		CG_GameMessage(localClientNum, hudElemString);
		break;
	case 'U':
		CG_MapRestart(localClientNum, 1);
		break;
	case 'V':
	{
		char type[2], teamFaction[2], team[2], exitType[2];
		I_strncpyz(type, Cmd_Argv(5), sizeof(type));
		I_strncpyz(teamFaction, Cmd_Argv(6), sizeof(teamFaction));
		I_strncpyz(team, Cmd_Argv(7), sizeof(team));
		I_strncpyz(exitType, Cmd_Argv(9), sizeof(exitType));
		const int height = atoi(Cmd_Argv(11));
		const int serverTime = atoi(Cmd_Argv(10));
		const int owner = atoi(Cmd_Argv(8));
		const int yaw = atoi(Cmd_Argv(4));
		const float z = (float)atof(Cmd_Argv(3));
		const float y = (float)atof(Cmd_Argv(2));
		const float x = (float)atof(Cmd_Argv(1));
		CG_ParseAirsupport(localClientNum, x, y, z, yaw, type, teamFaction, team, owner, exitType, serverTime, height);
		break;
	}
	case 'W':
		CG_BurnServerCommand(localClientNum);
		break;
	case 'X':
		CG_ScrCamera(localClientNum, atoi(Cmd_Argv(1)));
		break;
	case 'Y':
		CG_ElectrifiedServerCommand(localClientNum);
		break;
	case '\\':
	{
		// P0087 (B0176): the Store inlines BG_GetWeaponDef without its range assert, so an index past the loaded
		// weapons gives a null variant def and ->weapDef->offhandClass is a null dereference. The 256-entry
		// bg_weaponVariantDefs is zeroed, so every slot past the last parsed weapon (which the server's assert
		// bounds with bg_lastParsedWeaponIndex) is null: a null-check on the variant def and its weapDef rejects
		// exactly those indices, without needing the parsed-weapon count.
		Weapon weapon;
		weapon.weaponData = atoi(Cmd_Argv(1));
		if (!weapon.weaponIdx)
		{
			CG_SetEquippedOffHand(localClientNum, weapon);
			break;
		}
		if (!bg_weaponVariantDefs[weapon.weaponIdx] || !bg_weaponVariantDefs[weapon.weaponIdx]->weapDef)
			break;
		if (BG_GetWeaponDef(weapon)->offhandClass)
			CG_SetEquippedOffHand(localClientNum, weapon);
		break;
	}
	case '^':
		I_strncpyz(text, Cmd_Argv(1), sizeof(text));
		CG_SetClientDvarFromServer(cgameGlob, atoi(text), Cmd_Argv(2));
		break;
	case '_':
	{
		const int teamScore = atoi(Cmd_Argv(2));
		const int outcome = atoi(Cmd_Argv(1));
		League_ApplyOutcome(Com_LocalClient_GetControllerIndex(localClientNum), outcome, teamScore);
		break;
	}
	case 'c':
		// six numbers read and dropped (the server's handler is as empty)
		atof(Cmd_Argv(3));
		atof(Cmd_Argv(2));
		atof(Cmd_Argv(1));
		atof(Cmd_Argv(6));
		atof(Cmd_Argv(5));
		atof(Cmd_Argv(4));
		break;
	case 'd':
		CG_StartFadingBlurServerCommand(localClientNum);
		break;
	case 'e':
		if (StoreDvarBool(live_statscaching))
		{
			const int isMoreComing = atoi(Cmd_Argv(1));
			LiveStats_SetStatChanged(Com_LocalClient_GetControllerIndex(localClientNum), Cmd_Argv(2), isMoreComing);
		}
		else
		{
			const int isMoreComing = atoi(Cmd_Argv(1));
			LiveStats_SetStatChangedNoCache(Com_LocalClient_GetControllerIndex(localClientNum), Cmd_Argv(2),
			                                isMoreComing);
		}
		break;
	case 'f':
		LiveStats_SetCheckSumFromServer(Cmd_Argv(1));
		break;
	case 'h':
	{
		Weapon weapon;
		weapon.weaponData = atoi(Cmd_Argv(1));
		if (BG_GetHeldWeaponConst(&cgameGlob->nextSnap->ps, weapon))
			CG_SelectWeaponIndex(localClientNum, &cgameGlob->nextSnap->ps, weapon);
		break;
	}
	case 'i':
	{
		// P0087 (B0177): the Store writes teamScores[team] with the team from the command and no range check. The
		// server asserts team in [0, TEAM_NUM_TEAMS); bound it so the write stays inside the 10-entry array.
		const int score = atoi(Cmd_Argv(2));
		const int team = atoi(Cmd_Argv(1));
		if (team >= 0 && team < 10)
			cgArray->teamScores[team] = score;
		break;
	}
	case 'm':
	case 'n':
		// the Store drops 'm''s leaderboard upload: both letters compare and upload the stats
		LiveStats_CompareStatsVsStableBuffer(Com_LocalClient_GetControllerIndex(localClientNum), true);
		LiveStorage_UploadStatsForController(Com_LocalClient_GetControllerIndex(localClientNum));
		break;
	case 'o':
	{
		const int duration = atoi(Cmd_Argv(2));
		CG_VisionSetStartLerp_To(localClientNum, 1, 2, Cmd_Argv(1), duration);  // the server's, linearly
		break;
	}
	case 'p':
		CG_WaterDropsServerCommand(localClientNum);
		break;
	case 'r':
		// CG_SetWorldFogActiveBank 00437120 (inlined)
		cgArray->refdef.worldFogMode = (unsigned short)atoi(Cmd_Argv(1));
		break;
	case 's':
	{
		// CG_UpdateFov 0045BF60 (inlined, Dvar_GetFloat with it)
		const float value = CG_GetDefaultFovForView(localClientNum);
		float current = 0.0f;
		if (cg_fov)
		{
			if (cg_fov->type == DVAR_TYPE_FLOAT)
				current = cg_fov->current.value;
			else if (cg_fov->type == DVAR_TYPE_INT)
				current = (float)cg_fov->current.integer;
			else
				current = (float)atof(cg_fov->current.string);
		}
		if (current != value)
			Dvar_SetFloatFromSource(cg_fov, value, DVAR_SOURCE_INTERNAL);
		break;
	}
	default:
		break;
	}
}

#endif
