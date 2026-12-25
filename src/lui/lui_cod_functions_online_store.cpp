// lui/lui_cod_functions.cpp: the Engine functions of the LUI menus about the online services: the player's accounts and
// friends, shared files, streaming, content packs (Store builds; lui_cod_functions_store.cpp says where the names are
// from)
#ifdef T6_STORE

#include "client/client.h"
#include "live/live_accounts_store.h"
#include "live/live_groups.h"
#include "live/live_sessions.h"
#include "live/live_stats_store.h"
#include "live/live_user_store.h"
#include "lui/lui_cod_functions_store.h"
#include "webm/video_capture_store.h"

extern LiveSystemUi s_systemUi[] __asm__("t6s@live/live_win.cpp@@s_systemUi");  // by controller
extern "C" bool store_disableVidRestart;  // the encoder is enabled
extern int s_upsellPopupOpenTimestamp;  // name made up
extern const dvar_t *g_disableEliteButton;
extern const dvar_t *twitchEnabled;
extern const dvar_t *twitterEnabled;
extern const dvar_t *webm_lq_bandwidth;
extern int s_uploadBitsPerSec;

bool LiveElite_IsAvailable();
enum EliteStats_e : int;
bool LiveElite_GetStatValue(ControllerIndex_t controllerIndex, EliteStats_e stat);
void LiveElite_EReg_PlayerRefusedOrError(ControllerIndex_t controllerIndex);
int LiveElite_IsPlayerPasswordValidated(const char *password, const char *confirmation);  // elitePasswordStatus_e
int CL_IsPlayerMuted(LocalClientNum_t localClientNum, unsigned long long xuid);
void LiveStats_PushRecentChallengesToLUI(ControllerIndex_t controllerIndex, lua_State *luaVM, bool unknown3,
                                         int unknown4);  // name made up
bool UI_VerifyString(const char *string);  // the server's also takes the characters that are allowed
int Content_GetMTXID(const char *name);
const char *Content_GetMTXContentName(int mtx);
int CL_GetChallengeType(const char *name);
void LiveStats_PushChallengesToLUI(ControllerIndex_t controllerIndex, lua_State *luaVM, int type, int index);
bool Content_IsMTXHidden(int mtx);
bool Content_SkipMTXItem(int mtx);
bool Content_IsMTXAvailable(int mtx);
extern "C" bool HasMTX(int mtx);  // Content_DoesAnyoneHaveMTX
int Com_sprintf(char *dest, int size, const char *fmt, ...);
void Live_GetXPGroupsForController(ControllerIndex_t controllerIndex, char *groups, int size);
bool Live_CanConsoleViewContentFromUser(unsigned long long xuid);
bool Live_CheckPrivilege(void *context, int privilege, int *reason);  // context isn't read: the one signed-in user
unsigned char LiveStats_GetVotingDataField(ControllerIndex_t controllerIndex, unsigned char field);
void LiveStats_PushRecentlyUnlockedItemsToLUI(ControllerIndex_t controllerIndex, lua_State *luaVM);
void LiveStats_PushRecentMedalsToLUI(ControllerIndex_t controllerIndex, int count, lua_State *luaVM);
void LiveCombatRecord_PushSummaryInfoToLUI(lua_State *luaVM, ControllerIndex_t controllerIndex,
                                           bool otherPlayer);  // name made up
bool LiveStorage_StatsReadyToWrite(ControllerIndex_t controllerIndex);
struct TaskRecord *LiveTwitter_Post(ControllerIndex_t controllerIndex, const char *text);
void LiveFileshare_LUA_PushSlotData(ControllerIndex_t controllerIndex, int slot, lua_State *luaVM);
void LiveFileshare_LUA_PushCategories(int unused, const char *groupName, lua_State *luaVM);  // name made up
bool PCache_SetCombatRecordScreenshotInfo(ControllerIndex_t controllerIndex, unsigned long long fileID, int size,
                                          const char *name);
