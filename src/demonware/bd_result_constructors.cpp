// Store task-result construction. Only initialize the fields written by
// each constructor: callers also reuse storage containing previous results.
#ifdef T6_STORE
#include "demonware/bd_result_stats.h"
#include "live/live_groups.h"
#include <string.h>

using namespace BdResults;

extern "C" TaskResult *BdConstructTaskResult(TaskResult *);
extern "C" void BdDestroyTaskResult(TaskResult *);

namespace
{
void StartResult(void *storage, TaskResult::Methods *methods)
{
	auto *base = static_cast<TaskResult *>(storage);
	BdConstructTaskResult(base);
	base->vtable = methods;
}
}

#define RESULT_DESTRUCTOR(Type)                                \
	extern "C" void BdDestroy##Type(TaskResult *result)         \
	{                                                          \
		result->vtable = &Bd##Type##Vtable;                     \
		BdDestroyTaskResult(result);                            \
	}

extern "C" TaskResult::Methods BdMatchMakingInfoVtable;
extern "C" TaskResult::Methods BdNotificationVtable;
extern "C" TaskResult::Methods BdEventLogIDVtable;
extern "C" TaskResult::Methods BdPerformanceValueVtable;
extern "C" TaskResult::Methods BdStatsInfoVtable;
extern "C" TaskResult::Methods BdSessionParamsVtable;
extern "C" TaskResult::Methods BdFileInfoVtable;
extern "C" TaskResult::Methods BdFileDataVtable;
extern "C" TaskResult::Methods BdFeatureBanInfoVtable;
extern "C" TaskResult::Methods BdCounterValueVtable;
extern "C" TaskResult::Methods BdGroupCountVtable;
extern "C" TaskResult::Methods BdTimeStampVtable;

RESULT_DESTRUCTOR(MatchMakingInfo)
RESULT_DESTRUCTOR(Notification)
RESULT_DESTRUCTOR(EventLogID)
RESULT_DESTRUCTOR(PerformanceValue)
RESULT_DESTRUCTOR(StatsInfo)
RESULT_DESTRUCTOR(FileInfo)
RESULT_DESTRUCTOR(FileData)
RESULT_DESTRUCTOR(FeatureBanInfo)

extern "C" TaskResult *BdConstructNotification(TaskResult *result)
{
	StartResult(result, &BdNotificationVtable);
	return result;
}

extern "C" bdEventLogID *BdConstructEventLogID(bdEventLogID *result)
{
	StartResult(result, &BdEventLogIDVtable);
	result->m_eventLogID = 0;
	return result;
}

extern "C" PerformanceValue *BdConstructPerformanceValue(PerformanceValue *result)
{
	StartResult(result, &BdPerformanceValueVtable);
	result->m_entityID = 0;
	result->m_performanceValue = 0;
	return result;
}

extern "C" StatsInfo *BdConstructStatsInfo(StatsInfo *result)
{
	StartResult(result, &BdStatsInfoVtable);
	result->m_leaderboardID = 0;
	result->m_entityID = 0;
	result->m_writeType = 1;
	result->m_rating = 0;
	result->m_rank = 0;
	result->m_secondsSinceUpdate = 0;
	memset(result->m_entityName, 0, sizeof(result->m_entityName));
	return result;
}

extern "C" bdFileInfo *BdConstructFileInfo(bdFileInfo *result)
{
	StartResult(result, &BdFileInfoVtable);
	result->m_fileID = 0;
	result->m_createTime = 0;
	result->m_modifedTime = 0;
	result->m_visibility = 2;
	result->m_ownerID = 0;
	result->m_fileSize = 0;
	memset(result->m_fileName, 0, sizeof(result->m_fileName));
	return result;
}

extern "C" bdFeatureBanInfo *BdConstructFeatureBanInfo(bdFeatureBanInfo *result)
{
	StartResult(result, &BdFeatureBanInfoVtable);
	result->m_category = 0;
	result->m_secondsRemaining = 0;
	return result;
}

