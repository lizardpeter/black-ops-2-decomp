// Store task results that delegate part of a read to another result.
#ifdef T6_STORE
#include "demonware/bd_result_stats.h"
#include "demonware/bd_byte_buffer_store.h"
#include <string.h>

using namespace BdResults;

extern "C" void BdFree(void *);
extern "C" bdDMLInfo *BdConstructDMLInfo(bdDMLInfo *);
extern "C" void BdDestroyDMLInfo(TaskResult *);
extern "C" bool BdDMLInfoDeserialize(bdDMLInfo *, ByteBuffer **);
extern "C" TaskResult::Methods BdDMLHierarchicalInfoVtable;

struct bdDMLHierarchicalInfo
{
	bdDMLInfo base;
	unsigned m_tiers[5];  // Store has a fifth tier after the server's four.
};
static_assert(__builtin_offsetof(bdDMLHierarchicalInfo, m_tiers) == 0x118);

namespace
{
ByteBuffer *Retain(ByteBuffer *buffer)
{
	if (buffer)
		++buffer->reference.count;
	return buffer;
}
}

extern "C" bdDMLHierarchicalInfo *BdConstructDMLHierarchicalInfo(bdDMLHierarchicalInfo *result)
{
	BdConstructDMLInfo(&result->base);
	result->base.base.vtable = &BdDMLHierarchicalInfoVtable;
	memset(result->m_tiers, 0, sizeof(result->m_tiers));
	return result;
}

extern "C" void BdDestroyDMLHierarchicalInfo(TaskResult *result)
{
	result->vtable = &BdDMLHierarchicalInfoVtable;
	BdDestroyDMLInfo(result);
}

extern "C" TaskResult *BdDeleteDMLHierarchicalInfo(TaskResult *result, unsigned flags)
{
	BdDestroyDMLHierarchicalInfo(result);
	if ((flags & 1) && !(flags & 4))
		BdFree(result);
	return result;
}

extern "C" bool BdDMLHierarchicalInfoDeserialize(bdDMLHierarchicalInfo *result, ByteBuffer **input)
{
	ByteBuffer *copy = Retain(*input);
	bool ok = BdDMLInfoDeserialize(&result->base, &copy);
	for (unsigned &tier : result->m_tiers)
		ok = ok && BdByteBufferReadUInt32(*input, &tier);
	return FinishResultRead(input, ok);
}

#ifndef T6_STORE_SP
extern "C" TaskResult *BdConstructTaskResult(TaskResult *);
extern "C" TaskResult::Methods BdTagVtable;
extern "C" TaskResult::Methods BdVoteRankStatsInfoVtable;
extern "C" StatsInfo *BdConstructStatsInfo(StatsInfo *);
extern "C" void BdDestroyStatsInfo(TaskResult *);
extern "C" bool BdStatsInfoDeserialize(StatsInfo *, ByteBuffer **);
extern "C" void BdStatsInfoSerialize(const StatsInfo *, BdReferencable *);

extern "C" bdTag *BdConstructTag(bdTag *tag)
{
	BdConstructTaskResult(&tag->base);
	tag->base.vtable = &BdTagVtable;
	tag->m_priTag = 0;
	tag->m_secTag = 0;
	return tag;
}

extern "C" void BdTagSet(bdTag *tag, unsigned long long primary, unsigned long long secondary)
{
	tag->m_priTag = primary;
	tag->m_secTag = secondary;
}

extern "C" bool BdTagIsSerializable(const bdTag *tag)
{
	return tag->m_priTag != ~0ULL && tag->m_secTag != ~0ULL;
}

extern "C" void BdTagSerialize(const bdTag *tag, BdReferencable *buffer)
{
	BdByteBufferWriteUInt64(buffer, tag->m_priTag);
	BdByteBufferWriteUInt64(buffer, tag->m_secTag);
}

struct VoteRankStatsInfo
{
	StatsInfo base;
	unsigned long long m_fileOwnerID;
	char m_fileOwnerName[65];
	unsigned m_totalVotes;
	unsigned m_avgVoteValue;
};
static_assert(__builtin_offsetof(VoteRankStatsInfo, m_fileOwnerID) == 0x78);
static_assert(__builtin_offsetof(VoteRankStatsInfo, m_avgVoteValue) == 0xc8);

extern "C" VoteRankStatsInfo *BdConstructVoteRankStatsInfo(VoteRankStatsInfo *result)
{
	BdConstructStatsInfo(&result->base);
	result->base.base.vtable = &BdVoteRankStatsInfoVtable;
	result->m_fileOwnerID = 0;
	result->m_totalVotes = 0;
	result->m_avgVoteValue = 0;
	memset(result->m_fileOwnerName, 0, sizeof(result->m_fileOwnerName));
	return result;
}

extern "C" void BdDestroyVoteRankStatsInfo(TaskResult *result)
{
	result->vtable = &BdVoteRankStatsInfoVtable;
	BdDestroyStatsInfo(result);
}

