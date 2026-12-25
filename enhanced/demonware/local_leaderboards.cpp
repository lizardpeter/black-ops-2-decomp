// enhanced/demonware/local_leaderboards.cpp: the local Demonware service's leaderboards (service 4, bdStats) and
// votes on files (service 0x37, bdVoteRank).
//
// A leaderboard is a number; a row is one entity's (a player's user ID, or a file's ID for the boards that count its
// views and votes): a 64-bit rating, which ranks it, and int32 columns whose number is the board's own (10 for the
// game's leaderboards, LeaderboardRow<10>).
//
// - writeStats (1): rows back to back, each board ID, entity ID, how to merge it (bdWriteType, a ubyte), rating,
//   columns. The game writes up to 301 at the end of a match. The columns have no count of their own: they go on
//   while the next value is an int32, since a row starts with a uint32 and the task ends with zeros.
// - readStatsByEntityID (3): board ID, entity IDs. readStatsByRank (4): board ID, first rank, the most rows.
//   The rows found, each entity ID, rating, rank, name, seconds since it was written, columns; an entity with no row
//   is left out.
// - readStatsByLeaderboardIDsAndEntityIDs (0x0B): entity IDs, counted, then board IDs, counted. A result for each
//   pair: board ID, an error, then the row, or the entity ID when there is none (BD_NO_STATS). The game asks this way
//   for its files' votes, on boards the server makes from them: voteBoards plus a category. After the row's fields
//   come the file's owner and the owner's name, then uint32 columns: the average vote (0 to 1000), how many voted and
//   when (the client: likes = votes * average / 1000, 1407F94C0). The boards of views (viewBoards plus a category)
//   have no rows: the client doesn't report a view, and who else has looked is for a server with other players.
//
// Votes: submitRating (0x37/01) is file IDs with a ubyte, 10 for a like and 0 for a dislike, and
// submitCategorizedRating (02) has a category after each. getVoteHistory (03): a category (0: all), an offset, the
// most; each vote's file ID, value and file category.
//
// Both are kept with the fileshare's files, as `leaderboards` and `votes`. The players here are the local one, so it
// is first on every board it has a row on, and a file's votes are its own. An online server (P0181) gets a copy of the
// first after every write, and answers the reads of the game's own boards with everyone's rows.
//
// The rows of a weekly, monthly or daily board go when its period is over (PeriodOver); the server does the same.
#if defined(T6_STORE) || defined(T6_HOST_TEST)
#include "enhanced/leaderboards.h"
#include "enhanced/local_service_core.h"