extern "C" bdCounterValue *BdConstructCounterValue(bdCounterValue *result)
{
	StartResult(result, &BdCounterValueVtable);
	result->m_counterID = 0;
	result->m_counterValue = 0;
	return result;
}

extern "C" GroupCount *BdConstructGroupCount(GroupCount *result)
{
	StartResult(result, &BdGroupCountVtable);
	result->groupID = 0;
	result->count = 0;
	return result;
}

extern "C" bdTimeStamp *BdConstructTimeStamp(bdTimeStamp *result)
{
	StartResult(result, &BdTimeStampVtable);
	result->m_timeStamp = 0;
	return result;
}

extern "C" TaskResult *BdConstructSessionParams(TaskResult *result)
{
	result->vtable = &BdSessionParamsVtable;
	return result;
}

extern "C" void BdDestroySessionParams(TaskResult *result)
{
	result->vtable = &BdSessionParamsVtable;
}

extern "C" bdFileData *BdConstructFileData(bdFileData *result, void *data, unsigned size)
{
	StartResult(result, &BdFileDataVtable);
	result->m_fileData = data;
	result->m_fileSize = size;
	return result;
}

#ifndef T6_STORE_SP
extern "C" TaskResult::Methods BdCategorizedRatingInfoVtable;
extern "C" TaskResult::Methods BdRatingInfoVtable;
extern "C" TaskResult::Methods BdStatsInfoExVtable;
extern "C" TaskResult::Methods BdTeamProfileVtable;
extern "C" TaskResult::Methods BdProfileInfoVtable;
extern "C" TaskResult::Methods BdLeagueUserTeamResultVtable;
extern "C" TaskResult::Methods BdLeagueTeamInfoVtable;
extern "C" TaskResult::Methods BdLeagueSubdivisionInfoVtable;
extern "C" TaskResult::Methods BdLeagueSubdivisionHistoryResultVtable;
extern "C" TaskResult::Methods BdLeagueTeamMemberInfoVtable;
extern "C" TaskResult::Methods BdLeagueSubdivisionResultVtable;
extern "C" TaskResult::Methods BdLeagueStatsInfoVtable;
extern "C" TaskResult::Methods BdGenericLeagueIDVtable;
extern "C" TaskResult::Methods BdBoolResultVtable;
extern "C" TaskResult::Methods BdTwitchUserInfoVtable;
extern "C" TaskResult::Methods BdYouTubeAuthorizationCodeVtable;
extern "C" TaskResult::Methods BdYouTubeUserTokenVtable;
extern "C" TaskResult::Methods BdTagVtable;
extern "C" TaskResult::Methods BdTeamInfoVtable;
extern "C" TaskResult::Methods BdSubscriptionInfoVtable;
extern "C" TaskResult::Methods BdTeamMemberVtable;
extern "C" TaskResult::Methods BdUCDAccountStatusVtable;
extern "C" TaskResult::Methods BdFileIDVtable;
extern "C" TaskResult::Methods BdRichPresenceInfoVtable;
extern "C" TaskResult::Methods BdUserInfoVtable;
extern "C" TaskResult::Methods BdTwitterAccountVtable;

RESULT_DESTRUCTOR(RatingInfo)
RESULT_DESTRUCTOR(StatsInfoEx)
RESULT_DESTRUCTOR(TeamProfile)
RESULT_DESTRUCTOR(ProfileInfo)
RESULT_DESTRUCTOR(LeagueUserTeamResult)
RESULT_DESTRUCTOR(LeagueTeamInfo)
RESULT_DESTRUCTOR(LeagueSubdivisionInfo)
RESULT_DESTRUCTOR(LeagueSubdivisionHistoryResult)
RESULT_DESTRUCTOR(LeagueTeamMemberInfo)
RESULT_DESTRUCTOR(LeagueSubdivisionResult)
RESULT_DESTRUCTOR(LeagueStatsInfo)
RESULT_DESTRUCTOR(GenericLeagueID)
RESULT_DESTRUCTOR(Tag)
RESULT_DESTRUCTOR(TeamInfo)
RESULT_DESTRUCTOR(SubscriptionInfo)
RESULT_DESTRUCTOR(UCDAccountStatus)
RESULT_DESTRUCTOR(UserInfo)

