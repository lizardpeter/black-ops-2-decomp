// lui/lui_cod_functions.cpp: the Engine functions of the LUI menus about the match being played, demos, dvars, input,
// files and the menus themselves (Store builds; lui_cod_functions_store.cpp says where the names are from)
#ifdef T6_STORE

#include "t6_static.h"
#include "bgame/bg_public.h"
#include "cgame/cg_local.h"
#include "cgame_mp/cg_local_mp.h"
#include "client/cl_parse.h"
#include "client/client.h"
#include "demo/demo.h"
#include "game/gamerprofile.h"
#include "gfx_d3d/r_vidconfig.h"
#include "live/live.h"
#include "live/live_sessions.h"
#include "live/live_stats_store.h"
#include "lui/lui_cod_functions_store.h"
#include "ui/ui.h"
#include "ui/ui_codtv_store.h"
#include "win32/win_gamepad.h"
#include "universal/com_stringtable_store.h"

extern vidConfig_t vidConfig;
extern GamePad s_gamePads[] __asm__("t6s@win32/win_gamepad.cpp@@s_gamePads");
extern LiveSystemUi s_systemUi[] __asm__("t6s@live/live_win.cpp@@s_systemUi");  // by controller
extern cg_t *cgArray;
extern const char *s_teamNames[];
extern "C" bool store_uiRefresh_luiDirty;
extern bool s_blockGameFromKeyEvent;  // name made up: LUI_CoD_BlockGameFromKeyEvent's
extern bool s_forceMouseRootFull;     // name made up
extern char s_errorString[0x4000];    // name made up: the text of an error popup
extern int ui_serverRefreshTime;       // name made up: 0 while the server list isn't refreshing
extern int ui_serverRefreshStart;      // name made up
extern "C" int store_uiRefresh_refreshDeadline;
extern "C" const dvar_t *ui_netSource;
extern "C" uiInfo_s store_uiRefresh_info;
extern const dvar_t *ui_scrollSpeed;
extern const dvar_t *loc_language;
#pragma push_macro("T6_SOURCE")
#undef T6_SOURCE
#define T6_SOURCE "stringed/stringed_hooks.cpp"
T6_STATIC languageInfo_t g_languages[16] T6_AT("", "g_languages");
#pragma pop_macro("T6_SOURCE")

void UI_ClearErrors();
void UI_PlaySound(LocalClientNum_t localClientNum, const char *aliasName);
void sub_1404071C0(LocalClientNum_t localClientNum, int menu);  // the console's UI_SetActiveMenu
void UI_StartServer(LocalClientNum_t localClientNum);
void UI_JoinServer(LocalClientNum_t localClientNum, UIContextIndex_t contextIndex, int index);
void UI_StartServerRefresh(LocalClientNum_t localClientNum, int full);
void UI_BuildServerDisplayList(LocalClientNum_t localClientNum, uiInfo_s *uiInfo, int force);
void UI_PushServerListToLUI(lua_State *luaVM);
const char *UI_Sessions_GetLineText(int line);
void GamerProfile_SaveChanges(ControllerIndex_t controllerIndex);
int GamerProfile_GetInt(profile_setting settingID, ControllerIndex_t controllerIndex);
int CL_GetUserMaxPlayerSetting(ControllerIndex_t controllerIndex);
int CL_GetClientName(LocalClientNum_t localClientNum, int index, char *buf, int size, bool addClanName);
int CL_GetClientClanName(LocalClientNum_t localClientNum, int index, char *buf, int size);
void CG_SelectWeaponIndex(LocalClientNum_t localClientNum, const playerState_s *ps, Weapon weapon);
void R_UI3D_SetupTextureWindow(int windowId, float x, float y, float w, float h);
int UI_GetNumTextLines(LocalClientNum_t localClientNum, const char *text, Font_s *font, float scale,
                       float width);  // name made up; the client isn't read
int Menus_OpenByName(LocalClientNum_t localClientNum, UiContext *dc, const char *p);
Material *Material_RegisterHandle(const char *name, int imageTrack, bool errorIfMissing, int waitTime);
extern Material *store_defaultMaterial;
extern int store_demoDownloadPhase;
extern int store_demoDownloadWriter;
extern int store_demoDownloadSize;  // name made up: with the 0x10000 bytes of its last part
extern const char *szWeapTypeNames[];
extern "C" int store_uiRefresh_menuType;
void Cbuf_ExecuteBuffer(LocalClientNum_t localClientNum, ControllerIndex_t controllerIndex, struct itemDef_s *item,
                        const char *buffer);
bool CG_IsScoreboardDisplayed(LocalClientNum_t localClientNum);
void CG_ScoresUp(LocalClientNum_t localClientNum);
char *va(const char *format, ...);
int Com_sprintf(char *dest, int size, const char *fmt, ...);
const char *LiveStats_GetGameTypeName(int index);
void UI_FeederSelection(LocalClientNum_t localClientNum, UIContextIndex_t contextIndex, float feederID, int index);
const char *HardwareProfile_GetValueAsString(const char *name);
void HardwareProfile_SetValue(const char *name, const char *value);  // these four names made up
void HardwareProfile_Save();
void HardwareProfile_ApplyToDvars();
void HardwareProfile_SyncWithDvars();
int GamerProfile_GetInt(const char *name, ControllerIndex_t controllerIndex);
int CG_GetMatchScoreboardClientCount(LocalClientNum_t localClientNum, team_t team);
bool BG_GetFactionColor(const char *factionName, vec4_t &color);
bool Demo_IsStreamingFinished();
bool R_Cinematic_IsPreloading(int playbackId);  // name made up
void Dvar_SetFromStringFromSource(const dvar_t *dvar, const char *string, DvarSetSource source);
const dvar_t *_Dvar_RegisterString(const char *dvarName, const char *value, unsigned int flags);

// 006B60F0  qcommon/com_clients.cpp:461 (inlined)
static inline LocalClientNum_t ControllerIndex_GetLocalClientNumInline(ControllerIndex_t controllerIndex)
{
	for (int i = 0; i < MAX_LOCAL_CLIENTS; ++i)
	{
		if (clientGameStates[i].controllerIndex == controllerIndex)
			return clientGameStates[i].localClientNum;
	}
	return INVALID_LOCAL_CLIENT;
}