extern "C" TaskResult *BdDeleteVoteRankStatsInfo(TaskResult *result, unsigned flags)
{
	BdDestroyVoteRankStatsInfo(result);
	if ((flags & 1) && !(flags & 4))
		BdFree(result);
	return result;
}

extern "C" bool BdVoteRankStatsInfoDeserialize(VoteRankStatsInfo *result, ByteBuffer **input)
{
	ByteBuffer *copy = Retain(*input);
	return FinishResultRead(input,
		BdStatsInfoDeserialize(&result->base, &copy) &&
		BdByteBufferReadUInt64(*input, &result->m_fileOwnerID) &&
		BdByteBufferReadString(*input, result->m_fileOwnerName, sizeof(result->m_fileOwnerName)) &&
		BdByteBufferReadUInt32(*input, &result->m_avgVoteValue) &&
		BdByteBufferReadUInt32(*input, &result->m_totalVotes));
}

extern "C" void BdVoteRankStatsInfoSerialize(const VoteRankStatsInfo *result, BdReferencable *buffer)
{
	BdStatsInfoSerialize(&result->base, buffer);
	BdByteBufferWriteUInt64(buffer, result->m_fileOwnerID);
	BdByteBufferWriteString(buffer, result->m_fileOwnerName, sizeof(result->m_fileOwnerName));
	BdByteBufferWriteUInt32(buffer, result->m_avgVoteValue);
	BdByteBufferWriteUInt32(buffer, result->m_totalVotes);
}

extern "C" bool BdStatsInfoExDeserialize(bdStatsInfoEx *result, ByteBuffer **input)
{
	bool ok = result->m_statsInfo &&
	          BdByteBufferReadUInt32(*input, &result->m_leaderboardID) &&
	          BdByteBufferReadUInt32(*input, &result->m_error);
	if (ok && result->m_error)
		ok = BdByteBufferReadUInt64(*input, &result->m_entityID);
	else if (ok)
	{
		auto *stats = static_cast<StatsInfo *>(result->m_statsInfo);
		auto *copy = reinterpret_cast<BdReferencable *>(Retain(*input));
		ok = stats->base.vtable->deserialize(&stats->base, &copy);
		if (ok)
		{
			stats = static_cast<StatsInfo *>(result->m_statsInfo);
			result->m_entityID = stats->m_entityID;
			stats->m_leaderboardID = result->m_leaderboardID;
		}
	}
	return FinishResultRead(input, ok);
}

struct LeagueSubdivisionInfo
{
	TaskResult base;
	unsigned long long m_subdivisionID;
	unsigned long long m_leagueID;
	unsigned long long m_seasonID;
	bool m_isDefault;
	unsigned m_createdTime;
	unsigned char m_metadata[4096];
	unsigned m_metadataLength;
};

static_assert(__builtin_offsetof(LeagueSubdivisionInfo, m_metadataLength) == 0x1028);

extern "C" bool BdLeagueSubdivisionInfoDeserialize(LeagueSubdivisionInfo *result, ByteBuffer **input)
{
	result->m_metadataLength = sizeof(result->m_metadata);
	return FinishResultRead(input,
		BdByteBufferReadUInt64(*input, &result->m_subdivisionID) &&
		BdByteBufferReadUInt64(*input, &result->m_leagueID) &&
		BdByteBufferReadUInt64(*input, &result->m_seasonID) &&
		BdByteBufferReadBool(*input, &result->m_isDefault) &&
		BdByteBufferReadUInt32(*input, &result->m_createdTime) &&
		BdByteBufferReadBlob(*input, result->m_metadata, &result->m_metadataLength));
}

struct LeagueTeamMemberInfo
{
	TaskResult base;
	unsigned long long m_teamID;
	unsigned m_numMembers;
	unsigned long long m_userIDs[16];
	char m_userNames[16][65];
};
static_assert(__builtin_offsetof(LeagueTeamMemberInfo, m_userNames) == 0x98);

// B1405. The second array header read is unchecked, even when the first count is zero.
extern "C" bool BdLeagueTeamMemberInfoDeserialize(LeagueTeamMemberInfo *result, ByteBuffer **input)
{
	unsigned ids = 0;
	bool ok = BdByteBufferReadUInt64(*input, &result->m_teamID) &&
	          BdByteBufferReadArrayStart(*input, 10, &ids) && ids < 16;
	for (unsigned i = 0; i < ids && ok; ++i)
		ok = BdByteBufferReadUInt64(*input, &result->m_userIDs[i]);
	BdByteBufferArrayEnd(&(*input)->reference);

	// The second array is opened even on failure. Only the count is checked.
	unsigned names = 0;
	BdByteBufferReadArrayStart(*input, 16, &names);
	ok = ok && names < 16 && names == ids;
	for (unsigned i = 0; i < names && ok; ++i)
		ok = BdByteBufferReadString(*input, result->m_userNames[i], sizeof(result->m_userNames[i]));
	BdByteBufferArrayEnd(&(*input)->reference);
	result->m_numMembers = ids;
	return FinishResultRead(input, ok);
}
#endif
#endif