int LiveCounter_GetCounterIndex(const char *name);  // name made up
long long LiveCounter_GetCounterTotal(int index);   // name made up
bool LiveAntiCheat_IsFeatureBanned(int feature);
bool Store_IsUserPenalized(int feature);
void dwRecordEvent(ControllerIndex_t controllerIndex, int eventId, int unknown, const void *data, int size);
const char *Live_ControllerIndex_GetClientName(ControllerIndex_t controllerIndex);
const char *CL_ControllerIndex_GetUsername(ControllerIndex_t controllerIndex);
const char *Content_GetMTXContentOffer(int mtx);
bool Content_PlayerHasDLCForMapPackIndex(int mapPackIndex);
void Session_TogglePlayerMute(SessionData *session, ControllerIndex_t controllerIndex, int clientNum);  // name made up
bool UI_Codtv_PushFolderContentsToLUA(int folder, lua_State *luaVM);
void MOTD_PushToLUA(lua_State *luaVM);
void Voting_PushToLUA(lua_State *luaVM);
void WebM_YouTube_Get(lua_State *luaVM);
bool WebM_camera_Enable(const char *materialName);
void WebMRTEnc_StartCapture(const char *name);
bool WebMRTEnc_StopCaptureAsync();
extern "C" bool store_14048FD20();  // WebMRTEnc_DisableAsync
void Url_Load_Init();
void Url_Load_Destroy();
int Url_Load_Jpeg(const char *url, const char *materialName);
char *va(const char *format, ...);