namespace LocalService
{
namespace core
{
namespace
{
constexpr u8 typeUByte = 3, typeInt32 = 7, typeInt64 = 9;
constexpr unsigned BD_NO_STATS = 1;  // any error will do: the client only tells it from 0
constexpr unsigned maxColumns = 16, maxRows = 800, maxEntities = 128, maxBoards = 64;
constexpr unsigned voteBoards = 4000000000u, viewBoards = 4000100000u;
constexpr unsigned maxVotes = 575;  // the client's history (LIVE_VOTE_HISTORY_MAX)
constexpr char fileName[] = "leaderboards", votesName[] = "votes";

struct Row
{
	unsigned board, columnCount, written;  // written: Unix time
	unsigned pad;
	u64 entity;
	long long rating;
	int columns[maxColumns];
};

constexpr unsigned fileVersion = 1;
struct File
{
	char magic[4];  // T6LB
	unsigned version, count, pad;
	Row rows[maxRows];
};
static_assert(sizeof(Row) == 96);

struct Vote
{
	u64 file;
	unsigned category, cast;  // cast: Unix time
	unsigned value, pad;
};
struct Votes
{
	char magic[4];  // T6VO
	unsigned version, count, pad;
	Vote votes[maxVotes];
};

// under Lock()
File s_file;
Votes s_votes;
bool s_loaded;

constexpr unsigned headSize = 16;
static_assert(headSize == sizeof(File) - sizeof(File::rows) && headSize == sizeof(Votes) - sizeof(Votes::votes));

// Reads a kept file, or starts an empty one when there is none or it is broken
template <class T> void Read(const char *name, const char *magic, T &file, unsigned most, unsigned elementSize)
{
	const int size = ReadFileshareFile(name, reinterpret_cast<u8 *>(&file), sizeof(file));
	if (size >= int(headSize) && !memcmp(file.magic, magic, 4) && file.version == fileVersion && file.count <= most &&
	    size == int(headSize + file.count * elementSize))
		return;
	memset(&file, 0, sizeof(file));
	memcpy(file.magic, magic, 4);
	file.version = fileVersion;
}

void Load()
{
	if (s_loaded)
		return;
	s_loaded = true;
	Read(fileName, "T6LB", s_file, maxRows, sizeof(Row));
	Read(votesName, "T6VO", s_votes, maxVotes, sizeof(Vote));
	for (unsigned i = 0; i < s_file.count; ++i)
		if (s_file.rows[i].columnCount > maxColumns)
			s_file.rows[i].columnCount = maxColumns;
}

// Drops the rows whose week, month or day is over. After Load()
void DropOld()
{
	const u64 now = UnixTime();
	unsigned kept = 0;
	for (unsigned i = 0; i < s_file.count; ++i)
		if (!Leaderboards::PeriodOver(s_file.rows[i].board, s_file.rows[i].written, now))
			s_file.rows[kept++] = s_file.rows[i];
	s_file.count = kept;
}

Row *Find(unsigned board, u64 entity)
{
	for (unsigned i = 0; i < s_file.count; ++i)
		if (s_file.rows[i].board == board && s_file.rows[i].entity == entity)
			return &s_file.rows[i];
	return nullptr;
}

unsigned Rank(const Row &row)
{
	unsigned rank = 1;
	for (unsigned i = 0; i < s_file.count; ++i)
	{
		const Row &other = s_file.rows[i];
		if (other.board == row.board && (other.rating > row.rating || (other.rating == row.rating && &other < &row)))
			++rank;
	}
	return rank;
}

template <class T> T Merge(u8 operation, T old, T value)
{
	switch (operation & 3)  // STAT_WRITE_REPLACE, ADD, MAX, MIN
	{
	case 1: return T(static_cast<unsigned long long>(old) + static_cast<unsigned long long>(value));
	case 2: return old > value ? old : value;
	case 3: return old < value ? old : value;
	default: return value;
	}
}

bool ReadRow(In &in, Row &row, u8 &operation)
{
	row = {};
	row.board = in.UInt32();
	row.entity = in.UInt64();
	const u8 *b = in.Type(typeUByte) ? in.Take(1) : nullptr;
	operation = b ? *b : 0;
	b = in.Type(typeInt64) ? in.Take(8) : nullptr;
	row.rating = b ? (long long)U64(b) : 0;
	while (in.ok && in.n && *in.p == typeInt32)
	{
		in.Type(typeInt32);
		b = in.Take(4);
		if (!b || row.columnCount == maxColumns)
			return false;
		row.columns[row.columnCount++] = int(U32(b));
	}
	return in.ok && operation < 8;
}

unsigned Write(In in)
{
	// every row is read before any is kept, so a broken write changes nothing
	Row row;
	u8 operation;
	unsigned count = 0;
	for (In check = in; check.n && *check.p == typeUInt32; ++count)
		if (!ReadRow(check, row, operation))
			return BD_HANDLE_TASK_FAILED;
	if (!count)
		return BD_HANDLE_TASK_FAILED;
	Load();
	unsigned status = BD_NO_ERROR;
	while (count--)
	{
		ReadRow(in, row, operation);
		row.written = unsigned(UnixTime());
		Row *old = Find(row.board, row.entity);
		if (!old)
		{
			if (s_file.count == maxRows)
				status = BD_SERVICE_NOT_AVAILABLE;
			else
				s_file.rows[s_file.count++] = row;
			continue;
		}
		if (operation >= 4 && row.rating <= old->rating)  // ..._WHEN_RATING_INCREASE
			continue;
		row.rating = Merge(operation, old->rating, row.rating);
		for (unsigned i = 0; i < row.columnCount && i < old->columnCount; ++i)
			row.columns[i] = Merge(operation, old->columns[i], row.columns[i]);
		*old = row;
	}
	const unsigned size = unsigned(headSize + s_file.count * sizeof(Row));
	return WriteFileshareFile(fileName, reinterpret_cast<const u8 *>(&s_file), size) ? status : BD_SERVICE_NOT_AVAILABLE;
}

void PutInfo(Out &out, u64 entity, long long rating, unsigned rank, unsigned written)
{
	char name[accountNameSize] = "";
	if (IsLocalUser(entity))
		AccountName(name);
	const u64 now = UnixTime();
	PutUInt64(out, entity);
	out.Byte(typeInt64);
	out.U64(u64(rating));
	PutUInt64(out, rank);
	PutString(out, name);
	PutUInt32(out, now > written ? unsigned(now - written) : 0);
}

void PutRow(Out &out, const Row &row)
{
	PutInfo(out, row.entity, row.rating, Rank(row), row.written);
	for (unsigned i = 0; i < row.columnCount; ++i)
	{
		out.Byte(typeInt32);
		out.U32(unsigned(row.columns[i]));
	}
}

void ReadByEntity(In in, Reply &r)
{
	const unsigned board = in.UInt32();
	for (unsigned i = 0; i < maxEntities && in.ok && in.n >= 9 && *in.p == typeUInt64; ++i)
		if (const Row *row = Find(board, in.UInt64()))
		{
			PutRow(r.results, *row);
			++r.count;
		}
	if (!in.ok)
		r.status = BD_HANDLE_TASK_FAILED;
}

void ReadByRank(In in, Reply &r)
{
	const unsigned board = in.UInt32();
	const u64 first = in.UInt64();
	const unsigned most = in.UInt32();
	if (!in.ok)
	{
		r.status = BD_HANDLE_TASK_FAILED;
		return;
	}
	for (u64 rank = first ? first : 1; r.count < most; ++rank)
	{
		const Row *found = nullptr;
		for (unsigned i = 0; i < s_file.count && !found; ++i)
			if (s_file.rows[i].board == board && Rank(s_file.rows[i]) == rank)
				found = &s_file.rows[i];
		if (!found)
			break;
		PutRow(r.results, *found);
		++r.count;
	}
}

Vote *FindVote(u64 file)
{
	for (unsigned i = 0; i < s_votes.count; ++i)
		if (s_votes.votes[i].file == file)
			return &s_votes.votes[i];
	return nullptr;
}

bool SaveVotes()
{
	return WriteFileshareFile(votesName, reinterpret_cast<const u8 *>(&s_votes),
	                          unsigned(headSize + s_votes.count * sizeof(Vote)));
}

void PutVotes(Out &out, const Vote &vote)
{
	const unsigned average = vote.value * 100;
	char owner[accountNameSize];
	AccountName(owner);
	PutInfo(out, vote.file, average, 1, vote.cast);
	PutUInt64(out, AccountUserId());
	PutString(out, owner);
	PutUInt32(out, average);
	PutUInt32(out, 1);
	PutUInt32(out, vote.cast);
}

unsigned SubmitVotes(In in, bool categorized)
{
	unsigned count = 0;
	while (in.n && *in.p == typeUInt64)
	{
		const u64 file = in.UInt64();
		const u8 *value = in.Type(typeUByte) ? in.Take(1) : nullptr;
		unsigned category = categorized ? in.UInt16() : 0;
		if (!in.ok || !value || *value > 10)
			return BD_HANDLE_TASK_FAILED;
		if (!categorized)
			category = FileCategory(file);
		Vote *vote = FindVote(file);
		if (!vote && s_votes.count == maxVotes)  // the oldest makes room
		{
			memmove(s_votes.votes, s_votes.votes + 1, (maxVotes - 1) * sizeof(Vote));
			--s_votes.count;
		}
		if (!vote)
			vote = &s_votes.votes[s_votes.count++];
		*vote = {file, category, unsigned(UnixTime()), *value, 0};
		++count;
	}
	if (!count)
		return BD_HANDLE_TASK_FAILED;
	return SaveVotes() ? BD_NO_ERROR : BD_SERVICE_NOT_AVAILABLE;
}

void VoteHistory(In in, Reply &r)
{
	const unsigned category = in.UInt16();
	unsigned offset = in.UInt32();
	const unsigned most = in.UInt32();
	if (!in.ok)
		r.status = BD_HANDLE_TASK_FAILED;
	for (unsigned i = 0; in.ok && i < s_votes.count && r.count < most; ++i)
	{
		const Vote &vote = s_votes.votes[i];
		if (category && vote.category != category)
			continue;
		if (offset)
		{
			--offset;
			continue;
		}
		PutUInt64(r.results, vote.file);
		r.results.Byte(typeUByte);
		r.results.Byte(u8(vote.value));
		PutUInt16(r.results, vote.category);
		++r.count;
	}
}

void ReadPairs(In in, Reply &r)
{
	u64 entities[maxEntities];
	const unsigned entityCount = in.UInt32();
	if (entityCount > maxEntities)
		in.ok = false;
	for (unsigned i = 0; in.ok && i < entityCount; ++i)
		entities[i] = in.UInt64();
	const unsigned boardCount = in.UInt32();
	if (boardCount > maxBoards)
		in.ok = false;
	for (unsigned i = 0; in.ok && i < boardCount; ++i)
	{
		const unsigned board = in.UInt32();
		for (unsigned k = 0; in.ok && k < entityCount; ++k)
		{
			const Row *row = Find(board, entities[k]);
			const Vote *vote = board >= voteBoards && board < viewBoards ? FindVote(entities[k]) : nullptr;
			PutUInt32(r.results, board);
			PutUInt32(r.results, row || vote ? 0 : BD_NO_STATS);
			if (vote)
				PutVotes(r.results, *vote);
			else if (row)
				PutRow(r.results, *row);
			else
				PutUInt64(r.results, entities[k]);
			++r.count;
		}
	}
	if (!in.ok)
		r.status = BD_HANDLE_TASK_FAILED;
}
}  // namespace

// Whether these are the game's leaderboards, which the online server ranks for all players, and not votes on files
bool GameBoards(In in)
{
	for (unsigned i = in.UInt32(); i && in.ok; --i)
		in.UInt64();
	for (unsigned i = in.UInt32(); i && in.ok; --i)
		if (in.UInt32() >= voteBoards)
			return false;
	return in.ok;
}

void ReloadLeaderboards() { s_loaded = false; }

void StatsTask(u8 task, const u8 *p, unsigned n, Reply &r)
{
	if (task == 3 || task == 4 || (task == 0x0b && GameBoards({p, n})))
	{
		OnlineFileFlush(fileshareFiles, fileName);
		if (AccountTask(4, task, p, n, r) && r.status == BD_NO_ERROR)
			return;
		r.status = BD_NO_ERROR, r.count = 0, r.results.size = 0;
	}
	const In in{p, n};
	Lock();
	Load();
	DropOld();
	switch (task)
	{
	case 1: r.status = Write(in); break;
	case 3: ReadByEntity(in, r); break;
	case 4: ReadByRank(in, r); break;
	case 0x0b: ReadPairs(in, r); break;
	default: r.status = BD_SERVICE_NOT_AVAILABLE;
	}
	Unlock();
	if (task == 1 && !r.status)
		OnlineFileChanged(fileshareFiles, fileName, 0);
	if (r.status)
		r.count = 0;
}

void ForgetVote(u64 file)
{
	Load();
	Vote *vote = FindVote(file);
	if (!vote)
		return;
	memmove(vote, vote + 1, size_t(s_votes.votes + s_votes.count - (vote + 1)) * sizeof(Vote));
	--s_votes.count;
	SaveVotes();
}

void VoteTask(u8 task, const u8 *p, unsigned n, Reply &r)
{
	const In in{p, n};
	Lock();
	Load();
	switch (task)
	{
	case 1:
	case 2: r.status = SubmitVotes(in, task == 2); break;
	case 3: VoteHistory(in, r); break;
	default: r.status = BD_SERVICE_NOT_AVAILABLE;
	}
	Unlock();
	if (r.status)
		r.count = 0;
}
}  // namespace core
}  // namespace LocalService

