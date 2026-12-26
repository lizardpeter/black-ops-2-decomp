// Store bdTaskResult subclasses. The RTTI vftables share sizeOf and some
// deleting destructors. Give each distinct entry point one definition.
#ifdef T6_STORE
#include "demonware/bd_remote_task.h"

extern "C" void BdDestroyTaskResult(TaskResult *);
extern "C" void BdFree(void *);

namespace
{
TaskResult *FreeResult(TaskResult *result, unsigned flags)
{
	if ((flags & 1) && !(flags & 4))  // placement delete is empty
		BdFree(result);
	return result;
}
}

#define RESULT_SIZE(Type, Size) \
	extern "C" unsigned Bd##Type##SizeOf(const TaskResult *) { return Size; }

#define DELETE_RESULT_BASE_ONLY(Type)                                \
	extern "C" TaskResult *BdDelete##Type(TaskResult *result, unsigned flags) \
	{                                                                \
		BdDestroyTaskResult(result);                                  \
		return FreeResult(result, flags);                             \
	}

#define DELETE_RESULT(Type)                                          \
	extern "C" TaskResult::Methods Bd##Type##Vtable;                   \
	extern "C" TaskResult *BdDelete##Type(TaskResult *result, unsigned flags) \
	{                                                                \
		result->vtable = &Bd##Type##Vtable;                           \
		BdDestroyTaskResult(result);                                  \
		return FreeResult(result, flags);                             \
	}

// Folded across bdSessionID, bdEventLogID, bdTeamProfile, bdProfileInfo, bdGenericLeagueID, bdBoolResult, bdFileID, bdGroupCount, bdTimeStamp.
RESULT_SIZE(SessionID, 0x10)
RESULT_SIZE(MatchMakingInfo, 0x120)
RESULT_SIZE(Notification, 0xf0)
// Folded across bdPerformanceValue, bdRatingInfo, bdLeagueSubdivisionHistoryResult, bdTag, bdFileData, bdFeatureBanInfo, bdCounterValue, bdKeyValuePair, bdUCDAccountStatus.
RESULT_SIZE(PerformanceValue, 0x18)
RESULT_SIZE(StatsInfo, 0x78)
RESULT_SIZE(SessionParams, 0x8)
RESULT_SIZE(FileInfo, 0xb0)
RESULT_SIZE(DMLHierarchicalInfo, 0x130)
#if !defined(T6_STORE_SP)
// Folded across bdLeagueUserTeamResult, bdLeagueTeamInfo.
RESULT_SIZE(LeagueUserTeamResult, 0x460)
RESULT_SIZE(LeagueSubdivisionInfo, 0x1030)
RESULT_SIZE(LeagueTeamMemberInfo, 0x4a8)
RESULT_SIZE(LeagueSubdivisionResult, 0x1028)
RESULT_SIZE(LeagueStatsInfo, 0xa0)
RESULT_SIZE(TwitchUserInfo, 0x510)
RESULT_SIZE(YouTubeAuthorizationCode, 0x230)
RESULT_SIZE(YouTubeUserToken, 0x1698)
RESULT_SIZE(FileMetaData, 0xa28)
// Folded across bdTeamInfo, bdTeamMember.
RESULT_SIZE(TeamInfo, 0x60)
RESULT_SIZE(UCDAccountInfo, 0x4d9)
RESULT_SIZE(VoteRankStatsInfo, 0xd0)
RESULT_SIZE(RichPresenceInfo, 0x30)
RESULT_SIZE(UserInfo, 0x50)
RESULT_SIZE(TwitterAccount, 0x90)
#endif
// Folded across bdSessionID, bdGroupCount, bdTimeStamp.
DELETE_RESULT_BASE_ONLY(SessionID)
DELETE_RESULT(MatchMakingInfo)
DELETE_RESULT(Notification)
DELETE_RESULT(EventLogID)
DELETE_RESULT(PerformanceValue)
DELETE_RESULT(StatsInfo)
extern "C" TaskResult::Methods BdSessionParamsVtable;
extern "C" TaskResult *BdDeleteSessionParams(TaskResult *result, unsigned flags)
{
	result->vtable = &BdSessionParamsVtable;
	return FreeResult(result, flags);
}
DELETE_RESULT(FileInfo)
DELETE_RESULT(FileData)
DELETE_RESULT(FeatureBanInfo)
// Folded across bdCounterValue, bdKeyValuePair.
DELETE_RESULT_BASE_ONLY(CounterValue)
#if !defined(T6_STORE_SP)
DELETE_RESULT(RatingInfo)
// The derived destructor has already entered its bdRatingInfo base.
extern "C" TaskResult *BdDeleteCategorizedRatingInfo(TaskResult *result, unsigned flags)
{
	return BdDeleteRatingInfo(result, flags);
}
DELETE_RESULT(StatsInfoEx)
DELETE_RESULT(TeamProfile)
DELETE_RESULT(ProfileInfo)
DELETE_RESULT(LeagueUserTeamResult)
DELETE_RESULT(LeagueTeamInfo)
DELETE_RESULT(LeagueSubdivisionInfo)
DELETE_RESULT(LeagueSubdivisionHistoryResult)
DELETE_RESULT(LeagueTeamMemberInfo)
DELETE_RESULT(LeagueSubdivisionResult)
DELETE_RESULT(LeagueStatsInfo)
DELETE_RESULT(GenericLeagueID)
DELETE_RESULT(BoolResult)
DELETE_RESULT(TwitchUserInfo)
DELETE_RESULT_BASE_ONLY(YouTubeAuthorizationCode)
DELETE_RESULT_BASE_ONLY(YouTubeUserToken)
DELETE_RESULT(Tag)
DELETE_RESULT(TeamInfo)
DELETE_RESULT(SubscriptionInfo)
DELETE_RESULT(UCDAccountInfo)
DELETE_RESULT(TeamMember)
DELETE_RESULT(UCDAccountStatus)
DELETE_RESULT(FileID)
DELETE_RESULT_BASE_ONLY(RichPresenceInfo)
DELETE_RESULT(UserInfo)
DELETE_RESULT(TwitterAccount)
#endif

DELETE_RESULT(ChannelInfo)
RESULT_SIZE(ChannelInfo, 0x28)
DELETE_RESULT(ChannelMember)
RESULT_SIZE(ChannelMember, 0x58)
DELETE_RESULT(YouTubeRegistrationResult)
DELETE_RESULT(DMLInfo)
RESULT_SIZE(DMLInfo, 0x118)
DELETE_RESULT(ConsoleID)
#ifndef T6_STORE_SP
DELETE_RESULT(URL)
RESULT_SIZE(URL, 0x218)
DELETE_RESULT(PreCopyResult)
RESULT_SIZE(PreCopyResult, 0x198)
#endif

#undef RESULT_SIZE
#undef DELETE_RESULT_BASE_ONLY
#undef DELETE_RESULT
#endif
