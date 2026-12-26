#pragma once
#include "demonware/bd_result_store.h"
#include "live/live_leagues_store.h"

namespace BdResults
{
struct PerformanceValue
{
	TaskResult base;
	unsigned long long m_entityID;
	long long m_performanceValue;
};

struct RatingInfo
{
	TaskResult base;
	unsigned long long m_entityID;
	unsigned char m_rating;
};

struct CategorizedRatingInfo
{
	RatingInfo base;
	unsigned short m_category;
};

struct StatsInfo
{
	TaskResult base;
	unsigned m_leaderboardID;
	unsigned long long m_entityID;
	unsigned m_writeType;
	long long m_rating;
	unsigned long long m_rank;
	char m_entityName[65];
	unsigned m_secondsSinceUpdate;
};

struct ProfileInfo
{
	TaskResult base;
	unsigned long long m_entityID;
};

struct TeamInfo
{
	TaskResult base;
	unsigned long long m_teamID;
	unsigned long long m_ownerUserID;
	char m_teamName[64];
	unsigned char m_memberStatus;
};

struct UCDAccountStatus
{
	TaskResult base;
	bool m_hasUCDAccount;
	bool m_marketingOptIn;
	bool m_emailVerified;
	bool m_isEliteMember;
	bool m_isEliteFounder;
	int m_isElitePaid;
};

struct SubscriptionInfo
{
	TaskResult base;
	unsigned long long m_userID;
	unsigned m_subscriptionType;
	unsigned m_subscriptionLevel;
	int m_daysToExpiry;
	bool m_canExpire;
};

struct LeagueUserTeamResult
{
	TaskResult base;
	unsigned long long m_teamID;
	char m_name[65];
	unsigned char m_icon[1024];
	unsigned m_iconLength;
	unsigned m_lastLoginTimestamp;
};

struct LeagueTeamInfo
{
	TaskResult base;
	unsigned long long m_teamID;
	unsigned m_createdTime;
	char m_name[65];
	unsigned char m_icon[1024];
	unsigned m_iconLength;
};

static_assert(__builtin_offsetof(PerformanceValue, m_performanceValue) == 0x10);
static_assert(__builtin_offsetof(RatingInfo, m_rating) == 0x10);
static_assert(__builtin_offsetof(CategorizedRatingInfo, m_category) == 0x18);
static_assert(__builtin_offsetof(StatsInfo, m_entityID) == 0x10);
static_assert(__builtin_offsetof(StatsInfo, m_rating) == 0x20);
static_assert(__builtin_offsetof(StatsInfo, m_secondsSinceUpdate) == 0x74);
static_assert(__builtin_offsetof(TeamInfo, m_memberStatus) == 0x58);
static_assert(__builtin_offsetof(UCDAccountStatus, m_isElitePaid) == 0x10);
static_assert(__builtin_offsetof(SubscriptionInfo, m_canExpire) == 0x1c);
static_assert(__builtin_offsetof(LeagueUserTeamResult, m_iconLength) == 0x454);
static_assert(__builtin_offsetof(LeagueTeamInfo, m_iconLength) == 0x458);
static_assert(__builtin_offsetof(bdLeagueStatsInfo, m_floats) == 0x48);
static_assert(__builtin_offsetof(bdLeagueStatsInfo, m_name) == 0x5c);

} // namespace BdResults