namespace Leaderboards
{
namespace core = LocalService::core;

namespace
{
u64 DayMonth(u64 day)  // months since the year 0, from days since 1970 (the civil calendar)
{
	const u64 z = day + 719468, era = z / 146097, doe = z - era * 146097;
	const u64 yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
	const u64 mp = (5 * doy + 2) / 153, month = mp < 10 ? mp + 3 : mp - 9;
	return (yoe + era * 400 + (month <= 2)) * 12 + month;
}
}  // namespace

bool PeriodOver(unsigned board, u64 written, u64 now)
{
	if (board < firstBoard || board >= firstBoard + trackCount * trackStep)
		return false;
	const u64 then = written / 86400, today = now / 86400;
	switch ((board - firstBoard) / trackStep)
	{
	case 1:
	case 4: return (then + 3) / 7 != (today + 3) / 7;  // 1970 began on a Thursday
	case 2:
	case 5: return DayMonth(then) != DayMonth(today);
	case 6:
	case 7: return then != today;
	default: return false;
	}
}

bool OwnRow(unsigned board, Row &row)
{
	row = {};
	const u64 user = LocalService::AccountUserId();
	LocalService::Lock();
	core::Load();
	core::DropOld();
	const core::Row *kept = user ? core::Find(board, user) : nullptr;
	if (kept)
	{
		row.entity = kept->entity, row.rating = kept->rating, row.rank = 1;
		for (unsigned i = 0; i < kept->columnCount && i < unsigned(columnCount); ++i)
			row.columns[i] = kept->columns[i];
	}
	LocalService::Unlock();
	return kept;
}

bool KeepRows(const unsigned *boards, const Row *rows, int count)
{
	const u64 user = LocalService::AccountUserId();
	constexpr unsigned rowSize = 5 + 9 + 2 + 9 + columnCount * 5;
	if (!user || count <= 0)
		return false;
	u8 *data = static_cast<u8 *>(LocalService::Allocate(unsigned(count) * rowSize));
	if (!data)
		return false;
	core::Out out{data, 0, unsigned(count) * rowSize};
	for (int i = 0; i < count; ++i)
	{
		core::PutUInt32(out, boards[i]);
		core::PutUInt64(out, user);
		out.Byte(core::typeUByte), out.Byte(0);  // they are merged already
		out.Byte(core::typeInt64), out.U64(u64(rows[i].rating));
		for (int column : rows[i].columns)
			out.Byte(core::typeInt32), out.U32(unsigned(column));
	}
	core::Reply reply{};
	if (out.ok)
		core::StatsTask(1, data, out.size, reply);
	LocalService::Free(data);
	return out.ok && !reply.status;
}

int ReadBoard(unsigned board, Row *rows, int most)
{
	constexpr unsigned page = 100, capacity = 64 * 1024;
	u8 *data = static_cast<u8 *>(LocalService::Allocate(capacity));
	if (!data)
		return -1;
	int count = 0;
	bool ok = true;
	for (unsigned got = page; ok && got == page && count < most;)
	{
		u8 ask[32];
		core::Out out{ask, 0, sizeof(ask)};
		core::PutUInt32(out, board);
		core::PutUInt64(out, u64(count) + 1);
		core::PutUInt32(out, page);
		core::Reply reply{};
		reply.results = core::Out{data, 0, capacity};
		core::StatsTask(4, ask, out.size, reply);
		ok = !reply.status && reply.results.ok;
		got = reply.count;
		core::In in{data, reply.results.size};
		for (unsigned i = 0; ok && i < got && count < most; ++i)
		{
			Row &row = rows[count++] = {};
			row.entity = in.UInt64();
			const u8 *b = in.Type(core::typeInt64) ? in.Take(8) : nullptr;
			row.rating = b ? (long long)core::U64(b) : 0;
			row.rank = in.UInt64();
			in.String(row.name, sizeof(row.name));
			in.UInt32();
			for (int column = 0; in.ok && in.n && *in.p == core::typeInt32; ++column)
			{
				in.Type(core::typeInt32);
				b = in.Take(4);
				if (b && column < columnCount)
					row.columns[column] = int(core::U32(b));
			}
			ok = in.ok;
		}
	}
	LocalService::Free(data);
	return ok ? count : -1;
}
}  // namespace Leaderboards
#endif