extern "C" CategorizedRatingInfo *BdConstructCategorizedRatingInfo(CategorizedRatingInfo *result)
{
	StartResult(result, &BdCategorizedRatingInfoVtable);
	result->base.m_entityID = 0;
	result->base.m_rating = 0;
	result->m_category = 0;
	return result;
}

extern "C" RatingInfo *BdConstructRatingInfo(RatingInfo *result)
{
	StartResult(result, &BdRatingInfoVtable);
	result->m_entityID = 0;
	result->m_rating = 0;
	return result;
}

extern "C" bdStatsInfoEx *BdConstructStatsInfoEx(bdStatsInfoEx *result)
{
	StartResult(result, &BdStatsInfoExVtable);
	result->m_leaderboardID = 0;
	result->m_error = 0;
	result->m_entityID = 0;
	result->m_statsInfo = nullptr;
	return result;
}

extern "C" bdTeamProfile *BdConstructTeamProfile(bdTeamProfile *result)
{
	StartResult(result, &BdTeamProfileVtable);
	return result;
}

extern "C" ProfileInfo *BdConstructProfileInfo(ProfileInfo *result)
{
	StartResult(result, &BdProfileInfoVtable);
	result->m_entityID = 0;
	return result;
}

extern "C" LeagueUserTeamResult *BdConstructLeagueUserTeamResult(LeagueUserTeamResult *result)
{
	StartResult(result, &BdLeagueUserTeamResultVtable);
	result->m_teamID = 0;
	result->m_iconLength = 0;
	result->m_lastLoginTimestamp = 0;
	result->m_name[0] = 0;
	return result;
}

extern "C" LeagueTeamInfo *BdConstructLeagueTeamInfo(LeagueTeamInfo *result)
{
	StartResult(result, &BdLeagueTeamInfoVtable);
	result->m_teamID = 0;
	result->m_createdTime = 0;
	result->m_iconLength = 0;
	result->m_name[0] = 0;
	return result;
}

extern "C" bdLeagueSubdivisionHistoryResult *BdConstructLeagueSubdivisionHistoryResult(bdLeagueSubdivisionHistoryResult *result)
{
	StartResult(result, &BdLeagueSubdivisionHistoryResultVtable);
	result->m_seasonID = 0;
	result->m_subdivisionID = 0;
	return result;
}

extern "C" bdLeagueSubdivisionResult *BdConstructLeagueSubdivisionResult(bdLeagueSubdivisionResult *result)
{
	StartResult(result, &BdLeagueSubdivisionResultVtable);
	result->m_teamID = 0;
	result->m_leagueID = 0;
	result->m_subdivisionID = 0;
	result->m_metadataLength = 0;
	return result;
}

extern "C" bdLeagueStatsInfo *BdConstructLeagueStatsInfo(bdLeagueStatsInfo *result)
{
	StartResult(result, &BdLeagueStatsInfoVtable);
	result->m_teamID = 0;
	result->m_subdivisionID = 0;
	result->m_writeType = 0;
	result->m_rating = 0;
	result->m_rank = 0;
	result->m_secondsSinceUpdate = 0;
	result->m_name[0] = 0;
	for (int &value : result->m_integers)
		value = 0x7fffffff;
	for (float &value : result->m_floats)
		value = 2147483648.0f;
	return result;
}

extern "C" bdGenericLeagueID *BdConstructGenericLeagueID(bdGenericLeagueID *result)
{
	StartResult(result, &BdGenericLeagueIDVtable);
	result->m_id = 0;
	return result;
}

extern "C" bdBoolResult *BdConstructBoolResult(bdBoolResult *result)
{
	StartResult(result, &BdBoolResultVtable);
	result->m_result = false;
	return result;
}