namespace LUI
{
void LUI_CoD_LockInput(ControllerIndex_t controllerIndex, bool lock);

// 1406BAED0  "LastInput_Gamepad"
luiReturnCount_e LUI_CoD_LuaCall_LastInput_Gamepad(lua_State *luaVM)
{
	lua_pushboolean(luaVM, clientGameStates[primaryLocalClient].lastInput == LAST_INPUT_GAMEPAD);
	return LUI_RETURN_1;
}

// 1406BCC80  "LockInput" (controller, whether)
luiReturnCount_e LUI_CoD_LuaCall_LockInput(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	LUI_CoD_LockInput(controllerIndex, lua_toboolean(luaVM, 2) != 0);
	return LUI_RETURN_0;
}

// 1406BCD80  "SetUIActive" (controller, whether), with LUI_CoD_SetUIActive inlined
luiReturnCount_e LUI_CoD_LuaCall_SetUIActive(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	s_systemUi[controllerIndex].uiActive = lua_toboolean(luaVM, 2) != 0;
	return LUI_RETURN_0;
}

// 1406BCDC0  "BlockGameFromKeyEvent"
luiReturnCount_e LUI_CoD_LuaCall_BlockGameFromKeyEvent(lua_State *)
{
	s_blockGameFromKeyEvent = true;
	return LUI_RETURN_0;
}

// 1406BCDD0  "BlurWorld" (controller, amount), with LUI_CoD_BlurWorld inlined
luiReturnCount_e LUI_CoD_LuaCall_BlurWorld(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	s_systemUi[controllerIndex].blur = lua_tonumber(luaVM, 2);
	return LUI_RETURN_0;
}

// 1406D2CC0  "EventProcessed"
luiReturnCount_e LUI_CoD_LuaCall_EventProcessed(lua_State *)
{
	store_uiRefresh_luiDirty = false;
	return LUI_RETURN_0;
}

// 1406D33E0  "SetForceMouseRootFull"
luiReturnCount_e LUI_CoD_LuaCall_SetForceMouseRootFull(lua_State *luaVM)
{
	s_forceMouseRootFull = lua_toboolean(luaVM, 1) != 0;
	return LUI_RETURN_0;
}

// 1406BD290  "GetAspectRatio"
luiReturnCount_e LUI_CoD_LuaCall_GetAspectRatio(lua_State *luaVM)
{
	lua_pushnumber(luaVM, cls.vidConfig.aspectRatioWindow);
	return LUI_RETURN_1;
}

// 1406D3970  "IsHiDef"
luiReturnCount_e LUI_CoD_LuaCall_IsHiDef(lua_State *luaVM)
{
	lua_pushboolean(luaVM, vidConfig.isHiDef != 0);
	return LUI_RETURN_1;
}

// 1406C1760  "ClearError"
luiReturnCount_e LUI_CoD_LuaCall_ClearError(lua_State *)
{
	UI_ClearErrors();
	return LUI_RETURN_0;
}

// 1406D0970  "ClearErrorString"
luiReturnCount_e LUI_CoD_LuaCall_ClearErrorString(lua_State *)
{
	s_errorString[0] = '\0';
	return LUI_RETURN_0;
}

// 1406D0980  "GetErrorString"
luiReturnCount_e LUI_CoD_LuaCall_GetErrorString(lua_State *luaVM)
{
	lua_pushstring(luaVM, s_errorString[0] ? s_errorString : nullptr);
	return LUI_RETURN_1;
}

// 1406D3250  "SaveHardwareProfile"
luiReturnCount_e LUI_CoD_LuaCall_SaveHardwareProfile(lua_State *)
{
	HardwareProfile_Save();
	return LUI_RETURN_0;
}

// 1406D3260  "ApplyHardwareProfileSettings"
luiReturnCount_e LUI_CoD_LuaCall_ApplyHardwareProfileSettings(lua_State *)
{
	HardwareProfile_ApplyToDvars();
	return LUI_RETURN_0;
}

// 1406D32E0  "SyncHardwareProfileWithDvars"
luiReturnCount_e LUI_CoD_LuaCall_SyncHardwareProfileWithDvars(lua_State *)
{
	HardwareProfile_SyncWithDvars();
	return LUI_RETURN_0;
}

// 1406D3210  "SetHardwareProfileValue" (name, value)
luiReturnCount_e LUI_CoD_LuaCall_SetHardwareProfileValue(lua_State *luaVM)
{
	const char *name = lua_tostring(luaVM, 1);
	HardwareProfile_SetValue(name, lua_tostring(luaVM, 2));
	return LUI_RETURN_0;
}

// 1406D31B0  "GetHardwareProfileValueAsString" (name)
luiReturnCount_e LUI_CoD_LuaCall_GetHardwareProfileValueAsString(lua_State *luaVM)
{
	lua_pushstring(luaVM, HardwareProfile_GetValueAsString(lua_tostring(luaVM, 1)));
	return LUI_RETURN_1;
}

// 1406BB5B0  "GetProfileVarInt" (controller, name)
luiReturnCount_e LUI_CoD_LuaCall_GetProfileVarInt(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const char *name = lua_tostring(luaVM, 2);
	lua_pushnumber(luaVM, (float)GamerProfile_GetInt(name, controllerIndex));
	return LUI_RETURN_1;
}

// 1406BB460  "SetDvar" (name, value): one that isn't there is made, with the script's flag
luiReturnCount_e LUI_CoD_LuaCall_SetDvar(lua_State *luaVM)
{
	enum { DVAR_FROM_SCRIPT = 0x4000 };  // name made up
	const char *name = lua_tostring(luaVM, 1);
	const char *value = lua_tostring(luaVM, 2);
	if (name && *name)
	{
		if (dvar_t *dvar = Dvar_FindMalleableVar(name))
		{
			Dvar_SetFromStringFromSource(dvar, value, DVAR_SOURCE_INTERNAL);
			return LUI_RETURN_0;
		}
	}
	_Dvar_RegisterString(name, value, DVAR_FROM_SCRIPT);
	return LUI_RETURN_0;
}

// 1406BB410  "ResetDvar" (name)
luiReturnCount_e LUI_CoD_LuaCall_ResetDvar(lua_State *luaVM)
{
	const char *name = lua_tostring(luaVM, 1);
	if (name && *name)
	{
		if (dvar_t *dvar = Dvar_FindMalleableVar(name))
			Dvar_SetVariant(dvar, dvar->reset, DVAR_SOURCE_INTERNAL);
	}
	return LUI_RETURN_0;
}

// 1406C8D30  "SetCustomElementScrollSpeed": with one argument, a number
luiReturnCount_e LUI_CoD_LuaCall_SetCustomElementScrollSpeed(lua_State *luaVM)
{
	if (lua_gettop(luaVM) == 1 && lua_isnumber(luaVM, 1))
		Dvar_SetIntFromSource(ui_scrollSpeed, lua_tointeger(luaVM, 1), DVAR_SOURCE_INTERNAL);
	return LUI_RETURN_0;
}

// 1406BB130  "PlaySound"
luiReturnCount_e LUI_CoD_LuaCall_PlaySound(lua_State *luaVM)
{
	const LocalClientNum_t localClientNum = primaryLocalClient;
	UI_PlaySound(localClientNum, lua_tostring(luaVM, 1));
	return LUI_RETURN_0;
}

// 1406BFDD0  "SetActiveMenu" (controller, menu)
luiReturnCount_e LUI_CoD_LuaCall_SetActiveMenu(lua_State *luaVM)
{
	const LocalClientNum_t localClientNum = ControllerIndex_GetLocalClientNumInline(LUI_ToController(luaVM, 1));
	sub_1404071C0(localClientNum, lua_tointeger(luaVM, 2));
	return LUI_RETURN_0;
}

// 1406C17C0  "StartServer" (controller)
luiReturnCount_e LUI_CoD_LuaCall_StartServer(lua_State *luaVM)
{
	UI_StartServer(ControllerIndex_GetLocalClientNumInline(LUI_ToController(luaVM, 1)));
	return LUI_RETURN_0;
}

// 1406C1820  "ServerListJoinServer" (controller, index)
luiReturnCount_e LUI_CoD_LuaCall_ServerListJoinServer(lua_State *luaVM)
{
	const LocalClientNum_t localClientNum = ControllerIndex_GetLocalClientNumInline(LUI_ToController(luaVM, 1));
	UI_JoinServer(localClientNum, (UIContextIndex_t)0, lua_tointeger(luaVM, 2));
	return LUI_RETURN_0;
}

// 1406C18A0  "ServerListGetServers"
luiReturnCount_e LUI_CoD_LuaCall_ServerListGetServers(lua_State *luaVM)
{
	lua_createtable(luaVM, 0, 0);
	UI_PushServerListToLUI(luaVM);
	return LUI_RETURN_1;
}

// 1406C19D0  "ServerListRefreshFilter" (controller)
luiReturnCount_e LUI_CoD_LuaCall_ServerListRefreshFilter(lua_State *luaVM)
{
	const LocalClientNum_t localClientNum = ControllerIndex_GetLocalClientNumInline(LUI_ToController(luaVM, 1));
	UI_StartServerRefresh(localClientNum, false);
	UI_BuildServerDisplayList(localClientNum, &store_uiRefresh_info, 1);
	return LUI_RETURN_0;
}

// 1406C1A40  "ServerListRefreshServers" (controller)
luiReturnCount_e LUI_CoD_LuaCall_ServerListRefreshServers(lua_State *luaVM)
{
	const LocalClientNum_t localClientNum = ControllerIndex_GetLocalClientNumInline(LUI_ToController(luaVM, 1));
	UI_StartServerRefresh(localClientNum, true);
	UI_BuildServerDisplayList(localClientNum, &store_uiRefresh_info, 1);
	return LUI_RETURN_0;
}

// 1406C1AC0  "ServerListStopRefresh", with UI_StopServerRefresh inlined
luiReturnCount_e LUI_CoD_LuaCall_ServerListStopRefresh(lua_State *)
{
	if (ui_serverRefreshTime)
	{
		ui_serverRefreshTime = 0;
		Store_DvarGetInt(ui_netSource);
	}
	ui_serverRefreshStart = 0;
	store_uiRefresh_refreshDeadline = 0;
	return LUI_RETURN_0;
}

// 1406C76B0  "GetMatchmakingProgress": three lines of text
luiReturnCount_e LUI_CoD_LuaCall_GetMatchmakingProgress(lua_State *luaVM)
{
	for (int i = 0; i < 3; ++i)
		lua_pushstring(luaVM, UI_Sessions_GetLineText(i));
	return (luiReturnCount_e)3;
}

// 1406BD420  "GetTableRowCount" (string table): nil without one
luiReturnCount_e LUI_CoD_LuaCall_GetTableRowCount(lua_State *luaVM)
{
	const StringTable *table = nullptr;
	StringTable_GetAsset(lua_tostring(luaVM, 1), &table);
	if (table)
		lua_pushnumber(luaVM, (float)table->rowCount);
	else
		lua_pushnil(luaVM);
	return LUI_RETURN_1;
}

// 1406CA060  "GetGametypeName" (index)
luiReturnCount_e LUI_CoD_LuaCall_GetGametypeName(lua_State *luaVM)
{
	lua_pushstring(luaVM, LiveStats_GetGameTypeName(lua_tointeger(luaVM, 1)));
	return LUI_RETURN_1;
}

// 1406C6160  "GetTeamName" (team): nothing for one without a name
luiReturnCount_e LUI_CoD_LuaCall_GetTeamName(lua_State *luaVM)
{
	const char *name = s_teamNames[lua_tointeger(luaVM, 1)];
	if (!name)
		return LUI_RETURN_0;
	lua_pushstring(luaVM, name);
	return LUI_RETURN_1;
}

// 1406C6360  "GetFactionColor" (faction): red, green and blue
luiReturnCount_e LUI_CoD_LuaCall_GetFactionColor(lua_State *luaVM)
{
	vec4_t color;
	const char *factionName = lua_tostring(luaVM, 1);
	if (!factionName || !BG_GetFactionColor(factionName, color))
		return LUI_RETURN_0;
	lua_pushnumber(luaVM, color.v[0]);
	lua_pushnumber(luaVM, color.v[1]);
	lua_pushnumber(luaVM, color.v[2]);
	return (luiReturnCount_e)3;
}

// 1406BFCC0  "IsOverheatWeapon" (weapon)
luiReturnCount_e LUI_CoD_LuaCall_IsOverheatWeapon(lua_State *luaVM)
{
	Weapon weapon;
	weapon.weaponData = lua_tointeger(luaVM, 1);
	lua_pushboolean(luaVM, bg_weaponVariantDefs[weapon.weaponIdx]->weapDef->overheatWeapon != 0);
	return LUI_RETURN_1;
}

// 1406C4070  "IsMigrating" (controller, not looked at)
luiReturnCount_e LUI_CoD_LuaCall_IsMigrating(lua_State *luaVM)
{
	lua_tointeger(luaVM, 1);
	lua_pushboolean(luaVM, clientUIActives[0].migrationState != 0);
	return LUI_RETURN_1;
}

// 1406D3920  "IsSplitscreen": never, on this platform
luiReturnCount_e LUI_CoD_LuaCall_IsSplitscreen(lua_State *luaVM)
{
	lua_pushboolean(luaVM, false);
	return LUI_RETURN_1;
}

// 1406C9E70  "GetActiveLocalClientsCount"
luiReturnCount_e LUI_CoD_LuaCall_GetActiveLocalClientsCount(lua_State *luaVM)
{
	lua_pushnumber(luaVM, (float)(clientUIActives[0].flags & 1));
	return LUI_RETURN_1;
}

// 1406BFB70  "GetCountUsedAndSignedInLocalClients"
luiReturnCount_e LUI_CoD_LuaCall_GetCountUsedAndSignedInLocalClients(lua_State *luaVM)
{
	int count = 0;
	for (int i = 0; i < MAX_LOCAL_CLIENTS; ++i)
	{
		if (!(clientGameStates[i].flags & 1))
			continue;
		const ControllerIndex_t controllerIndex =
		    clientGameStates[i].localClientNum == i ? clientGameStates[i].controllerIndex : (ControllerIndex_t)-1;
		if (s_winUserData[controllerIndex].signInState > 0)
			++count;
	}
	lua_pushnumber(luaVM, (float)count);
	return LUI_RETURN_1;
}

// 1406CB2C0  "IsInGame": whether the primary client is
luiReturnCount_e LUI_CoD_LuaCall_IsInGame(lua_State *luaVM)
{
	const ClientGameState &primary = clientGameStates[primaryLocalClient];
	const LocalClientNum_t localClientNum = ControllerIndex_GetLocalClientNumInline(
	    primary.localClientNum == primaryLocalClient ? primary.controllerIndex : (ControllerIndex_t)-1);
	lua_pushboolean(luaVM, localClientNum > INVALID_LOCAL_CLIENT ? clientUIActives[localClientNum].flags >> 5 & 1 : 0);
	return LUI_RETURN_1;
}

// 1406C6080  "CurrentGameTime"
luiReturnCount_e LUI_CoD_LuaCall_CurrentGameTime(lua_State *luaVM)
{
	int time = 0;
	if (clientUIActives[primaryLocalClient].flags >> 5 & 1)
		time = cgArray->time;
	lua_pushnumber(luaVM, (float)time);
	return LUI_RETURN_1;
}

// 1406C6C10  "InKillcam" (controller, not looked at)
luiReturnCount_e LUI_CoD_LuaCall_InKillcam(lua_State *luaVM)
{
	lua_tointeger(luaVM, 1);
	lua_pushboolean(luaVM, cgArray->inKillCam != 0);
	return LUI_RETURN_1;
}

// 1406C65A0  "GetClientNum" (controller): -1 for any but the first
luiReturnCount_e LUI_CoD_LuaCall_GetClientNum(lua_State *luaVM)
{
	int clientNum = -1;
	if (lua_tointeger(luaVM, 1) == 0)
		clientNum = cgArray->clientNum;
	lua_pushnumber(luaVM, (float)clientNum);
	return LUI_RETURN_1;
}

// 1406C6540  "GetPredictedClientNum" (controller): -1 for any but the first
luiReturnCount_e LUI_CoD_LuaCall_GetPredictedClientNum(lua_State *luaVM)
{
	int clientNum = -1;
	if (lua_tointeger(luaVM, 1) == 0)
		clientNum = cgArray->nextSnap->ps.clientNum;
	lua_pushnumber(luaVM, (float)clientNum);
	return LUI_RETURN_1;
}

// 1406C63E0  "GetTeamID" (controller, client)
luiReturnCount_e LUI_CoD_LuaCall_GetTeamID(lua_State *luaVM)
{
	const int controllerIndex = lua_tointeger(luaVM, 1);
	const int clientNum = lua_tointeger(luaVM, 2);
	int team = 0;
	if ((unsigned int)clientNum < 18 && controllerIndex == 0)
		team = cgArray->bgs.clientinfo[clientNum].team;
	lua_pushnumber(luaVM, (float)team);
	return LUI_RETURN_1;
}

// 1406CBBE0  "GetSpectatingTeamID" (controller, not looked at): client -1's team is what is before the first's (B0894)
luiReturnCount_e LUI_CoD_LuaCall_GetSpectatingTeamID(lua_State *luaVM)
{
	lua_tointeger(luaVM, 1);
	int team = 0;
	const int clientNum = cgArray->predictedPlayerState.clientNum;
	if (clientNum >= -1 && clientNum < 18)
		team = cgArray->bgs.clientinfo[clientNum].team;
	lua_pushnumber(luaVM, (float)team);
	return LUI_RETURN_1;
}

static inline bool CG_HasSnapshot()  // name made up: written out at each use
{
	return cgArray && cgArray->nextSnap;
}

// 1406C6C60  "IsShoutcaster" (controller, not looked at): a spectator, or a shoutcast demo
luiReturnCount_e LUI_CoD_LuaCall_IsShoutcaster(lua_State *luaVM)
{
	lua_tointeger(luaVM, 1);
	lua_pushboolean(luaVM, CG_HasSnapshot() && (cgArray->bgs.clientinfo[cgArray->clientNum].team == TEAM_SPECTATOR ||
	                                            (demo.state == DEMO_STATE_PLAYING && (demo.playbackMode & 4))));
	return LUI_RETURN_1;
}

// 1406C7580  "IsSpectatingActiveClient" (controller, not looked at)
luiReturnCount_e LUI_CoD_LuaCall_IsSpectatingActiveClient(lua_State *luaVM)
{
	lua_tointeger(luaVM, 1);
	bool active = false;
	if (CG_HasSnapshot() && cgArray->bgs.clientinfo[cgArray->nextSnap->ps.clientNum].team != TEAM_SPECTATOR)
		active = cgArray->nextSnap->ps.pm_type < 10;
	lua_pushboolean(luaVM, active);
	return LUI_RETURN_1;
}

// 1406C2580  "IsPlayerInVehicle" (controller, not looked at)
luiReturnCount_e LUI_CoD_LuaCall_IsPlayerInVehicle(lua_State *luaVM)
{
	lua_tointeger(luaVM, 1);
	lua_pushboolean(luaVM, CG_HasSnapshot() ? cgArray->predictedPlayerState.eFlags >> 14 & 1 : 0);
	return LUI_RETURN_1;
}

// 1406C2600  "IsPlayerRemoteControlling" (controller, not looked at)
luiReturnCount_e LUI_CoD_LuaCall_IsPlayerRemoteControlling(lua_State *luaVM)
{
	lua_tointeger(luaVM, 1);
	lua_pushboolean(luaVM, CG_HasSnapshot() ? cgArray->predictedPlayerState.eFlags2 >> 28 & 1 : 0);
	return LUI_RETURN_1;
}

// 1406C2680  "IsPlayerWeaponViewOnlyLinked" (controller, not looked at)
luiReturnCount_e LUI_CoD_LuaCall_IsPlayerWeaponViewOnlyLinked(lua_State *luaVM)
{
	lua_tointeger(luaVM, 1);
	lua_pushboolean(luaVM, CG_HasSnapshot() ? cgArray->predictedPlayerState.linkFlags >> 2 & 1 : 0);
	return LUI_RETURN_1;
}

// 1406CE670  "GetMatchScoreboardClientCount" (team)
luiReturnCount_e LUI_CoD_LuaCall_GetMatchScoreboardClientCount(lua_State *luaVM)
{
	lua_pushnumber(luaVM, (float)CG_GetMatchScoreboardClientCount(primaryLocalClient, (team_t)lua_tointeger(luaVM, 1)));
	return LUI_RETURN_1;
}

// LUI_CoD_Functions.cpp's LUI_CoD_GetObjective (inlined)
static inline const objective_t *LUI_CoD_GetObjective(ControllerIndex_t, int index)
{
	return CG_HasSnapshot() ? &cgArray->predictedPlayerState.objective[index] : nullptr;
}

// 1406C3440  "GetObjectiveState" (controller, objective): unlike the others, without a test for no snapshot (B0893)
luiReturnCount_e LUI_CoD_LuaCall_GetObjectiveState(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const objective_t *objective = LUI_CoD_GetObjective(controllerIndex, lua_tointeger(luaVM, 2));
	lua_pushnumber(luaVM, (float)objective->state);
	return LUI_RETURN_1;
}

// 1406C36A0  "GetObjectiveTeam" (controller, objective)
luiReturnCount_e LUI_CoD_LuaCall_GetObjectiveTeam(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const objective_t *objective = LUI_CoD_GetObjective(controllerIndex, lua_tointeger(luaVM, 2));
	if (!objective)
		return LUI_RETURN_0;
	lua_pushnumber(luaVM, (float)objective->teamNum);
	return LUI_RETURN_1;
}

// 1406C3720  "GetObjectiveVisibleTeams" (controller, objective)
luiReturnCount_e LUI_CoD_LuaCall_GetObjectiveVisibleTeams(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const objective_t *objective = LUI_CoD_GetObjective(controllerIndex, lua_tointeger(luaVM, 2));
	if (!objective)
		return LUI_RETURN_0;
	lua_pushnumber(luaVM, (float)objective->teamMask);
	return LUI_RETURN_1;
}

// 1406C37A0  "GetObjectiveOwner" (controller, objective)
luiReturnCount_e LUI_CoD_LuaCall_GetObjectiveOwner(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const objective_t *objective = LUI_CoD_GetObjective(controllerIndex, lua_tointeger(luaVM, 2));
	if (!objective)
		return LUI_RETURN_0;
	lua_pushnumber(luaVM, (float)objective->ownerNum);
	return LUI_RETURN_1;
}

// 1406C38B0  "GetObjectiveGamemodeFlags" (controller, objective)
luiReturnCount_e LUI_CoD_LuaCall_GetObjectiveGamemodeFlags(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const objective_t *objective = LUI_CoD_GetObjective(controllerIndex, lua_tointeger(luaVM, 2));
	if (!objective)
		return LUI_RETURN_0;
	lua_pushnumber(luaVM, (float)objective->gamemodeFlags);
	return LUI_RETURN_1;
}

// 1406C3D20  "ClearObjectiveIcon" (controller, objective, which map)
luiReturnCount_e LUI_CoD_LuaCall_ClearObjectiveIcon(lua_State *luaVM)
{
	lua_tointeger(luaVM, 1);
	cg_t *cgameGlob = cgArray;
	if (CG_HasSnapshot())
	{
		const int index = lua_tointeger(luaVM, 2);
		const int map = lua_tointeger(luaVM, 3);
		(&cgameGlob->objectiveMapInfo[0][0])[index * 2 + map].icon = nullptr;
	}
	return LUI_RETURN_0;
}

// 1406D3840  "DisableSceneFilter" (controller, filter)
luiReturnCount_e LUI_CoD_LuaCall_DisableSceneFilter(lua_State *luaVM)
{
	lua_tointeger(luaVM, 1);
	cg_t *cgameGlob = cgArray;
	if (cgameGlob)
	{
		const int filter = lua_tointeger(luaVM, 2);
		if ((unsigned int)filter < 8)
			cgameGlob->genericFilterPassEnabled[filter][0] = false;
	}
	return LUI_RETURN_0;
}

// 1406C6CF0  "IsDemoShoutcaster"
luiReturnCount_e LUI_CoD_LuaCall_IsDemoShoutcaster(lua_State *luaVM)
{
	lua_pushboolean(luaVM, demo.state == DEMO_STATE_PLAYING ? demo.playbackMode >> 2 & 1 : 0);
	return LUI_RETURN_1;
}

// 1406C6DB0  "IsDemoStreamingFinished"
luiReturnCount_e LUI_CoD_LuaCall_IsDemoStreamingFinished(lua_State *luaVM)
{
	lua_pushboolean(luaVM, Demo_IsStreamingFinished());
	return LUI_RETURN_1;
}

// 1406CFD90  "IsCinematicPreloading" (playback)
luiReturnCount_e LUI_CoD_LuaCall_IsCinematicPreloading(lua_State *luaVM)
{
	lua_pushboolean(luaVM, R_Cinematic_IsPreloading(lua_tointeger(luaVM, 1)));
	return LUI_RETURN_1;
}

// 1406C0010  "AddKeyCatcherSubscriber" (controller), with LUI_CoD_AddKeyCatcherSubscriber inlined
luiReturnCount_e LUI_CoD_LuaCall_AddKeyCatcherSubscriber(lua_State *luaVM)
{
	const LocalClientNum_t localClientNum = ControllerIndex_GetLocalClientNumInline(LUI_ToController(luaVM, 1));
	const ClientGameState &client = clientGameStates[localClientNum];
	const ControllerIndex_t controllerIndex =
	    client.localClientNum == localClientNum ? client.controllerIndex : (ControllerIndex_t)-1;
	++s_systemUi[controllerIndex].keyCatcherSubscribers;
	if (localClientNum != INVALID_LOCAL_CLIENT)
		clientUIActives[0].keyCatchers |= KEYCATCH_LUI;
	return LUI_RETURN_0;
}

// 1406D35D0  "GetLocalClientNum" (controller): -1 without its pad
luiReturnCount_e LUI_CoD_LuaCall_GetLocalClientNum(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	LocalClientNum_t localClientNum = INVALID_LOCAL_CLIENT;
	if (s_gamePads[controllerIndex].enabled)
		localClientNum = ControllerIndex_GetLocalClientNumInline(controllerIndex);
	lua_pushnumber(luaVM, (float)localClientNum);
	return LUI_RETURN_1;
}

// 1406D3530  "IsControllerUsed" (controller)
luiReturnCount_e LUI_CoD_LuaCall_IsControllerUsed(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	bool used = false;
	if (s_gamePads[controllerIndex].enabled)
	{
		const LocalClientNum_t localClientNum = ControllerIndex_GetLocalClientNumInline(controllerIndex);
		used = localClientNum != INVALID_LOCAL_CLIENT && (clientGameStates[localClientNum].flags & 1);
	}
	lua_pushboolean(luaVM, used);
	return LUI_RETURN_1;
}

static inline ControllerIndex_t GetPrimaryControllerInline()  // Com_ControllerIndexes_GetPrimary, inlined
{
	const ClientGameState &primary = clientGameStates[primaryLocalClient];
	return primary.localClientNum == primaryLocalClient ? primary.controllerIndex : (ControllerIndex_t)-1;
}

// 1406BB610  "CommitProfileChanges" (controller, the primary one without)
luiReturnCount_e LUI_CoD_LuaCall_CommitProfileChanges(lua_State *luaVM)
{
	ControllerIndex_t controllerIndex = GetPrimaryControllerInline();
	if (lua_isnumber(luaVM, 1))
		controllerIndex = LUI_ToController(luaVM, 1);
	GamerProfile_SaveChanges(controllerIndex);
	return LUI_RETURN_0;
}

// 1406BDB90  "GetMaxUserPlayerCount" (controller, the primary one without)
luiReturnCount_e LUI_CoD_LuaCall_GetMaxUserPlayerCount(lua_State *luaVM)
{
	ControllerIndex_t controllerIndex = GetPrimaryControllerInline();
	if (lua_isnumber(luaVM, 1))
		controllerIndex = LUI_ToController(luaVM, 1);
	lua_pushnumber(luaVM, (float)CL_GetUserMaxPlayerSetting(controllerIndex));
	return LUI_RETURN_1;
}

// 1406BB6B0  "OpenOldMenu" (controller, menu): one of the menus that aren't LUI's
luiReturnCount_e LUI_CoD_LuaCall_OpenOldMenu(lua_State *luaVM)
{
	if (lua_isnumber(luaVM, 1))
		lua_tointeger(luaVM, 1);
	const char *menuName = lua_tostring(luaVM, 2);
	const LocalClientNum_t localClientNum = primaryLocalClient;
	if (Menus_OpenByName(localClientNum, &store_uiRefresh_info.uiDC, menuName) && localClientNum != INVALID_LOCAL_CLIENT)
		clientUIActives[0].keyCatchers |= KEYCATCH_UI;
	return LUI_RETURN_0;
}

// game/gamerprofile.cpp's GamerProfile_GetFloat (inlined): the setting's bits
static inline float GamerProfile_GetFloatBits(profile_setting setting, ControllerIndex_t controllerIndex)
{
	const int value = GamerProfile_GetInt(setting, controllerIndex);
	return *(const float *)&value;
}

// 1406BCEC0  "GetUserSafeArea": the width and height the player set, of a screen 720 high
luiReturnCount_e LUI_CoD_LuaCall_GetUserSafeArea(lua_State *luaVM)
{
	enum { PROFILE_SAFE_AREA_HORIZONTAL = 0x24, PROFILE_SAFE_AREA_VERTICAL = 0x25 };  // names made up
	const ControllerIndex_t controllerIndex = GetPrimaryControllerInline();
	const float horizontal = GamerProfile_GetFloatBits((profile_setting)PROFILE_SAFE_AREA_HORIZONTAL, controllerIndex);
	const float vertical = GamerProfile_GetFloatBits((profile_setting)PROFILE_SAFE_AREA_VERTICAL, controllerIndex);
	lua_pushnumber(luaVM, horizontal * 720.0f * cls.vidConfig.aspectRatioWindow);
	lua_pushnumber(luaVM, vertical * 720.0f);
	return LUI_RETURN_2;
}

// 1406C8CA0  "GetCustomElementScrollSpeed": 0 with an argument
luiReturnCount_e LUI_CoD_LuaCall_GetCustomElementScrollSpeed(lua_State *luaVM)
{
	lua_pushnumber(luaVM, (float)(lua_gettop(luaVM) == 0 ? Store_DvarGetInt(ui_scrollSpeed) : 0));
	return LUI_RETURN_1;
}

// 1406B7D90  "GetLanguage"
luiReturnCount_e LUI_CoD_LuaCall_GetLanguage(lua_State *luaVM)
{
	const unsigned int language = Store_DvarGetInt(loc_language);
	lua_pushstring(luaVM, g_languages[language < 16 ? language : 0].pszName);
	return LUI_RETURN_1;
}

// 1406B7A50  "GetNumTextLines" (text, font, scale, width)
luiReturnCount_e LUI_CoD_LuaCall_GetNumTextLines(lua_State *luaVM)
{
	const char *text = lua_tostring(luaVM, 1);
	Font_s *font = static_cast<Font_s *>(lua_touserdata(luaVM, 2));
	const float scale = lua_tonumber(luaVM, 3);
	const float width = lua_tonumber(luaVM, 4);
	lua_pushnumber(luaVM, (float)UI_GetNumTextLines(LOCAL_CLIENT_0, text, font, scale, width));
	return LUI_RETURN_1;
}

// 1406D08C0  "AddToErrorString" (text): only when all of it fits
luiReturnCount_e LUI_CoD_LuaCall_AddToErrorString(lua_State *luaVM)
{
	const char *text = lua_tostring(luaVM, 1);
	int used = 0, length = 0;
	while (s_errorString[used])
		++used;
	while (text[length])
		++length;
	if ((unsigned int)(length + used) < sizeof(s_errorString) - 2)
		I_strncpyz(&s_errorString[used], text, sizeof(s_errorString) - used);
	return LUI_RETURN_0;
}

// 1406D39D0  "SetUI3DWindows" (window, x, y, width, height)
luiReturnCount_e LUI_CoD_LuaCall_SetUI3DWindows(lua_State *luaVM)
{
	const int windowId = lua_tointeger(luaVM, 1);
	const float x = lua_tonumber(luaVM, 2);
	const float y = lua_tonumber(luaVM, 3);
	const float w = lua_tonumber(luaVM, 4);
	R_UI3D_SetupTextureWindow(windowId, x, y, w, lua_tonumber(luaVM, 5));
	return LUI_RETURN_0;
}

// 1406BCE20  "SelectWeapon" (controller, weapon): not while the view is jammed
luiReturnCount_e LUI_CoD_LuaCall_SelectWeapon(lua_State *luaVM)
{
	enum { WEAP_FLAG_EMP_JAMMED = 6 };  // name made up: the bit CG_IsEMPJammed tests
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const int weaponIndex = lua_tointeger(luaVM, 2);
	const LocalClientNum_t localClientNum = ControllerIndex_GetLocalClientNumInline(controllerIndex);
	const playerState_s *ps = &cgArray->predictedPlayerState;
	if (!((unsigned int)ps->otherFlags >> WEAP_FLAG_EMP_JAMMED & 1))
	{
		Weapon weapon;
		weapon.weaponData = 0;
		weapon.weaponIdx = weaponIndex;
		CG_SelectWeaponIndex(localClientNum, ps, weapon);
	}
	return LUI_RETURN_0;
}

// The five functions that set one of an objective icon's flags: (controller, objective, which map, whether)
static inline void LUI_SetObjectiveMapFlag(lua_State *luaVM, unsigned char flag)  // name made up
{
	lua_tointeger(luaVM, 1);
	cg_t *cgameGlob = cgArray;
	if (!CG_HasSnapshot())
		return;
	const int index = lua_tointeger(luaVM, 2);
	const int map = lua_tointeger(luaVM, 3);
	const bool enable = lua_toboolean(luaVM, 4) != 0;
	objectiveMapInfo_t &info = (&cgameGlob->objectiveMapInfo[0][0])[index * 2 + map];
	info.flags &= ~flag;
	if (enable)
		info.flags |= flag;
}

// 1406C3DA0  "SetObjectiveIgnoreEntity"
luiReturnCount_e LUI_CoD_LuaCall_SetObjectiveIgnoreEntity(lua_State *luaVM)
{
	LUI_SetObjectiveMapFlag(luaVM, 1);
	return LUI_RETURN_0;
}

// 1406C3E30  "SetObjectiveRotateWithEntity"
luiReturnCount_e LUI_CoD_LuaCall_SetObjectiveRotateWithEntity(lua_State *luaVM)
{
	LUI_SetObjectiveMapFlag(luaVM, 2);
	return LUI_RETURN_0;
}

// 1406C3EC0  "SetObjectiveClipToMap"
luiReturnCount_e LUI_CoD_LuaCall_SetObjectiveClipToMap(lua_State *luaVM)
{
	LUI_SetObjectiveMapFlag(luaVM, 8);
	return LUI_RETURN_0;
}

// 1406C3FE0  "SetObjectiveColorMaterialInCode"
luiReturnCount_e LUI_CoD_LuaCall_SetObjectiveColorMaterialInCode(lua_State *luaVM)
{
	LUI_SetObjectiveMapFlag(luaVM, 0x10);
	return LUI_RETURN_0;
}

// 1406C3F50  "SetObjectiveStencilToPartialMap"
luiReturnCount_e LUI_CoD_LuaCall_SetObjectiveStencilToPartialMap(lua_State *luaVM)
{
	LUI_SetObjectiveMapFlag(luaVM, 0x20);
	return LUI_RETURN_0;
}

// 1406C34C0  "GetObjectiveName" (controller, objective): without a test for no snapshot too (B0893)
luiReturnCount_e LUI_CoD_LuaCall_GetObjectiveName(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const objective_t *objective = LUI_CoD_GetObjective(controllerIndex, lua_tointeger(luaVM, 2));
	if (!objective->state)
		return LUI_RETURN_0;
	enum { CS_LOCALIZED_STRINGS = 0x1E8 };
	const char *name = CL_GetConfigString(CS_LOCALIZED_STRINGS + objective->name);
	if (!name)
		return LUI_RETURN_0;
	lua_pushstring(luaVM, name);
	return LUI_RETURN_1;
}

// 1406C3560  "GetObjectiveEntity" (controller, objective): nothing for one that isn't on an entity
luiReturnCount_e LUI_CoD_LuaCall_GetObjectiveEntity(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const objective_t *objective = LUI_CoD_GetObjective(controllerIndex, lua_tointeger(luaVM, 2));
	if (!objective || objective->entNum == ENTITYNUM_NONE || objective->entNum == ENTITYNUM_WORLD)
		return LUI_RETURN_0;
	lua_pushnumber(luaVM, (float)objective->entNum);
	return LUI_RETURN_1;
}

// 1406C3600  "GetObjectivePosition" (controller, objective)
luiReturnCount_e LUI_CoD_LuaCall_GetObjectivePosition(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const objective_t *objective = LUI_CoD_GetObjective(controllerIndex, lua_tointeger(luaVM, 2));
	if (!objective)
		return LUI_RETURN_0;
	lua_pushnumber(luaVM, objective->origin.v[0]);
	lua_pushnumber(luaVM, objective->origin.v[1]);
	lua_pushnumber(luaVM, objective->origin.v[2]);
	return (luiReturnCount_e)3;
}

// 1406C3820  "GetObjectiveProgress" (controller, objective): 0 to 1
luiReturnCount_e LUI_CoD_LuaCall_GetObjectiveProgress(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const objective_t *objective = LUI_CoD_GetObjective(controllerIndex, lua_tointeger(luaVM, 2));
	if (!objective)
		return LUI_RETURN_0;
	lua_pushnumber(luaVM, (float)objective->progress * (1.0f / 255.0f));
	return LUI_RETURN_1;
}

// 1406C3930  "ObjectiveIsPlayerUsing" (controller, objective, client)
luiReturnCount_e LUI_CoD_LuaCall_ObjectiveIsPlayerUsing(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const objective_t *objective = LUI_CoD_GetObjective(controllerIndex, lua_tointeger(luaVM, 2));
	if (!objective)
		return LUI_RETURN_0;
	const int clientNum = lua_tointeger(luaVM, 3);
	lua_pushboolean(luaVM, (unsigned int)objective->clientUseMask[clientNum >> 5] >> (clientNum & 31) & 1);
	return LUI_RETURN_1;
}

// 1406D3890  "SetSceneFilterConstant" (controller, filter, constant, value)
luiReturnCount_e LUI_CoD_LuaCall_SetSceneFilterConstant(lua_State *luaVM)
{
	lua_tointeger(luaVM, 1);
	cg_t *cgameGlob = cgArray;
	if (cgameGlob)
	{
		const int filter = lua_tointeger(luaVM, 2);
		if ((unsigned int)filter < 8)
		{
			const int constant = lua_tointeger(luaVM, 3);
			if ((unsigned int)constant < 16)
				cgameGlob->genericFilterPassParam[filter][0][constant] = lua_tonumber(luaVM, 4);
		}
	}
	return LUI_RETURN_0;
}

// 1406D37A0  "EnableSceneFilter" (controller, filter, material)
luiReturnCount_e LUI_CoD_LuaCall_EnableSceneFilter(lua_State *luaVM)
{
	lua_tointeger(luaVM, 1);
	cg_t *cgameGlob = cgArray;
	if (cgameGlob)
	{
		const int filter = lua_tointeger(luaVM, 2);
		if ((unsigned int)filter < 8)
		{
			if (void *material = lua_touserdata(luaVM, 3))
			{
				cgameGlob->genericFilterPassEnabled[filter][0] = true;
				cgameGlob->genericFilterPassMaterial[filter][0] = static_cast<Material *>(material);
				cgameGlob->genericFilterPassTarget[filter][0] = 0;
				cgameGlob->genericFilterPassSampler0[filter][0] = 0;
				cgameGlob->genericFilterPassSampler1[filter][0] = 0;
			}
		}
	}
	return LUI_RETURN_0;
}

// 1406C4C50  "GetPlayerName" (controller): the player's own, without the clan
luiReturnCount_e LUI_CoD_LuaCall_GetPlayerName(lua_State *luaVM)
{
	char name[38];
	const LocalClientNum_t localClientNum = ControllerIndex_GetLocalClientNumInline(LUI_ToController(luaVM, 1));
	CL_GetClientName(localClientNum, cgArray->clientNum, name, sizeof(name), false);
	lua_pushstring(luaVM, name);
	return LUI_RETURN_1;
}

// 1406CB7B0  "GetFullPlayerName" (controller): the one of the player who is watched, with the clan
luiReturnCount_e LUI_CoD_LuaCall_GetFullPlayerName(lua_State *luaVM)
{
	char name[38];
	const LocalClientNum_t localClientNum = ControllerIndex_GetLocalClientNumInline(LUI_ToController(luaVM, 1));
	CL_GetClientName(localClientNum, cgArray->predictedPlayerState.clientNum, name, sizeof(name), true);
	lua_pushstring(luaVM, name);
	return LUI_RETURN_1;
}

// 1406CB860  "GetSpectatingPlayerName" (controller)
luiReturnCount_e LUI_CoD_LuaCall_GetSpectatingPlayerName(lua_State *luaVM)
{
	char name[38];
	const LocalClientNum_t localClientNum = ControllerIndex_GetLocalClientNumInline(LUI_ToController(luaVM, 1));
	CL_GetClientName(localClientNum, cgArray->predictedPlayerState.clientNum, name, sizeof(name), false);
	lua_pushstring(luaVM, name);
	return LUI_RETURN_1;
}

// 1406CB700  "GetClanTag" (controller): the player's own, cut to three letters (B0463)
luiReturnCount_e LUI_CoD_LuaCall_GetClanTag(lua_State *luaVM)
{
	char clanTag[4];
	const LocalClientNum_t localClientNum = ControllerIndex_GetLocalClientNumInline(LUI_ToController(luaVM, 1));
	CL_GetClientClanName(localClientNum, cgArray->clientNum, clanTag, sizeof(clanTag));
	lua_pushstring(luaVM, clanTag);
	return LUI_RETURN_1;
}

// 1406CB910  "GetSpectatingClanTag" (controller)
luiReturnCount_e LUI_CoD_LuaCall_GetSpectatingClanTag(lua_State *luaVM)
{
	char clanTag[38];
	const LocalClientNum_t localClientNum = ControllerIndex_GetLocalClientNumInline(LUI_ToController(luaVM, 1));
	CL_GetClientClanName(localClientNum, cgArray->predictedPlayerState.clientNum, clanTag, sizeof(clanTag));
	lua_pushstring(luaVM, clanTag);
	return LUI_RETURN_1;
}

// 1406C4380  "GetRankName" (rank): the fifth column of its row
luiReturnCount_e LUI_CoD_LuaCall_GetRankName(lua_State *luaVM)
{
	const StringTable *table;
	char row[4];
	const int rank = lua_tointeger(luaVM, 1);
	StringTable_GetAsset("mp/rankTable.csv", &table);
	Com_sprintf(row, sizeof(row), "%i", rank);
	lua_pushstring(luaVM, StringTable_Lookup(table, 0, row, 5));
	return LUI_RETURN_1;
}

// 1406BD630  "TableGetColumnValueForRow" (string table, row, column): nil without the table
luiReturnCount_e LUI_CoD_LuaCall_TableGetColumnValueForRow(lua_State *luaVM)
{
	const StringTable *table = nullptr;
	const char *name = lua_tostring(luaVM, 1);
	const int row = lua_tointeger(luaVM, 2);
	const int column = lua_tointeger(luaVM, 3);
	StringTable_GetAsset(name, &table);
	lua_pushstring(luaVM, table ? StringTable_GetColumnValueForRow(table, row, column) : nullptr);
	return LUI_RETURN_1;
}

// 1406BFBE0  "IsWeaponType" (weapon, type)
luiReturnCount_e LUI_CoD_LuaCall_IsWeaponType(lua_State *luaVM)
{
	Weapon weapon;
	weapon.weaponData = lua_tointeger(luaVM, 1);
	const char *type = lua_tostring(luaVM, 2);
	const char *weaponType = szWeapTypeNames[bg_weaponVariantDefs[weapon.weaponIdx]->weapDef->weapType];
	lua_pushboolean(luaVM, I_strcmp(type, weaponType) == 0);
	return LUI_RETURN_1;
}

// 1406C7280  "GetSizeString" (bytes)
luiReturnCount_e LUI_CoD_LuaCall_GetSizeString(lua_State *luaVM)
{
	const int size = lua_tointeger(luaVM, 1);
	if (size < 1024 * 1024)
		lua_pushstring(luaVM, va("%.2f %s", (float)size * (1.0f / 1024), UI_SafeTranslateString("MENU_FILESHARE_FILESIZEKB")));
	else
		lua_pushstring(luaVM, va("%.2f %s", (float)size * (1.0f / (1024 * 1024)), UI_SafeTranslateString("MENU_FILESHARE_FILESIZEMB")));
	return LUI_RETURN_1;
}

// 1406C18F0  "ServerListUpdateFilter" (controller): servers of the internet aren't asked for again
luiReturnCount_e LUI_CoD_LuaCall_ServerListUpdateFilter(lua_State *luaVM)
{
	const LocalClientNum_t localClientNum = ControllerIndex_GetLocalClientNumInline(LUI_ToController(luaVM, 1));
	if (!Store_DvarGetInt(ui_netSource))
		UI_StartServerRefresh(localClientNum, true);
	UI_BuildServerDisplayList(localClientNum, &store_uiRefresh_info, 1);
	UI_FeederSelection(localClientNum, (UIContextIndex_t)0, 2.0f, 0);
	return LUI_RETURN_0;
}

// 1406C4D00  "GetPlayerNameForClientNum" (controller, client)
luiReturnCount_e LUI_CoD_LuaCall_GetPlayerNameForClientNum(lua_State *luaVM)
{
	char name[38];
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const int clientNum = lua_tointeger(luaVM, 2);
	CL_GetClientName(ControllerIndex_GetLocalClientNumInline(controllerIndex), clientNum, name, sizeof(name), false);
	lua_pushstring(luaVM, name);
	return LUI_RETURN_1;
}

// 1406BCCC0  "IsInputLocked" (controller), with LUI_CoD_IsInputLocked inlined: the answer is left on the stack, but
// not returned (B0896)
luiReturnCount_e LUI_CoD_LuaCall_IsInputLocked(lua_State *luaVM)
{
	const LocalClientNum_t localClientNum = ControllerIndex_GetLocalClientNumInline(LUI_ToController(luaVM, 1));
	const ClientGameState &client = clientGameStates[localClientNum];
	const ControllerIndex_t controllerIndex =
	    client.localClientNum == localClientNum ? client.controllerIndex : (ControllerIndex_t)-1;
	lua_pushboolean(luaVM, s_systemUi[controllerIndex].active || (clientUIActives[0].keyCatchers & KEYCATCH_LUI));
	return LUI_RETURN_0;
}

// 1406C3C60  "SetObjectiveIcon" (controller, objective, which map, material)
luiReturnCount_e LUI_CoD_LuaCall_SetObjectiveIcon(lua_State *luaVM)
{
	lua_tointeger(luaVM, 1);
	cg_t *cgameGlob = cgArray;
	if (CG_HasSnapshot())
	{
		const int index = lua_tointeger(luaVM, 2);
		const int map = lua_tointeger(luaVM, 3);
		const char *name = lua_tostring(luaVM, 4);
		(&cgameGlob->objectiveMapInfo[0][0])[index * 2 + map].icon =
		    *name ? Material_RegisterHandle(name, 7, true, -1) : store_defaultMaterial;
	}
	return LUI_RETURN_0;
}

// 1406CE520  "ShowGamerCard" (controller, client)
luiReturnCount_e LUI_CoD_LuaCall_ShowGamerCard(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const LocalClientNum_t localClientNum = ControllerIndex_GetLocalClientNumInline(controllerIndex);
	const SessionUser &user = g_serverSession.dyn.users[lua_tointeger(luaVM, 2)];
	if (user.registered)
		Cbuf_ExecuteBuffer(localClientNum, controllerIndex, nullptr, va("xshowgamercard %llu", user.xuid));
	return LUI_RETURN_0;
}

// 1406BFD10  "CloseScoreboard" (controller): says it leaves a value when a menu is open, though it leaves none
luiReturnCount_e LUI_CoD_LuaCall_CloseScoreboard(lua_State *luaVM)
{
	const LocalClientNum_t localClientNum = ControllerIndex_GetLocalClientNumInline(LUI_ToController(luaVM, 1));
	if (localClientNum == INVALID_LOCAL_CLIENT || !(clientUIActives[0].keyCatchers & KEYCATCH_UI) ||
	    (unsigned int)(store_uiRefresh_menuType - 8) > 2)
		return LUI_RETURN_0;
	if (CG_HasSnapshot() && !CG_IsScoreboardDisplayed(localClientNum) && !clientUIActives[0].migrationState)
		CG_ScoresUp(localClientNum);
	return LUI_RETURN_1;
}

// 1406C6D30  "GetDemoStreamedDownloadProgress": in percent, below 0 until the download has failed or ended
luiReturnCount_e LUI_CoD_LuaCall_GetDemoStreamedDownloadProgress(lua_State *luaVM)
{
	float progress;
	if (store_demoDownloadPhase == 5)
		progress = 100.0f;
	else if (store_demoDownloadPhase == 0)
		progress = 0.0f;
	else
	{
		progress = (float)store_demoDownloadWriter / (float)(unsigned int)(store_demoDownloadSize - 0x10000) * 100.0f;
		if (store_demoDownloadPhase == 6)
			progress = -progress;
	}
	lua_pushnumber(luaVM, progress);
	return LUI_RETURN_1;
}

// 1406D34D0  "GetWiiuControllerType": the 0 is left on the stack, but not returned
luiReturnCount_e LUI_CoD_LuaCall_GetWiiuControllerType(lua_State *luaVM)
{
	lua_pushnumber(luaVM, 0.0f);
	return LUI_RETURN_0;
}

// 1406D39A0  "CreateQRCode" (text, slot): not here
luiReturnCount_e LUI_CoD_LuaCall_CreateQRCode(lua_State *luaVM)
{
	lua_tostring(luaVM, 1);
	lua_tointeger(luaVM, 2);
	return LUI_RETURN_0;
}

// 1406C7660  "StreamTouchWeaponTextures" (controller): not here
luiReturnCount_e LUI_CoD_LuaCall_StreamTouchWeaponTextures(lua_State *luaVM)
{
	lua_tointeger(luaVM, 1);
	return LUI_RETURN_0;
}

// 1406C7680  "StreamSetCustomClass" (controller, class): not here
luiReturnCount_e LUI_CoD_LuaCall_StreamSetCustomClass(lua_State *luaVM)
{
	lua_tointeger(luaVM, 1);
	lua_tointeger(luaVM, 2);
	return LUI_RETURN_0;
}

// 1406D34F0  "GetConsoleProfiles" ("BeginControllerSelect" and two more are the same code): none
luiReturnCount_e LUI_CoD_LuaCall_GetConsoleProfiles(lua_State *luaVM)
{
	lua_createtable(luaVM, 0, 0);
	return LUI_RETURN_1;
}
}
#endif
