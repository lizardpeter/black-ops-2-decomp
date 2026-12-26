// Demonware task results for ratings, leaderboards and league membership.
#ifdef T6_STORE
#include "demonware/bd_result_store.h"
#include "demonware/bd_byte_buffer_store.h"
#include "demonware/bd_result_stats.h"

using namespace BdResults;

namespace
{

bool FinishLogged(ByteBuffer **input, bool ok, const char *category, const char *path, const char *method, int line)
{
	if (!ok)
		BdPlatformLog(2, "err/", category, path, method, line, "Deserialization failed");
	return FinishResultRead(input, ok);
}
}

#define BD_LOBBY "d:\\workspace\\outrun\\t6\\pc\\dev\\code\\DemonWareGDK\\bdLobby\\"

extern "C" bool BdPerformanceValueDeserialize(PerformanceValue *result, ByteBuffer **input)
{
	unsigned long long id = 0;
	long long performance = 0;
	bool ok = BdByteBufferReadUInt64(*input, &id);
	result->m_entityID = id;
	ok = ok && BdByteBufferReadInt64(*input, &performance);
	result->m_performanceValue = performance;
	return FinishLogged(input, ok, "err", BD_LOBBY "bdMatchMaking\\bdPerformanceValue.cpp",
	                    "bdPerformanceValue::deserialize", 42);
}

extern "C" void BdPerformanceValueSerialize(const PerformanceValue *result, BdReferencable *buffer)
{
	BdByteBufferWriteUInt64(buffer, result->m_entityID);
	BdByteBufferWriteInt64(buffer, result->m_performanceValue);
}

extern "C" bool BdStatsInfoDeserialize(StatsInfo *result, ByteBuffer **input)
{
	const bool ok = BdByteBufferReadUInt64(*input, &result->m_entityID)
	             && BdByteBufferReadInt64(*input, &result->m_rating)
	             && BdByteBufferReadUInt64(*input, &result->m_rank)
	             && BdByteBufferReadString(*input, result->m_entityName, 64)
	             && BdByteBufferReadUInt32(*input, &result->m_secondsSinceUpdate);
	return FinishLogged(input, ok, "statsInfo", BD_LOBBY "bdStats\\bdStatsInfo.cpp", "bdStatsInfo::deserialize", 50);
}

extern "C" void BdStatsInfoSerialize(const StatsInfo *result, BdReferencable *buffer)
{
	BdByteBufferWriteUInt32(buffer, result->m_leaderboardID);
	BdByteBufferWriteUInt64(buffer, result->m_entityID);
	BdByteBufferWriteUByte8(buffer, result->m_writeType);
	BdByteBufferWriteInt64(buffer, result->m_rating);
}

extern "C" bool BdFileInfoDeserialize(bdFileInfo *result, ByteBuffer **input)
{
	bool visible = false;
	const bool header = BdByteBufferReadUInt32(*input, &result->m_fileSize)
	                 && BdByteBufferReadUInt64(*input, &result->m_fileID)
	                 && BdByteBufferReadUInt32(*input, &result->m_createTime)
	                 && BdByteBufferReadUInt32(*input, &result->m_modifedTime)
	                 && BdByteBufferReadBool(*input, &visible);
	result->m_visibility = visible;
	return FinishResultRead(input, header && BdByteBufferReadUInt64(*input, &result->m_ownerID)
	                       && BdByteBufferReadString(*input, result->m_fileName, sizeof(result->m_fileName)));
}

#ifndef T6_STORE_SP
extern "C" bool BdRatingInfoDeserialize(RatingInfo *, ByteBuffer **input)
{
	// B1401: this base method consumes the reference without reading any fields.
	return FinishResultRead(input, true);
}

extern "C" void BdRatingInfoSerialize(const RatingInfo *result, BdReferencable *buffer)
{
	BdByteBufferWriteUInt64(buffer, result->m_entityID);
	BdByteBufferWriteUByte8(buffer, result->m_rating);
}

extern "C" bool BdCategorizedRatingInfoDeserialize(CategorizedRatingInfo *result, ByteBuffer **input)
{
	const bool ok = BdByteBufferReadUInt64(*input, &result->base.m_entityID)
	             && BdByteBufferReadUByte8(*input, &result->base.m_rating)
	             && BdByteBufferReadUInt16(*input, &result->m_category);
	return FinishLogged(input, ok, "rating info", BD_LOBBY "bdVoteRank\\bdRatingInfo.cpp",
	                    "bdCategorizedRatingInfo::deserialize", 85);
}

extern "C" void BdCategorizedRatingInfoSerialize(const CategorizedRatingInfo *result, BdReferencable *buffer)
{
	BdRatingInfoSerialize(&result->base, buffer);
	BdByteBufferWriteUInt16(buffer, result->m_category);
}

extern "C" bool BdProfileInfoDeserialize(ProfileInfo *result, ByteBuffer **input)
{
	return FinishLogged(input, BdByteBufferReadUInt64(*input, &result->m_entityID), "profilesInfo",
	                    BD_LOBBY "bdProfiles\\bdProfileInfo.cpp", "bdProfileInfo::deserialize", 32);
}

