// enhanced/demonware/local_profiles.cpp: the local Demonware service's public profiles (service 8, bdProfiles) and
// counters (service 0x17, bdCounter).
//
// - A public profile is what a player shows the others: rank, prestige, kills, wins, best league, the emblem and the
//   Combat Record's background and screenshots (PCache_*). The client's PublicProfileInfo is an int32 (2) and a
//   1024-byte buffer laid out by a DDL, kept here as it came. setPublicInfo (3) is the local player's own.
//   getPublicInfos (1): user IDs; for each player with a profile, the user ID and the profile. With none the error has
//   to be BD_NO_PROFILE_INFO_EXISTS: only then does the client start the player's profile and upload it
//   (PCache_GetPublicProfileFailed); after any other it asks again every minute and never has one.
// - Counters are totals over all players: incrementCounters (1) is counter IDs with an int64 to add, getCounterTotals
//   (2) IDs, answered with every ID and its total, 0 for one nobody has counted. The game asks for all of its counters.
//
// Both are kept with the fileshare's files, as `publicprofile` and `counters`. The players here are the local one.
// An online server (P0181) gets a copy of the profile and has the other players'.
#if defined(T6_STORE) || defined(T6_HOST_TEST)
#include "enhanced/local_service_core.h"

namespace LocalService
{
namespace core
{
namespace
{
constexpr u8 typeInt32 = 7, typeInt64 = 9;
constexpr unsigned BD_NO_PROFILE_INFO_EXISTS = 800;
constexpr unsigned profileSize = 1024, maxCounters = 1024;
constexpr char profileName[] = "publicprofile", countersName[] = "counters";

struct Profile
{
	char magic[4];  // T6PP
	unsigned version;  // the client's int32
	u8 data[profileSize];
};
struct Counter
{
	unsigned id, pad;
	u64 total;
};
struct Counters
{
	char magic[4];  // T6CT
	unsigned count;
	Counter counters[maxCounters];
};

// under Lock()
Profile s_profile;
Counters s_counters;
bool s_loaded;

void Load()
{
	if (s_loaded)
		return;
	s_loaded = true;
	if (ReadFileshareFile(profileName, reinterpret_cast<u8 *>(&s_profile), sizeof(s_profile)) != sizeof(s_profile) ||
	    memcmp(s_profile.magic, "T6PP", 4))
		memset(&s_profile, 0, sizeof(s_profile));
	const int size = ReadFileshareFile(countersName, reinterpret_cast<u8 *>(&s_counters), sizeof(s_counters));
	if (size < 8 || memcmp(s_counters.magic, "T6CT", 4) || s_counters.count > maxCounters ||
	    size != int(8 + s_counters.count * sizeof(Counter)))
		memset(&s_counters, 0, sizeof(s_counters));
}

unsigned SetProfile(In in)
{
	const u8 *version = in.Type(typeInt32) ? in.Take(4) : nullptr, *data;
	unsigned size;
	if (!version || !in.Blob(data, size) || size != profileSize)
		return BD_HANDLE_TASK_FAILED;
	Profile profile;
	memcpy(profile.magic, "T6PP", 4);
	profile.version = U32(version);
	memcpy(profile.data, data, size);
	if (!WriteFileshareFile(profileName, reinterpret_cast<const u8 *>(&profile), sizeof(profile)))
		return BD_HANDLE_TASK_FAILED;
	s_profile = profile;
	return BD_NO_ERROR;
}

unsigned GetProfiles(In in, Reply &r)
{
	bool asked = false;
	while (in.n && *in.p == typeUInt64)
	{
		const u64 user = in.UInt64();
		if (!in.ok)
			return BD_HANDLE_TASK_FAILED;
		asked = true;
		if (!IsLocalUser(user) || !s_profile.magic[0] || r.count)
			continue;
		PutUInt64(r.results, user);
		r.results.Byte(typeInt32);
		r.results.U32(s_profile.version);
		PutBlob(r.results, s_profile.data, profileSize);
		++r.count;
	}
	return !asked ? BD_HANDLE_TASK_FAILED : r.count ? BD_NO_ERROR : BD_NO_PROFILE_INFO_EXISTS;
}

Counter *FindCounter(unsigned id)
{
	for (unsigned i = 0; i < s_counters.count; ++i)
		if (s_counters.counters[i].id == id)
			return &s_counters.counters[i];
	return nullptr;
}

unsigned Increment(In in)
{
	// all of it is read before any is kept, so a broken one changes nothing
	unsigned count = 0;
	for (In check = in; check.n && *check.p == typeUInt32; ++count)
	{
		check.UInt32();
		if (!check.Type(typeInt64) || !check.Take(8))
			return BD_HANDLE_TASK_FAILED;
	}
	if (!count)
		return BD_HANDLE_TASK_FAILED;
	while (count--)
	{
		const unsigned id = in.UInt32();
		in.Type(typeInt64);
		const u64 add = U64(in.Take(8));
		Counter *counter = FindCounter(id);
		if (!counter)
		{
			if (s_counters.count == maxCounters)
				continue;
			counter = &s_counters.counters[s_counters.count++];
			*counter = {id, 0, 0};
		}
		counter->total += add;
	}
	memcpy(s_counters.magic, "T6CT", 4);
	return WriteFileshareFile(countersName, reinterpret_cast<const u8 *>(&s_counters),
	                          8 + s_counters.count * unsigned(sizeof(Counter)))
	           ? BD_NO_ERROR
	           : BD_HANDLE_TASK_FAILED;
}

unsigned Totals(In in, Reply &r)
{
	while (in.n && *in.p == typeUInt32)
	{
		const unsigned id = in.UInt32();
		if (!in.ok)
			return BD_HANDLE_TASK_FAILED;
		const Counter *counter = FindCounter(id);
		PutUInt32(r.results, id);
		r.results.Byte(typeInt64);
		r.results.U64(counter ? counter->total : 0);
		++r.count;
	}
	return r.count ? BD_NO_ERROR : BD_HANDLE_TASK_FAILED;
}
}  // namespace

// Whether only the player's own profile is asked for. That is never the server's to answer: with "none", the client
// would start a new one.
bool OnlyOwn(In in)
{
	while (in.ok && in.n && *in.p == typeUInt64)
		if (!IsLocalUser(in.UInt64()))
			return false;
	return true;
}

void ReloadProfile() { s_loaded = false; }

void ProfileTask(u8 task, const u8 *p, unsigned n, Reply &r)
{
	const In in{p, n};
	if (task == 1 && !OnlyOwn(in))
	{
		if (AccountTask(8, task, p, n, r) && r.status == BD_NO_ERROR)
			return;
		r.status = BD_NO_ERROR, r.count = 0, r.results.size = 0;
	}
	Lock();
	Load();
	switch (task)
	{
	case 1: r.status = GetProfiles(in, r); break;
	case 3: r.status = SetProfile(in); break;
	default: r.status = BD_SERVICE_NOT_AVAILABLE;
	}
	Unlock();
	if (task == 3 && !r.status)
		OnlineFileChanged(fileshareFiles, profileName, 0);
	if (r.status)
		r.count = 0;
}

void CounterTask(u8 task, const u8 *p, unsigned n, Reply &r)
{
	const In in{p, n};
	Lock();
	Load();
	switch (task)
	{
	case 1: r.status = Increment(in); break;
	case 2: r.status = Totals(in, r); break;
	default: r.status = BD_SERVICE_NOT_AVAILABLE;
	}
	if (r.status == BD_HANDLE_TASK_FAILED)
		s_loaded = false;  // back to what is on disk
	Unlock();
	if (r.status)
		r.count = 0;
}
}  // namespace core
}  // namespace LocalService
#endif