namespace LUI
{
bool CheckVotingPopupVisibility(ControllerIndex_t controllerIndex);
bool CheckDSPPromotionVisibility(ControllerIndex_t controllerIndex);
bool CheckGhostUpsellPopupVisibility(ControllerIndex_t controllerIndex);  // name made up

// 1406C4440  "GetRank" (controller), with LiveStats_GetRank inlined
luiReturnCount_e LUI_CoD_LuaCall_GetRank(lua_State *luaVM)
{
	lua_pushnumber(luaVM, (float)LiveStats_GetRank(LUI_ToController(luaVM, 1)));
	return LUI_RETURN_1;
}

// 1406C4E50  "IsLivestreamEnabled"
luiReturnCount_e LUI_CoD_LuaCall_IsLivestreamEnabled(lua_State *luaVM)
{
	lua_pushboolean(luaVM, store_disableVidRestart);
	return LUI_RETURN_1;
}

// 1406C4F90  "LivestreamDisableAsync"
luiReturnCount_e LUI_CoD_LuaCall_LivestreamDisableAsync(lua_State *luaVM)
{
	lua_pushboolean(luaVM, store_14048FD20());
	return LUI_RETURN_1;
}

// 1406C4FD0  "LivestreamStartCapture"
luiReturnCount_e LUI_CoD_LuaCall_LivestreamStartCapture(lua_State *luaVM)
{
	WebMRTEnc_StartCapture(lua_tostring(luaVM, 1));
	return LUI_RETURN_0;
}

// 1406C4FF0  "LivestreamStopCaptureAsync"
luiReturnCount_e LUI_CoD_LuaCall_LivestreamStopCaptureAsync(lua_State *luaVM)
{
	lua_pushboolean(luaVM, WebMRTEnc_StopCaptureAsync());
	return LUI_RETURN_1;
}

// 1406C5030  "Url_Load_Init"
luiReturnCount_e LUI_CoD_LuaCall_Url_Load_Init(lua_State *)
{
	Url_Load_Init();
	return LUI_RETURN_0;
}

// 1406C5040  "Url_Load_Destroy"
luiReturnCount_e LUI_CoD_LuaCall_Url_Load_Destroy(lua_State *)
{
	Url_Load_Destroy();
	return LUI_RETURN_0;
}

// 1406C5050  "Url_Load_Jpeg" (URL, material)
luiReturnCount_e LUI_CoD_LuaCall_Url_Load_Jpeg(lua_State *luaVM)
{
	const char *materialName = lua_tostring(luaVM, 2);
	lua_pushnumber(luaVM, (float)Url_Load_Jpeg(lua_tostring(luaVM, 1), materialName));
	return LUI_RETURN_1;
}

// 1406C56B0  "YouTube_Get"
luiReturnCount_e LUI_CoD_LuaCall_YouTube_Get(lua_State *luaVM)
{
	lua_createtable(luaVM, 0, 0);
	WebM_YouTube_Get(luaVM);
	return LUI_RETURN_1;
}

// 1406C5850  "IsYouTubeAccountChecked" (controller)
luiReturnCount_e LUI_CoD_LuaCall_IsYouTubeAccountChecked(lua_State *luaVM)
{
	const int status = s_youTube[LUI_ToController(luaVM, 1)].status;
	lua_pushboolean(luaVM, status == YOUTUBE_STATUS_UNREGISTERED || status == YOUTUBE_STATUS_REGISTERED);
	return LUI_RETURN_1;
}

// 1406C58B0  "IsYouTubeAccountRegistered" (controller)
luiReturnCount_e LUI_CoD_LuaCall_IsYouTubeAccountRegistered(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const youTubeUser_t &account = s_youTube[controllerIndex];
	lua_pushboolean(luaVM, account.xuid == s_winUserData[controllerIndex].xuid &&
	                           account.status == YOUTUBE_STATUS_REGISTERED && account.registered);
	return LUI_RETURN_1;
}

// 1406C5EE0  "TwitterPost" (controller, text)
luiReturnCount_e LUI_CoD_LuaCall_TwitterPost(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	LiveTwitter_Post(controllerIndex, lua_tostring(luaVM, 2));
	return LUI_RETURN_0;
}

// 1406C5F20  "WebM_camera_IsAvailable", with WebM_camera_Available inlined
luiReturnCount_e LUI_CoD_LuaCall_WebM_camera_IsAvailable(lua_State *luaVM)
{
	lua_pushboolean(luaVM, webm_cameraPC && webm_cameraPC->deviceCount > 0);
	return LUI_RETURN_1;
}

// 1406C5F60  "WebM_camera_IsEnabled"
luiReturnCount_e LUI_CoD_LuaCall_WebM_camera_IsEnabled(lua_State *luaVM)
{
	lua_pushboolean(luaVM, webm_cameraPixels != nullptr);
	return LUI_RETURN_1;
}

// 1406C5F90  "WebM_camera_Enable" (material)
luiReturnCount_e LUI_CoD_LuaCall_WebM_camera_Enable(lua_State *luaVM)
{
	lua_pushboolean(luaVM, WebM_camera_Enable(lua_tostring(luaVM, 1)));
	return LUI_RETURN_1;
}

// 1406C6020  "HasMPPrivileges" (controller, not looked at)
luiReturnCount_e LUI_CoD_LuaCall_HasMPPrivileges(lua_State *luaVM)
{
	enum { PRIVILEGE_MULTIPLAYER = 254 };  // XUserPrivilege
	int reason = -1;
	lua_tointeger(luaVM, 1);
	Live_CheckPrivilege(nullptr, PRIVILEGE_MULTIPLAYER, &reason);
	lua_pushboolean(luaVM, reason == 0);
	return LUI_RETURN_1;
}

// 1406CAEF0  "IsChatRestricted" (controller): not for a player who isn't signed in
luiReturnCount_e LUI_CoD_LuaCall_IsChatRestricted(lua_State *luaVM)
{
	enum { PRIVILEGE_COMMUNICATIONS = 252 };  // XUserPrivilege
	bool restricted = false;
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	if (s_winUserData[controllerIndex].signInState > 0)
	{
		int reason = -1;
		Live_CheckPrivilege(nullptr, PRIVILEGE_COMMUNICATIONS, &reason);
		restricted = reason != 0;
	}
	lua_pushboolean(luaVM, restricted);
	return LUI_RETURN_1;
}

// 1406C7230  "GetFileshareData" (controller, slot)
luiReturnCount_e LUI_CoD_LuaCall_GetFileshareData(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	LiveFileshare_LUA_PushSlotData(controllerIndex, lua_tointeger(luaVM, 2), luaVM);
	return LUI_RETURN_1;
}

// 1406C8620  "IsEliteAvailable"
luiReturnCount_e LUI_CoD_LuaCall_IsEliteAvailable(lua_State *luaVM)
{
	lua_pushboolean(luaVM, LiveElite_IsAvailable());
	return LUI_RETURN_1;
}

// 1406C8660  "IsEliteButtonAvailable", with LiveElite_IsButtonAvailable inlined
luiReturnCount_e LUI_CoD_LuaCall_IsEliteButtonAvailable(lua_State *luaVM)
{
	lua_pushboolean(luaVM, !Com_IsDedicatedServer() && !Store_DvarGetBool(g_disableEliteButton));
	return LUI_RETURN_1;
}

// 1406C86D0  "GetCurrentYearForElite"
luiReturnCount_e LUI_CoD_LuaCall_GetCurrentYearForElite(lua_State *luaVM)
{
	lua_pushnumber(luaVM, 2012.0f);
	return LUI_RETURN_1;
}

// 1406C8780  "IsPlayerEliteRegistered" (controller)
luiReturnCount_e LUI_CoD_LuaCall_IsPlayerEliteRegistered(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	lua_pushboolean(luaVM, !Com_IsDedicatedServer() && LiveElite_IsAvailable() &&
	                           LiveElite_GetStatValue(controllerIndex, (EliteStats_e)0));
	return LUI_RETURN_1;
}

// 1406D2D70  "EReg_PlayerRefusedOrError": with one argument, a number
luiReturnCount_e LUI_CoD_LuaCall_EReg_PlayerRefusedOrError(lua_State *luaVM)
{
	if (lua_gettop(luaVM) == 1 && lua_isnumber(luaVM, 1))
		LiveElite_EReg_PlayerRefusedOrError(LUI_ToController(luaVM, 1));
	return LUI_RETURN_0;
}

// 1406D3140  "ELaunchAppExec": nothing to launch here
luiReturnCount_e LUI_CoD_LuaCall_ELaunchAppExec(lua_State *luaVM)
{
	if (lua_gettop(luaVM) == 1 && lua_isnumber(luaVM, 1))
		lua_tointeger(luaVM, 1);
	return LUI_RETURN_0;
}

// 1406BF9D0  "IsFacebookLinked" and "IsFacebookDuplicate", the same code: never here
luiReturnCount_e LUI_CoD_LuaCall_IsFacebookLinked(lua_State *luaVM)
{
	if (lua_isnumber(luaVM, 1))
		lua_tointeger(luaVM, 1);
	lua_pushboolean(luaVM, false);
	return LUI_RETURN_1;
}

// 1406C9480  "GetVotingMenuViewCount" (controller)
luiReturnCount_e LUI_CoD_LuaCall_GetVotingMenuViewCount(lua_State *luaVM)
{
	lua_pushnumber(luaVM, (float)LiveStats_GetVotingDataField(LUI_ToController(luaVM, 1), 0x3F));
	return LUI_RETURN_1;
}

// 1406C9700  "ShouldShowVoting" (controller)
luiReturnCount_e LUI_CoD_LuaCall_ShouldShowVoting(lua_State *luaVM)
{
	lua_pushboolean(luaVM, CheckVotingPopupVisibility(LUI_ToController(luaVM, 1)));
	return LUI_RETURN_1;
}

// 1406C9AF0  "ShouldShowDSPPromotion" (controller)
luiReturnCount_e LUI_CoD_LuaCall_ShouldShowDSPPromotion(lua_State *luaVM)
{
	lua_pushboolean(luaVM, CheckDSPPromotionVisibility(LUI_ToController(luaVM, 1)));
	return LUI_RETURN_1;
}

// 1406C9D40  "ShouldShowGhostUpsellPopup" (controller)
luiReturnCount_e LUI_CoD_LuaCall_ShouldShowGhostUpsellPopup(lua_State *luaVM)
{
	lua_pushboolean(luaVM, CheckGhostUpsellPopupVisibility(LUI_ToController(luaVM, 1)));
	return LUI_RETURN_1;
}

// 1406D0330  "SetUpsellPopupOpenTimestamp"
luiReturnCount_e LUI_CoD_LuaCall_SetUpsellPopupOpenTimestamp(lua_State *)
{
	s_upsellPopupOpenTimestamp = LiveStorage_GetUTC();
	return LUI_RETURN_0;
}

// 1406C9EA0  "GetMOTD"
luiReturnCount_e LUI_CoD_LuaCall_GetMOTD(lua_State *luaVM)
{
	MOTD_PushToLUA(luaVM);
	return LUI_RETURN_1;
}

// 1406C9EC0  "GetVotingData"
luiReturnCount_e LUI_CoD_LuaCall_GetVotingData(lua_State *luaVM)
{
	Voting_PushToLUA(luaVM);
	return LUI_RETURN_1;
}

// 1406C1490  "GetCodtvContent" (folder): nil without any
luiReturnCount_e LUI_CoD_LuaCall_GetCodtvContent(lua_State *luaVM)
{
	if (!UI_Codtv_PushFolderContentsToLUA(lua_tointeger(luaVM, 1), luaVM))
		lua_pushnil(luaVM);
	return LUI_RETURN_1;
}

// 1406C9FE0  "GetCounterValue" (name), with LiveCounter_GetCounterTotalByName inlined
luiReturnCount_e LUI_CoD_LuaCall_GetCounterValue(lua_State *luaVM)
{
	const int index = LiveCounter_GetCounterIndex(lua_tostring(luaVM, 1));
	lua_pushstring(luaVM, va("%lld", index == -1 ? 0 : LiveCounter_GetCounterTotal(index)));
	return LUI_RETURN_1;
}

// 1406CA0C0  "SetCombatRecordScreenshotInfo" (controller, file, size, name)
luiReturnCount_e LUI_CoD_LuaCall_SetCombatRecordScreenshotInfo(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const unsigned long long fileID = LUI_ToXuid(luaVM, 2);
	const int size = lua_tointeger(luaVM, 3);
	PCache_SetCombatRecordScreenshotInfo(controllerIndex, fileID, size, lua_tostring(luaVM, 4));
	return LUI_RETURN_0;
}

// 1406CA520  "GetCombatRecordSummaryInfo" (controller, whether it is another player's)
luiReturnCount_e LUI_CoD_LuaCall_GetCombatRecordSummaryInfo(lua_State *luaVM)
{
	const int count = lua_gettop(luaVM);
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const bool otherPlayer = count > 1 && lua_toboolean(luaVM, 2);
	LiveCombatRecord_PushSummaryInfoToLUI(luaVM, controllerIndex, otherPlayer);
	return LUI_RETURN_1;
}

// 1406CACE0  "GetRecentMedals" (controller, count)
luiReturnCount_e LUI_CoD_LuaCall_GetRecentMedals(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const int count = lua_tointeger(luaVM, 2);
	lua_createtable(luaVM, 0, 0);
	LiveStats_PushRecentMedalsToLUI(controllerIndex, count, luaVM);
	return LUI_RETURN_1;
}

// 1406CB370  "GetRecentlyUnlockedItems" (controller)
luiReturnCount_e LUI_CoD_LuaCall_GetRecentlyUnlockedItems(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	lua_createtable(luaVM, 0, 0);
	LiveStats_PushRecentlyUnlockedItemsToLUI(controllerIndex, luaVM);
	return LUI_RETURN_1;
}

// 1406CAEB0  "CanViewContent"
luiReturnCount_e LUI_CoD_LuaCall_CanViewContent(lua_State *luaVM)
{
	lua_pushboolean(luaVM, Live_CanConsoleViewContentFromUser(0));
	return LUI_RETURN_1;
}

// 1406CAF70  "CanViewContentFromUser" (player)
luiReturnCount_e LUI_CoD_LuaCall_CanViewContentFromUser(lua_State *luaVM)
{
	unsigned long long xuid = 0;
	if (lua_gettop(luaVM) == 1)
		xuid = LUI_ToXuid(luaVM, 1);
	lua_pushboolean(luaVM, Live_CanConsoleViewContentFromUser(xuid));
	return LUI_RETURN_1;
}

// 1406CD200  "GetDoubleXPGroups" (controller)
luiReturnCount_e LUI_CoD_LuaCall_GetDoubleXPGroups(lua_State *luaVM)
{
	char groups[1024];
	Live_GetXPGroupsForController(LUI_ToController(luaVM, 1), groups, sizeof(groups));
	lua_pushstring(luaVM, groups);
	return LUI_RETURN_1;
}

// 1406CD260  "GetSocialCapabilities": neither of the two
luiReturnCount_e LUI_CoD_LuaCall_GetSocialCapabilities(lua_State *luaVM)
{
	lua_pushboolean(luaVM, false);
	lua_pushboolean(luaVM, false);
	return LUI_RETURN_2;
}

// 1406CE4E0  "TogglePlayerMute" (controller, client)
luiReturnCount_e LUI_CoD_LuaCall_TogglePlayerMute(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	Session_TogglePlayerMute(&g_serverSession, controllerIndex, lua_tointeger(luaVM, 2));
	return LUI_RETURN_0;
}

// 1406CFEF0  "SendRecordEvent" (controller, event, text)
luiReturnCount_e LUI_CoD_LuaCall_SendRecordEvent(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const int eventId = lua_tointeger(luaVM, 2);
	const char *text = lua_tostring(luaVM, 3);
	int length = 0;
	while (text[length])
		++length;
	dwRecordEvent(controllerIndex, eventId, 0, text, length + 1);
	return LUI_RETURN_0;
}

// 1406D3740  "GetGamertagForController" (controller)
luiReturnCount_e LUI_CoD_LuaCall_GetGamertagForController(lua_State *luaVM)
{
	lua_pushstring(luaVM, CL_ControllerIndex_GetUsername(LUI_ToController(luaVM, 1)));
	return LUI_RETURN_1;
}

// 1406D3CB0  "GetPlayerGroupCountInt" (group), with LiveGroups_IsGroupsCountFetch inlined
luiReturnCount_e LUI_CoD_LuaCall_GetPlayerGroupCountInt(lua_State *luaVM)
{
	const char *path = lua_tostring(luaVM, 1);
	s_touchedCounts = true;
	lua_pushnumber(luaVM, (float)(int)(s_groupCountsFetched ? LiveGroups_GetCount(path) : 0));
	return LUI_RETURN_1;
}

// 1406D3D80  "IsGuestByXuid" (player): never here
luiReturnCount_e LUI_CoD_LuaCall_IsGuestByXuid(lua_State *luaVM)
{
	LUI_ToXuid(luaVM, 1);
	lua_pushboolean(luaVM, false);
	return LUI_RETURN_1;
}

// 1406D4900  "IsFeatureBanned" (feature)
luiReturnCount_e LUI_CoD_LuaCall_IsFeatureBanned(lua_State *luaVM)
{
	lua_pushboolean(luaVM, Store_IsUserPenalized(lua_tointeger(luaVM, 1)));
	return LUI_RETURN_1;
}

// 1406BC240  "HasDLCContent" (map pack)
luiReturnCount_e LUI_CoD_LuaCall_HasDLCContent(lua_State *luaVM)
{
	lua_pushboolean(luaVM, Content_PlayerHasDLCForMapPackIndex(lua_tointeger(luaVM, 1)));
	return LUI_RETURN_1;
}

// 1406BCAB0  "GetPS3MTXProductIndex" (item): always 0 here, though it looks the offer up
luiReturnCount_e LUI_CoD_LuaCall_GetPS3MTXProductIndex(lua_State *luaVM)
{
	Content_GetMTXContentOffer(lua_tointeger(luaVM, 1));
	lua_pushnumber(luaVM, 0.0f);
	return LUI_RETURN_1;
}

// 1406C9D80  "CheckDownloadStatusByOfferID": always the same answer
luiReturnCount_e LUI_CoD_LuaCall_CheckDownloadStatusByOfferID(lua_State *luaVM)
{
	lua_pushnumber(luaVM, 3.0f);
	return LUI_RETURN_1;
}

// 1406C4DC0  "CanLivestream": with the bandwidth for the lower quality at least
luiReturnCount_e LUI_CoD_LuaCall_CanLivestream(lua_State *luaVM)
{
	const int uploadSpeed = s_uploadBitsPerSec;
	lua_pushboolean(luaVM, uploadSpeed >= Store_DvarGetInt(webm_lq_bandwidth));
	return LUI_RETURN_1;
}

// 1406C5B40  "IsTwitchAccountChecked" (controller)
luiReturnCount_e LUI_CoD_LuaCall_IsTwitchAccountChecked(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	lua_pushboolean(luaVM, Store_DvarGetBool(twitchEnabled) &&
	                           (s_twitch[controllerIndex].status == TWITCH_STATUS_UNREGISTERED ||
	                            s_twitch[controllerIndex].status == TWITCH_STATUS_REGISTERED));
	return LUI_RETURN_1;
}

// 1406C5BD0  "IsTwitchAccountRegistered" (controller)
luiReturnCount_e LUI_CoD_LuaCall_IsTwitchAccountRegistered(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const twitchUser_t &user = s_twitch[controllerIndex];
	lua_pushboolean(luaVM, Store_DvarGetBool(twitchEnabled) && user.xuid == s_winUserData[controllerIndex].xuid &&
	                           user.status == TWITCH_STATUS_REGISTERED && user.unknown8[0] && user.account[0]);
	return LUI_RETURN_1;
}

// 1406C5DA0  "IsTwitterAccountChecked" (controller)
luiReturnCount_e LUI_CoD_LuaCall_IsTwitterAccountChecked(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	lua_pushboolean(luaVM, Store_DvarGetBool(twitterEnabled) &&
	                           (s_twitter[controllerIndex].status == TWITTER_STATUS_REGISTERED ||
	                            s_twitter[controllerIndex].status == TWITTER_STATUS_UNREGISTERED));
	return LUI_RETURN_1;
}

// 1406C5E30  "IsTwitterAccountRegistered" (controller)
luiReturnCount_e LUI_CoD_LuaCall_IsTwitterAccountRegistered(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const twitterUser_t &user = s_twitter[controllerIndex];
	lua_pushboolean(luaVM, Store_DvarGetBool(twitterEnabled) && user.xuid == s_winUserData[controllerIndex].xuid &&
	                           user.status == TWITTER_STATUS_REGISTERED && user.accountID);
	return LUI_RETURN_1;
}

// live/live_elite.cpp's LiveElite_IsPlayerValidated (inlined)
static inline bool LiveElite_HasStat(ControllerIndex_t controllerIndex, int stat)  // name made up
{
	return !Com_IsDedicatedServer() && LiveElite_IsAvailable() && LiveElite_GetStatValue(controllerIndex, (EliteStats_e)stat);
}

// 1406C8970  "IsPlayerEliteFounder" (controller): the founder's stat, for a member
luiReturnCount_e LUI_CoD_LuaCall_IsPlayerEliteFounder(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	bool isFounder = false;
	if (!Com_IsDedicatedServer() && LiveElite_IsAvailable())
	{
		isFounder = LiveElite_GetStatValue(controllerIndex, (EliteStats_e)1);
		isFounder = LiveElite_HasStat(controllerIndex, 0) && isFounder;
	}
	lua_pushboolean(luaVM, isFounder);
	return LUI_RETURN_1;
}

// 1406C8A10  "CheckAccountNameForEliteAccount": one argument, a text
luiReturnCount_e LUI_CoD_LuaCall_CheckAccountNameForEliteAccount(lua_State *luaVM)
{
	bool isValid = false;
	if (lua_gettop(luaVM) == 1 && lua_isstring(luaVM, 1))
		isValid = UI_VerifyString(lua_tostring(luaVM, 1));
	lua_pushboolean(luaVM, isValid);
	return LUI_RETURN_1;
}

// 1406C8BF0  "CheckPasswordForEliteAccount": two arguments, the same password twice
luiReturnCount_e LUI_CoD_LuaCall_CheckPasswordForEliteAccount(lua_State *luaVM)
{
	int status = 0;
	if (lua_gettop(luaVM) == 2 && lua_isstring(luaVM, 1) && lua_isstring(luaVM, 2))
	{
		const char *confirmation = lua_tostring(luaVM, 2);
		status = LiveElite_IsPlayerPasswordValidated(lua_tostring(luaVM, 1), confirmation);
	}
	lua_pushnumber(luaVM, (float)status);
	return LUI_RETURN_1;
}

// 1406D2CD0  "ERegPopup_ShouldShow" and "EWelcomePopup_ShouldShow", the same code: never here
luiReturnCount_e LUI_CoD_LuaCall_ERegPopup_ShouldShow(lua_State *luaVM)
{
	if (LiveElite_IsAvailable() && lua_gettop(luaVM) == 1 && lua_isnumber(luaVM, 1))
		lua_tointeger(luaVM, 1);
	lua_pushnumber(luaVM, 0.0f);
	return LUI_RETURN_1;
}

// 1406D2EF0  "PlatformSupportsAutoFill": this one doesn't
luiReturnCount_e LUI_CoD_LuaCall_PlatformSupportsAutoFill(lua_State *luaVM)
{
	if (lua_gettop(luaVM) == 1 && lua_isnumber(luaVM, 1))
		lua_tointeger(luaVM, 1);
	lua_pushboolean(luaVM, false);
	return LUI_RETURN_1;
}

// 1406D2F80  "PlayerRequestedAutoFill": nothing to do here
luiReturnCount_e LUI_CoD_LuaCall_PlayerRequestedAutoFill(lua_State *luaVM)
{
	if (lua_gettop(luaVM) == 2 && lua_isnumber(luaVM, 1) && lua_isboolean(luaVM, 2))
	{
		lua_tointeger(luaVM, 1);
		lua_toboolean(luaVM, 2);
	}
	return LUI_RETURN_0;
}

// 1406D30A0  "ELaunchAppSearch" and "ELaunchAppStore", the same code: nothing to launch here
luiReturnCount_e LUI_CoD_LuaCall_ELaunchAppSearch(lua_State *luaVM)
{
	if (lua_gettop(luaVM) != 1 || !lua_isnumber(luaVM, 1))
		return LUI_RETURN_0;
	lua_tointeger(luaVM, 1);
	lua_pushboolean(luaVM, false);
	return LUI_RETURN_1;
}

// An item of the store: its number, or its name
static int LUI_ToMTX(lua_State *luaVM, int index)  // name made up: written out at each use
{
	return lua_isnumber(luaVM, index) ? lua_tointeger(luaVM, index) : Content_GetMTXID(lua_tostring(luaVM, index));
}

// 1406BC760  "HasMTX" (controller, item): whether anybody here does
luiReturnCount_e LUI_CoD_LuaCall_HasMTX(lua_State *luaVM)
{
	lua_pushboolean(luaVM, HasMTX(LUI_ToMTX(luaVM, 2)));
	return LUI_RETURN_1;
}

// 1406BC800  "IsMTXHidden" (item)
luiReturnCount_e LUI_CoD_LuaCall_IsMTXHidden(lua_State *luaVM)
{
	lua_pushboolean(luaVM, Content_IsMTXHidden(LUI_ToMTX(luaVM, 1)));
	return LUI_RETURN_1;
}

// 1406BC8A0  "SkipMTXItem" (item)
luiReturnCount_e LUI_CoD_LuaCall_SkipMTXItem(lua_State *luaVM)
{
	lua_pushboolean(luaVM, Content_SkipMTXItem(LUI_ToMTX(luaVM, 1)));
	return LUI_RETURN_1;
}

// 1406BC940  "IsMTXAvailable" (item)
luiReturnCount_e LUI_CoD_LuaCall_IsMTXAvailable(lua_State *luaVM)
{
	lua_pushboolean(luaVM, Content_IsMTXAvailable(LUI_ToMTX(luaVM, 1)));
	return LUI_RETURN_1;
}

// 1406CAD60  "GetRecentChallenges" (controller, whether)
luiReturnCount_e LUI_CoD_LuaCall_GetRecentChallenges(lua_State *luaVM)
{
	const int count = lua_gettop(luaVM);
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const bool unknown = count == 2 && lua_toboolean(luaVM, 2);
	lua_createtable(luaVM, 0, 0);
	LiveStats_PushRecentChallengesToLUI(controllerIndex, luaVM, unknown, 0);
	return LUI_RETURN_1;
}

// 1406CE440  "IsPlayerMuteToggled" (controller, client): nothing for another kind of muting
luiReturnCount_e LUI_CoD_LuaCall_IsPlayerMuteToggled(lua_State *luaVM)
{
	lua_tointeger(luaVM, 1);
	const SessionUser &user = g_serverSession.dyn.users[lua_tointeger(luaVM, 2)];
	if (user.registered)
	{
		switch (CL_IsPlayerMuted(LOCAL_CLIENT_0, user.xuid))
		{
		case 0:
			lua_pushboolean(luaVM, false);
			return LUI_RETURN_1;
		case 4:
			lua_pushboolean(luaVM, true);
			return LUI_RETURN_1;
		}
	}
	return LUI_RETURN_0;
}

// 1406CE5E0  "GetMatchScoreboardClientXuid" (client): as text, Lua's numbers are floats
luiReturnCount_e LUI_CoD_LuaCall_GetMatchScoreboardClientXuid(lua_State *luaVM)
{
	char xuid[21] = {};
	const SessionUser &user = g_serverSession.dyn.users[lua_tointeger(luaVM, 1)];
	if (!user.registered)
		return LUI_RETURN_0;
	Com_sprintf(xuid, sizeof(xuid), "%lld", user.xuid);
	lua_pushstring(luaVM, xuid);
	return LUI_RETURN_1;
}

// 1406BC9E0  "PurchaseMTX" (controller, item, where it was asked for)
luiReturnCount_e LUI_CoD_LuaCall_PurchaseMTX(lua_State *luaVM)
{
	if (lua_gettop(luaVM) == 3)
		lua_tostring(luaVM, 3);
	const int mtx = LUI_ToMTX(luaVM, 2);
	lua_tointeger(luaVM, 1);
	Content_GetMTXContentName(mtx);  // Content_PurchaseMTX inlined: here it only looks the two up
	Content_GetMTXContentOffer(mtx);
	return LUI_RETURN_0;
}

// 1406CAE00  "GetChallenges" (controller, type, one more, and one that isn't used)
luiReturnCount_e LUI_CoD_LuaCall_GetChallenges(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const int type = CL_GetChallengeType(lua_tostring(luaVM, 2));
	const int unknown = lua_tointeger(luaVM, 3);
	lua_tointeger(luaVM, 4);
	lua_createtable(luaVM, 0, 0);
	LiveStats_PushChallengesToLUI(controllerIndex, luaVM, type, unknown);
	return LUI_RETURN_1;
}

// 1406B7A30  "CheckNetConnection" ("IsGDK" and five more are the same code)
luiReturnCount_e LUI_CoD_LuaCall_CheckNetConnection(lua_State *luaVM)
{
	lua_pushboolean(luaVM, true);
	return LUI_RETURN_1;
}

// 1406C9DA0  "GetDLC0PublisherOfferId" (three more are the same code): none here
luiReturnCount_e LUI_CoD_LuaCall_GetDLC0PublisherOfferId(lua_State *luaVM)
{
	lua_pushnil(luaVM);
	return LUI_RETURN_1;
}

// 1406C2010  "ECACImport_ShouldShow" (five more are the same code): never here
luiReturnCount_e LUI_CoD_LuaCall_ECACImport_ShouldShow(lua_State *luaVM)
{
	lua_pushnumber(luaVM, 0.0f);
	return LUI_RETURN_1;
}
}
#endif