extern "C" bool BdTeamInfoDeserialize(TeamInfo *result, ByteBuffer **input)
{
	const bool ok = BdByteBufferReadUInt64(*input, &result->m_teamID)
	             && BdByteBufferReadString(*input, result->m_teamName, sizeof(result->m_teamName))
	             && BdByteBufferReadUInt64(*input, &result->m_ownerUserID)
	             && BdByteBufferReadUByte8(*input, &result->m_memberStatus);
	return FinishLogged(input, ok, "teamInfo", BD_LOBBY "bdTeams\\bdTeamInfo.cpp", "bdTeamInfo::deserialize", 33);
}

extern "C" bool BdUCDAccountStatusDeserialize(UCDAccountStatus *result, ByteBuffer **input)
{
	const bool ok = BdByteBufferReadBool(*input, &result->m_hasUCDAccount)
	             && BdByteBufferReadBool(*input, &result->m_marketingOptIn)
	             && BdByteBufferReadBool(*input, &result->m_emailVerified)
	             && BdByteBufferReadBool(*input, &result->m_isEliteMember)
	             && BdByteBufferReadBool(*input, &result->m_isEliteFounder)
	             && BdByteBufferReadInt32(*input, &result->m_isElitePaid);
	return FinishLogged(input, ok, "bdUCDAccountStatus", BD_LOBBY "bdUCD\\bdUCDAccountStatus.cpp",
	                    "bdUCDAccountStatus::deserialize", 39);
}

extern "C" bool BdSubscriptionInfoDeserialize(SubscriptionInfo *result, ByteBuffer **input)
{
	return FinishResultRead(input, BdByteBufferReadUInt64(*input, &result->m_userID)
	                       && BdByteBufferReadUInt32(*input, &result->m_subscriptionType)
	                       && BdByteBufferReadUInt32(*input, &result->m_subscriptionLevel)
	                       && BdByteBufferReadInt32(*input, &result->m_daysToExpiry)
	                       && BdByteBufferReadBool(*input, &result->m_canExpire));
}

extern "C" bool BdLeagueUserTeamResultDeserialize(LeagueUserTeamResult *result, ByteBuffer **input)
{
	result->m_iconLength = sizeof(result->m_icon);
	return FinishResultRead(input, BdByteBufferReadUInt64(*input, &result->m_teamID)
	                       && BdByteBufferReadString(*input, result->m_name, sizeof(result->m_name))
	                       && BdByteBufferReadBlob(*input, result->m_icon, &result->m_iconLength)
	                       && BdByteBufferReadUInt32(*input, &result->m_lastLoginTimestamp));
}

extern "C" bool BdLeagueTeamInfoDeserialize(LeagueTeamInfo *result, ByteBuffer **input)
{
	result->m_iconLength = sizeof(result->m_icon);
	return FinishResultRead(input, BdByteBufferReadUInt64(*input, &result->m_teamID)
	                       && BdByteBufferReadString(*input, result->m_name, sizeof(result->m_name))
	                       && BdByteBufferReadBlob(*input, result->m_icon, &result->m_iconLength)
	                       && BdByteBufferReadUInt32(*input, &result->m_createdTime));
}

extern "C" bool BdLeagueSubdivisionResultDeserialize(bdLeagueSubdivisionResult *result, ByteBuffer **input)
{
	result->m_metadataLength = sizeof(result->m_metadata);
	return FinishResultRead(input, BdByteBufferReadUInt64(*input, &result->m_teamID)
	                       && BdByteBufferReadUInt64(*input, &result->m_leagueID)
	                       && BdByteBufferReadUInt64(*input, &result->m_subdivisionID)
	                       && BdByteBufferReadBlob(*input, result->m_metadata, &result->m_metadataLength));
}

extern "C" bool BdLeagueStatsInfoDeserialize(bdLeagueStatsInfo *result, ByteBuffer **input)
{
	bool ok = BdByteBufferReadUInt64(*input, &result->m_teamID)
	       && BdByteBufferReadUInt64(*input, &result->m_subdivisionID)
	       && BdByteBufferReadString(*input, result->m_name, sizeof(result->m_name))
	       && BdByteBufferReadUInt32(*input, &result->m_secondsSinceUpdate)
	       && BdByteBufferReadUInt32(*input, &result->m_rank)
	       && BdByteBufferReadInt64(*input, &result->m_rating);
	for (int &value : result->m_integers)
		ok = ok && BdByteBufferReadInt32(*input, &value);
	for (float &value : result->m_floats)
		ok = ok && BdByteBufferReadFloat32(*input, &value);
	return FinishResultRead(input, ok);
}

extern "C" bool BdLeagueStatsInfoSerialize(const bdLeagueStatsInfo *result, BdReferencable *buffer)
{
	bool ok = BdByteBufferWriteUInt64(buffer, result->m_teamID)
	       && BdByteBufferWriteUInt64(buffer, result->m_subdivisionID)
	       && BdByteBufferWriteUByte8(buffer, result->m_writeType)
	       && BdByteBufferWriteUInt64(buffer, result->m_rating);
	for (int value : result->m_integers)
		ok = ok && BdByteBufferWriteInt32(buffer, value);
	for (float value : result->m_floats)
		ok = ok && BdByteBufferWriteFloat32(buffer, value);
	return ok;
}
#endif
#undef BD_LOBBY
#endif