extern "C" bdTwitchUserInfo *BdConstructTwitchUserInfo(bdTwitchUserInfo *result)
{
	StartResult(result, &BdTwitchUserInfoVtable);
	memset(result->m_token, 0, sizeof(result->m_token));
	memset(result->m_username, 0, sizeof(result->m_username));
	return result;
}

extern "C" bdYouTubeAuthorizationCode *BdConstructYouTubeAuthorizationCode(bdYouTubeAuthorizationCode *result)
{
	StartResult(result, &BdYouTubeAuthorizationCodeVtable);
	memset(result->m_userCode, 0, sizeof(result->m_userCode));
	memset(result->m_verificationUrl, 0, sizeof(result->m_verificationUrl));
	return result;
}

extern "C" bdYouTubeUserToken *BdConstructYouTubeUserToken(bdYouTubeUserToken *result)
{
	StartResult(result, &BdYouTubeUserTokenVtable);
	memset(result->m_tokenType, 0, sizeof(result->m_tokenType));
	memset(result->m_token, 0, sizeof(result->m_token));
	memset(result->m_tokenSecret, 0, sizeof(result->m_tokenSecret));
	memset(result->m_keyIdentifier, 0, sizeof(result->m_keyIdentifier));
	result->m_tokenTTL = 0;
	result->m_expiryTime = 0;
	return result;
}

extern "C" TeamInfo *BdConstructTeamInfo(TeamInfo *result)
{
	StartResult(result, &BdTeamInfoVtable);
	result->m_teamID = 0;
	result->m_ownerUserID = 0;
	return result;
}

extern "C" SubscriptionInfo *BdConstructSubscriptionInfo(SubscriptionInfo *result)
{
	StartResult(result, &BdSubscriptionInfoVtable);
	result->m_userID = 0;
	result->m_subscriptionType = 0;
	result->m_subscriptionLevel = 0;
	result->m_daysToExpiry = 0;
	return result;
}

extern "C" UCDAccountStatus *BdConstructUCDAccountStatus(UCDAccountStatus *result)
{
	StartResult(result, &BdUCDAccountStatusVtable);
	result->m_hasUCDAccount = false;
	result->m_marketingOptIn = false;
	result->m_emailVerified = false;
	result->m_isEliteMember = false;
	result->m_isEliteFounder = false;
	result->m_isElitePaid = 0;
	return result;
}

extern "C" bdUserInfo *BdConstructUserInfo(bdUserInfo *result)
{
	StartResult(result, &BdUserInfoVtable);
	result->m_userID = 0;
	return result;
}

extern "C" bdTwitterAccount *BdConstructTwitterAccount(bdTwitterAccount *result)
{
	StartResult(result, &BdTwitterAccountVtable);
	return result;
}

bdTeamMember::bdTeamMember()
{
	StartResult(this, &BdTeamMemberVtable);
	m_userID = 0;
	m_isOnline = false;
	m_status = 0;
}

bdTeamMember::~bdTeamMember()
{
	base.vtable = &BdTeamMemberVtable;
	BdDestroyTaskResult(&base);
}

void bdFileID_construct(bdFileID *result)
{
	StartResult(result, &BdFileIDVtable);
	result->m_fileID = 0;
}

void bdFileID_destroy(bdFileID *result)
{
	result->vtable = &BdFileIDVtable;
	BdDestroyTaskResult(reinterpret_cast<TaskResult *>(result));
}

extern "C" bdRichPresenceInfo *BdConstructRichPresenceInfo(bdRichPresenceInfo *result, const void *data, unsigned size)
{
	StartResult(result, &BdRichPresenceInfoVtable);
	result->m_online = false;
	// B1402: null input still records the clamped size.
	result->m_count = size < sizeof(result->m_richPresence) ? size : sizeof(result->m_richPresence);
	if (data)
		memcpy(result->m_richPresence, data, result->m_count);
	return result;
}
#endif
#undef RESULT_DESTRUCTOR
#endif
