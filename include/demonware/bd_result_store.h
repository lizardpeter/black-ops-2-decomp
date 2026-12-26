#pragma once
#include "demonware/bd_remote_task.h"

// bdTaskResult subclasses. Field names from the server types, offsets from
// Store deserialize and sizeOf. The first word is the task result vftable.
struct bdSessionID
{
	TaskResult base;
	unsigned char m_sessionID[8];
};

struct bdEventLogID
{
	TaskResult base;
	unsigned long long m_eventLogID;
};

struct bdBoolResult
{
	TaskResult base;
	bool m_result;
};

struct bdCounterValue
{
	TaskResult base;
	unsigned m_counterID;
	long long m_counterValue;
};

struct bdRichPresenceInfo
{
	TaskResult base;
	bool m_online;
	unsigned char m_richPresence[32];
	unsigned m_count;
};

struct bdTeamProfile
{
	TaskResult base;
	unsigned long long m_teamID;
};

struct bdLeagueSubdivisionHistoryResult
{
	TaskResult base;
	unsigned long long m_seasonID;
	unsigned long long m_subdivisionID;
};

struct bdFeatureBanInfo
{
	TaskResult base;
	unsigned long long m_category;
	unsigned m_secondsRemaining;
};

class bdTeamMember
{
public:
	TaskResult base;
	unsigned long long m_teamID;
	unsigned long long m_userID;
	char m_userName[64];
	bool m_isOnline;
	unsigned char m_status;
	bdTeamMember();
	~bdTeamMember();
};

struct bdUserInfo
{
	TaskResult base;
	unsigned long long m_userID;
	char m_userName[64];
};

struct bdTimeStamp
{
	TaskResult base;
	unsigned m_timeStamp;
};

struct bdTwitterAccount
{
	TaskResult base;
	unsigned long long m_accountID;
	char m_accountName[128];
};

static_assert(sizeof(bdSessionID) == 0x10);
static_assert(sizeof(bdEventLogID) == 0x10);
static_assert(sizeof(bdBoolResult) == 0x10);
static_assert(__builtin_offsetof(bdCounterValue, m_counterValue) == 0x10);
static_assert(__builtin_offsetof(bdRichPresenceInfo, m_richPresence) == 9);
static_assert(__builtin_offsetof(bdRichPresenceInfo, m_count) == 0x2c);
static_assert(sizeof(bdTeamProfile) == 0x10);
static_assert(__builtin_offsetof(bdLeagueSubdivisionHistoryResult, m_subdivisionID) == 0x10);
static_assert(__builtin_offsetof(bdFeatureBanInfo, m_secondsRemaining) == 0x10);
static_assert(__builtin_offsetof(bdTeamMember, m_userName) == 0x18);
static_assert(__builtin_offsetof(bdTeamMember, m_isOnline) == 0x58);
static_assert(sizeof(bdTeamMember) == 0x60);
static_assert(sizeof(bdUserInfo) == 0x50);
static_assert(sizeof(bdTimeStamp) == 0x10);
static_assert(sizeof(bdTwitterAccount) == 0x90);

// A deserializer owns its input reference on both return paths.
inline bool FinishResultRead(ByteBuffer **input, bool success)
{
	if (*input && (*input)->reference.release())
		*input = nullptr;
	return success;
}


struct bdStatsInfoEx
{
	TaskResult base;
	unsigned m_leaderboardID;
	unsigned m_error;
	unsigned long long m_entityID;
	void *m_statsInfo;
};

struct bdTwitchUserInfo
{
	TaskResult base;
	char m_token[1025];
	char m_username[257];
};

struct bdYouTubeAuthorizationCode
{
	TaskResult base;
	char m_userCode[33];
	char m_verificationUrl[513];
};

struct bdYouTubeUserToken
{
	TaskResult base;
	char m_tokenType[129];
	char m_token[4097];
	char m_tokenSecret[1025];
	char m_keyIdentifier[513];
	unsigned m_tokenTTL;
	unsigned m_expiryTime;
};

static_assert(__builtin_offsetof(bdStatsInfoEx, m_statsInfo) == 0x18);
static_assert(__builtin_offsetof(bdTwitchUserInfo, m_username) == 0x409);
static_assert(__builtin_offsetof(bdYouTubeAuthorizationCode, m_verificationUrl) == 0x29);
static_assert(__builtin_offsetof(bdYouTubeUserToken, m_tokenTTL) == 0x168c);

struct bdDMLInfo
{
	TaskResult base;
	char m_countryCode[3];
	char m_country[65];
	char m_region[65];
	char m_city[129];
	float m_latitude;
	float m_longitude;
};
static_assert(sizeof(bdDMLInfo) == 0x118);

struct bdTag
{
	TaskResult base;
	unsigned long long m_priTag;
	unsigned long long m_secTag;
};
