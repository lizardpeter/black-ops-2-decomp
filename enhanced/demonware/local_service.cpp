// enhanced/demonware/local_service.cpp: the local Demonware service's protocol (include/enhanced/local_service.h).
//
// What the Store client sees, and what tests/demonware checks (parity_vectors.json, the replies recorded from this
// core to the traffic in tests/demonware/vectors.py: the protocol's contract for any other implementation):
//
// - Auth: a sign-in gets the Store auth reply {"auth_task":45,"code":700,...} with two 128-byte tickets: the client
//   ticket the game's parser reads (magic DEADBDEF, title, the account's user ID, the player's name, a fresh 24-byte
//   session key) and an opaque server ticket the game hands to the lobby. Each server ticket is accepted once, within
//   a minute, for its title, and brings its session key with it.
// - Lobby handshake: the client's hello (C8 00 00 00 FF FF 00 00), then a frame packing its title and server ticket
//   least significant bit first; the reply is the connection ID.
// - Lobby tasks: frames of a seed and Triple DES CBC data (the IV is the client's Tiger-based one for the seed),
//   checked with a truncated HMAC-SHA1. Each task gets one reply, in order: an empty frame a keepalive.
// - Tasks answered: the console report (0x26/4, acknowledged and dropped), rich presence (0x44/1 set, 0x44/2 query),
//   league teams and members (0x51/2, 6, 8: none), the profile's files (0x0A/1 upload, 0x0A/3 get, kept by the
//   platform), publisher files (0x0A/7: a folder of them when there is one, else generated playlist and league
//   bundles (with the message of the day) and the globe's heatmap), server time (0x0C/6), region (0x1B/3: "Local"),
//   groups (0x1C/1 set, 0x1C/4 counts: the player counts), matchmaking (0x15/5 findSessions: none, so the client hosts; 0x15/1 createSession: a
//   new 8-byte session ID; 0x15/2, 3, 12 update, delete, update players: acknowledged), content streaming (0x32:
//   the fileshare, local_fileshare.cpp), leaderboards and votes (4, 0x37: local_leaderboards.cpp), public profiles
//   and counters (8, 0x17: local_profiles.cpp), linked YouTube and Twitch accounts (0x21/2, 0x1F/3: none) and the
//   event log (0x43/5: acknowledged and dropped).
//   Everything else, the bandwidth test included, gets BD_SERVICE_NOT_AVAILABLE.
// (the Store builds, and tests/demonware's host build)
#if defined(T6_STORE) || defined(T6_HOST_TEST)
#include "enhanced/local_service_core.h"

#include <string.h>

namespace LocalService
{
namespace core
{
// The local player is the account's user ID: the ticket's, and the XUID the client names its own storage files by
bool IsLocalUser(u64 id) { return id && id == AccountUserId(); }
}  // namespace core

namespace
{
using core::Out;
using core::Reply;
using core::U32;
using core::U64;
using core::IsLocalUser;

// ---- tickets ----
struct Pending
{
	bool used;
	u8 ticket[ticketSize];
	unsigned title;
	u8 key[keySize];
	u64 expires;
};
Pending s_pending[maxPendingTickets];

bool AddTicket(const u8 *ticket, unsigned title, const u8 *key, u64 now)
{
	Lock();
	unsigned count = 0;
	Pending *free = nullptr;
	for (Pending &p : s_pending)
	{
		if (p.used && now >= p.expires)
			p.used = false;
		if (p.used)
			++count;
		else if (!free)
			free = &p;
	}
	const bool added = count < maxPendingTickets && free;
	if (added)
	{
		free->used = true;
		memcpy(free->ticket, ticket, ticketSize);
		free->title = title;
		memcpy(free->key, key, keySize);
		free->expires = now + ticketLifetimeMs;
	}
	Unlock();
	return added;
}

bool ConsumeTicket(const u8 *ticket, unsigned title, u64 now, u8 key[keySize])
{
	Lock();
	bool found = false;
	for (Pending &p : s_pending)
	{
		if (!p.used || memcmp(p.ticket, ticket, ticketSize))
			continue;
		if (p.title == title && now < p.expires)
		{
			memcpy(key, p.key, keySize);
			p.used = false;
			found = true;
		}
		break;
	}
	Unlock();
	return found;
}

void Base64(Out &out, const u8 *data, unsigned size)
{
	static const char digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	for (unsigned i = 0; i < size; i += 3)
	{
		const unsigned n = data[i] << 16 | (i + 1 < size ? data[i + 1] << 8 : 0) | (i + 2 < size ? data[i + 2] : 0);
		out.Byte(digits[n >> 18 & 63]);
		out.Byte(digits[n >> 12 & 63]);
		out.Byte(i + 1 < size ? digits[n >> 6 & 63] : '=');
		out.Byte(i + 2 < size ? digits[n & 63] : '=');
	}
}

// ---- tasks ----

u64 s_nextConnection, s_nextTransaction;  // under Lock()
u8 s_presence[32];
unsigned s_presenceSize;

unsigned UpdatePresence(const u8 *p, unsigned n)
{
	// setInfo writes a typed uint64 placeholder, then a typed blob
	if (n < 15 || p[0] != 10 || U64(p + 1) != 0 || p[9] != 19 || p[10] != 8)
		return BD_HANDLE_TASK_FAILED;
	const unsigned size = U32(p + 11);
	if (size > sizeof(s_presence) || size > n - 15)
		return BD_HANDLE_TASK_FAILED;
	Lock();
	memcpy(s_presence, p + 15, size);
	s_presenceSize = size;
	Unlock();
	return BD_NO_ERROR;
}

void QueryPresence(const u8 *p, unsigned n, Reply &r)
{
	constexpr unsigned maxUsers = 64;
	if (n < 9 || n / 9 > maxUsers || n % 9 == 8)
	{
		r.status = BD_HANDLE_TASK_FAILED;
		return;
	}
	Lock();
	for (; n >= 9; p += 9, n -= 9)
	{
		if (p[0] != 10)
		{
			r.status = BD_HANDLE_TASK_FAILED;
			break;
		}
		// bdRichPresenceInfo: a typed boolean (online) and a typed blob
		const bool local = IsLocalUser(U64(p + 1));
		r.results.Byte(1);
		r.results.Byte(local);
		r.results.Byte(19);
		r.results.Byte(8);
		r.results.U32(local ? s_presenceSize : 0);
		if (local)
			r.results.Bytes(s_presence, s_presenceSize);
		++r.count;
	}
	Unlock();
	if (r.status)
		r.count = 0;
}

// ---- groups: the player counts ----
// The client puts each player in numbered groups (LiveGroups: "online", "live", one per playlist, and so on, numbered
// across its group sets, under 1024) and sends the ones it is in with bdGroup::setGroups; the menus' player counts
// (GetTotalPlayersOnlineString, Playlist_GetCategoryPlayerCount) are getGroupCounts' answers. Both send a typed
// array of uint32: the array tag (108), the element type (8), its size in bytes, its element count, the IDs (the
// Store client's setGroups for groups 0 and 293: 6C 08 08000000 02000000 00000000 25010000). Here the players are
// the one local player, so a group's count is 1 when the local player is in it.
constexpr unsigned maxGroups = 1024;  // the client's group table (s_groupCounts, 0x1000 bytes)
unsigned s_groups[maxGroups / 32];    // under Lock()

// The IDs of a typed uint32 array, or false when the payload isn't one (or an ID is past the client's table).
bool GroupIds(const u8 *p, unsigned n, const u8 *&ids, unsigned &count)
{
	if (n < 10 || p[0] != 108 || p[1] != 8)
		return false;
	const unsigned size = U32(p + 2);
	count = U32(p + 6);
	if (count > maxGroups || size != count * 4 || size > n - 10)
		return false;
	ids = p + 10;
	for (unsigned i = 0; i < count; ++i)
		if (U32(ids + i * 4) >= maxGroups)
			return false;
	return true;
}

unsigned SetGroups(const u8 *p, unsigned n)
{
	const u8 *ids;
	unsigned count;
	if (!GroupIds(p, n, ids, count))
		return BD_HANDLE_TASK_FAILED;
	Lock();
	memset(s_groups, 0, sizeof(s_groups));
	for (unsigned i = 0; i < count; ++i)
	{
		const unsigned id = U32(ids + i * 4);
		s_groups[id / 32] |= 1u << (id % 32);
	}
	Unlock();
	return BD_NO_ERROR;
}

void GroupCounts(const u8 *p, unsigned n, Reply &r)
{
	const u8 *ids;
	unsigned count;
	if (!GroupIds(p, n, ids, count))
	{
		r.status = BD_HANDLE_TASK_FAILED;
		return;
	}
	Lock();
	for (unsigned i = 0; i < count; ++i)
	{
		// bdGroupCount: a typed uint32 group ID and a typed uint32 count
		const unsigned id = U32(ids + i * 4);
		r.results.Byte(8);
		r.results.U32(id);
		r.results.Byte(8);
		r.results.U32(s_groups[id / 32] >> (id % 32) & 1);
	}
	Unlock();
	r.count = count;
}

// A storage request's file name ("\x10" name "\0", under 128 characters) and what follows it.
bool StorageName(const u8 *p, unsigned n, char name[128], const u8 *&rest, unsigned &restSize)
{
	if (n < 3 || p[0] != 16)
		return false;
	const u8 *end = p + 1;
	while (end < p + n && *end)
		++end;
	if (end == p + n || end == p + 1 || end - (p + 1) >= 128)
		return false;
	memcpy(name, p + 1, end - (p + 1));
	name[end - (p + 1)] = 0;
	rest = end + 1;
	restSize = unsigned(p + n - rest);
	return true;
}

void FileResult(Reply &r, const u8 *data, unsigned size)
{
	r.results.Byte(19);
	r.results.Byte(8);
	r.results.U32(size);
	r.results.Bytes(data, size);
	r.count = 1;
}

// The profile files this session has written or read: the cap on how many there may be.
char s_profileNames[maxProfileFiles][128];
unsigned s_profileCount;

bool KnownProfileFile(const char *name)
{
	for (unsigned i = 0; i < s_profileCount; ++i)
		if (!strcmp(s_profileNames[i], name))
			return true;
	return false;
}

bool OwnerIsLocal(const u8 *owner, unsigned n) { return n >= 9 && n <= 16 && owner[0] == 10 && IsLocalUser(U64(owner + 1)); }

void GetProfileFile(const u8 *p, unsigned n, Reply &r)
{
	char name[128];
	const u8 *owner;
	unsigned ownerSize;
	if (!StorageName(p, n, name, owner, ownerSize) || ownerSize < 9 || ownerSize > 16 || owner[0] != 10)
	{
		r.status = BD_HANDLE_TASK_FAILED;
		return;
	}
	// The owner is 0 when the client reads its own files (its file operations set m_ownerID to 0) and a user ID when it
	// reads a player's by name
	const u64 user = U64(owner + 1);
	const bool own = !user || IsLocalUser(user);
	u8 *data = static_cast<u8 *>(Allocate(maxStorageFile));
	if (!data)
	{
		r.status = BD_SERVICE_NOT_AVAILABLE;
		return;
	}
	int size = -1;
	if (own)
	{
		bool first = false;
		Lock();
		size = ReadProfileFile(name, data, maxStorageFile);
		if (size >= 0 && !KnownProfileFile(name) && s_profileCount < maxProfileFiles)
			strcpy(s_profileNames[s_profileCount++], name), first = true;
		Unlock();
		if (first)
			OnlineFileChanged(profileFiles, name, 2);
	}
	if (size < 0)
	{
		// The online server has the other players' files, and the player's own for a PC that doesn't
		size = OnlineFileFetch(own ? 0 : user, profileFiles, name, data, maxStorageFile);
		if (size >= 0 && own)
		{
			Lock();
			WriteProfileFile(name, data, unsigned(size));
			Unlock();
		}
	}
	if (size < 0)
		r.status = BD_NO_FILE;
	else
		FileResult(r, data, unsigned(size));
	Free(data);
}

void UploadProfileFile(const u8 *p, unsigned n, Reply &r)
{
	char name[128];
	const u8 *body;
	unsigned bodySize;
	// uploadFile writes a typed visibility flag, then a typed blob
	if (!StorageName(p, n, name, body, bodySize) || bodySize < 8 || body[0] != 1 || body[1] > 1 || body[2] != 19 ||
	    body[3] != 8)
	{
		r.status = BD_HANDLE_TASK_FAILED;
		return;
	}
	const unsigned size = U32(body + 4);
	if (size > maxStorageFile || size > bodySize - 8)
	{
		r.status = BD_HANDLE_TASK_FAILED;
		return;
	}
	// After the blob: an explicit owner (a typed uint64), which must be the local profile, or the task's end (the
	// client's closing zero byte and up to seven bytes of cipher padding). The client's own uploads end that way, so
	// with seven bytes of padding there are eight after the blob (mpClassSets, 932 bytes, did).
	const u8 *tail = body + 8 + size;
	const unsigned tailSize = bodySize - 8 - size;
	if (tailSize && tail[0] == 10 ? !OwnerIsLocal(tail, tailSize) : tailSize > 8)
	{
		r.status = BD_HANDLE_TASK_FAILED;
		return;
	}
	Lock();
	const bool known = KnownProfileFile(name);
	if (!known && s_profileCount >= maxProfileFiles)
		r.status = BD_SERVICE_NOT_AVAILABLE;
	else if (!WriteProfileFile(name, body + 8, size))
		r.status = BD_SERVICE_NOT_AVAILABLE;
	else if (!known)
		strcpy(s_profileNames[s_profileCount++], name);
	Unlock();
	if (!r.status)
		OnlineFileChanged(profileFiles, name, !body[1]);  // (the flag is set for a private file)
}

// zlib's stored (uncompressed) form, which any inflater reads (one block: under 64 KB)
void Zlib(Out &out, const void *data, unsigned n)
{
	if (n > 0xFFFF)
	{
		out.ok = false;
		return;
	}
	const u8 *bytes = static_cast<const u8 *>(data);
	out.Byte(0x78);
	out.Byte(0x01);
	out.Byte(1);  // the final block, stored
	out.Byte(u8(n));
	out.Byte(u8(n >> 8));
	out.Byte(u8(~n));
	out.Byte(u8(~n >> 8));
	out.Bytes(bytes, n);
	unsigned a = 1, b = 0;
	for (unsigned i = 0; i < n; ++i)
	{
		a = (a + bytes[i]) % 65521;
		b = (b + a) % 65521;
	}
	out.U32BE(b << 16 | a);
}
void Zlib(Out &out, const char *text) { Zlib(out, text, unsigned(strlen(text))); }

// A publisher bundle as the Store client's online-file unpacker reads it: a header (magic 543377AB, the entry count,
// the publisher version -1 the client's no-update fallback also uses), 44-byte entries (name, then big-endian
// compressed size, size and offset), then each entry's zlib data.
unsigned Bundle(u8 *buffer, unsigned capacity, const char *playlist)
{
	const bool mp = !strcmp(playlist, "playlists_mp.info");
	const char *const names[] = {playlist, "leagues.info", mp ? "motd-mp-english.json" : "motd-zm-english.json",
	                             mp ? "codtv-mp.json" : "codtv-zm.json"};
	// the playlists (local_playlists.cpp) and the message of the day
	// (local_motd.cpp), and the COD TV menu tree (local_codtv.cpp)
	const char *const texts[] = {mp ? playlistsMp : playlistsZm,
	                             "{\"version\":1,\"leagues\":[{\"name\":\"Local\"}],\"divisions\":[{\"name\":\"Local\"}]}",
	                             OnlineServer() ? motdOnline : motd, codtv};
	constexpr unsigned headerSize = 16, entrySize = 44, entries = 4;
	if (capacity < headerSize + entries * entrySize)
		return 0;
	memset(buffer, 0, headerSize + entries * entrySize);
	Out out{buffer, headerSize + entries * entrySize, capacity};
	const u8 header[16] = {0xAB, 0x77, 0x33, 0x54, 0, 0, 0, 0, entries, 0, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF};
	memcpy(buffer, header, sizeof(header));
	for (unsigned i = 0; i < entries; ++i)
	{
		const unsigned offset = out.size;
		Zlib(out, texts[i]);
		u8 *e = buffer + headerSize + i * entrySize;
		memcpy(e, names[i], strlen(names[i]));
		Out fields{e + 32, 0, 12};
		fields.U32BE(out.size - offset);
		fields.U32BE(unsigned(strlen(texts[i])));
		fields.U32BE(offset);
	}
	return out.ok ? out.size : 0;
}

// The heatmap the Online menu's globe draws (publisher file largeheatmap.raw): a zlib stream of a uint32 count and
// that many 5-byte points, each a latitude and a longitude in hundredths of a degree (int16) and a player count. The
// client fetches it into a 64 KB buffer (1405A49E3) and draws it onto the globe's playlistpop image
// (UI_GeneratePlaylistPopulationTextureInternal, 140405380, src/ui_mp/ui_main_mp_store.cpp): it bins the points onto
// a 1024 x 1024 grid, sorts them by cell, adds up each cell's counts and shades each cell by how far its count is
// from the cells' mean, in standard deviations. It never draws the first point after sorting, and drops the point
// that comes with the end of the stream (B0108), so the players online sit between two empty points in the grid's
// first cell, (-90, -180). Here the players online are the local player, where the platform says it is; with no
// location there are no points, and the globe stays empty.
unsigned Heatmap(u8 *buffer, unsigned capacity)
{
	u8 points[4 + 3 * 5] = {};
	unsigned count = 0;
	int latitude, longitude;
	if (LocalPlayerLocation(latitude, longitude) && latitude >= -9000 && latitude <= 9000 && longitude >= -18000 &&
	    longitude <= 18000)
	{
		// The grid wraps at the north pole and at 180 degrees east, onto the first cell: keep the player's point off
		// it (-89.8 degrees is the grid's second row)
		latitude = latitude < -8980 ? -8980 : latitude > 8999 ? 8999 : latitude;
		longitude = longitude > 17999 ? 17999 : longitude;
		const int place[3][3] = {{-9000, -18000, 0}, {latitude, longitude, 255}, {-9000, -18000, 0}};
		Out p{points, 4, sizeof(points)};
		for (const int *point : place)
		{
			for (int i = 0; i < 2; ++i)
			{
				p.Byte(u8(point[i]));
				p.Byte(u8(point[i] >> 8));
			}
			p.Byte(u8(point[2]));
		}
		count = 3;
	}
	points[0] = u8(count);
	Out out{buffer, 0, capacity};
	Zlib(out, points, 4 + count * 5);
	return out.ok ? out.size : 0;
}

// A name the folder of publisher files may serve: a plain file name (filepath.IsLocal with no separators).
bool LocalFileName(const char *name)
{
	if (!*name || !strcmp(name, ".") || !strcmp(name, ".."))
		return false;
	for (const char *c = name; *c; ++c)
		if (*c == '/' || *c == '\\' || *c == ':')
			return false;
	// Windows' reserved device names (with or without an extension)
	static const char *const reserved[] = {"CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "COM4", "COM5",
	                                       "COM6", "COM7", "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4", "LPT5",
	                                       "LPT6", "LPT7", "LPT8", "LPT9"};
	for (const char *r : reserved)
	{
		unsigned i = 0;
		for (; r[i] && (name[i] & ~0x20) == r[i]; ++i)
		{
		}
		if (!r[i] && (!name[i] || name[i] == '.' || name[i] == ' '))
			return false;
	}
	return true;
}

// A publisher file's contents: the publisher folder's file, or without that folder the generated one. The size read,
// -1 for none of that name, -2 for one that can't be served.
int PublisherFile(const char *name, u8 *data)
{
	if (HasPublisherFolder())
	{
		if (!LocalFileName(name))
			return -1;
		const int size = ReadPublisherFile(name, data, maxStorageFile + 1);
		return size == -1 ? -1 : size < 0 || unsigned(size) > maxStorageFile ? -2 : size;
	}
	// the generated bundles stand in for the publisher's own
	if (!strcmp(name, "online_tu17_mp_english.wad"))
		return int(Bundle(data, maxStorageFile, "playlists_mp.info"));
	if (!strcmp(name, "online_tu17_zm_english.wad"))
		return int(Bundle(data, maxStorageFile, "playlists_zm.info"));
	if (!strcmp(name, "largeheatmap.raw"))
		return int(Heatmap(data, maxStorageFile));
	return -1;
}

void GetPublisherFile(const u8 *p, unsigned n, Reply &r)
{
	char name[128];
	const u8 *rest;
	unsigned restSize;
	if (!StorageName(p, n, name, rest, restSize))
	{
		r.status = BD_HANDLE_TASK_FAILED;
		return;
	}
	u8 *data = static_cast<u8 *>(Allocate(maxStorageFile + 1));
	if (!data)
	{
		r.status = BD_SERVICE_NOT_AVAILABLE;
		return;
	}
	const int size = PublisherFile(name, data);
	if (size < 0)
		r.status = size == -1 ? BD_NO_FILE : BD_SERVICE_NOT_AVAILABLE;
	else
		FileResult(r, data, unsigned(size));
	Free(data);
}

// listAllPublisherFiles: typed, the oldest date wanted, the most results, the first one's index and a name. The client
// asks for the online WAD's entry every WADTimestampUpdateInterval and fetches the file again when its modified time
// isn't the last one's (LiveStorage_GetOnlineWADTimestampSuccess), so that time is a checksum of the contents: it
// changes when the file does, whatever wrote it.
void ListPublisherFiles(const u8 *p, unsigned n, Reply &r)
{
	char name[128];
	const u8 *rest;
	unsigned restSize;
	if (n < 11 || p[0] != 8 || p[5] != 6 || p[8] != 6 || !StorageName(p + 11, n - 11, name, rest, restSize))
	{
		r.status = BD_HANDLE_TASK_FAILED;
		return;
	}
	if ((!p[6] && !p[7]) || p[9] || p[10])
		return;  // no results wanted, or those after the one there is
	u8 *data = static_cast<u8 *>(Allocate(maxStorageFile + 1));
	if (!data)
	{
		r.status = BD_SERVICE_NOT_AVAILABLE;
		return;
	}
	const int size = PublisherFile(name, data);
	if (size >= 0)
	{
		unsigned sum = 2166136261u;  // FNV-1a
		for (int i = 0; i < size; ++i)
			sum = (sum ^ data[i]) * 16777619u;
		sum |= !sum;  // 0 is the client's "none yet"
		// bdFileInfo: size, ID, created, modified, private, owner, name
		r.results.Byte(8);
		r.results.U32(unsigned(size));
		r.results.Byte(10);
		r.results.U64(1);
		for (int i = 0; i < 2; ++i)
		{
			r.results.Byte(8);
			r.results.U32(sum);
		}
		r.results.Byte(1);
		r.results.Byte(0);
		r.results.Byte(10);
		r.results.U64(0);
		r.results.Byte(16);
		r.results.Bytes(name, unsigned(strlen(name)) + 1);
		r.count = 1;
	}
	Free(data);
}

// The bandwidth test (bdBandwidthTestClient, 140800500 to 140802200): a request (0, the test's kind: 0 upload), whose
// reply says how many packets to send where, then once they are sent another (1, the client's own five results), whose
// reply has the speed. Both are untyped.
//
// Without an answer the client takes its upload speed as -1 (Live_RunBandwidthTest, 1405B5070): room to host two
// players (Live_HowManyPlayersCanWeHost), and no more than ten updates a second to the players of a match it hosts,
// whatever sv_rateBoostingEnabled says (SV_SnapshotRateHeuristic, 1403DBAE0).
//
// Packets sent to this process would time the loopback, not the line, and there is no other server to send them to, so
// the test asks for none and states a speed. It is over what 18 players need for twenty updates a second (band_18players
// 580000 x sv_rateBoostingMinUploadScale 1.8), which the game still takes away while the server's frames are late or
// the players' data nears the speed, and under webm_lq_bandwidth (1500000), so livestreaming, which has no service to
// stream to, stays off.
constexpr unsigned uploadSpeed = 1460000;  // bits a second

void BandwidthTest(const u8 *p, unsigned n, Reply &r)
{
	if (n < 2 || p[0] > 1 || (p[0] == 0 && p[1] != 0) || (p[0] == 1 && n < 21))
	{
		r.status = BD_SERVICE_NOT_AVAILABLE;
		return;
	}
	r.untyped = true;
	r.results.Byte(0);  // accepted
	if (p[0] == 0)
	{
		r.results.U32(1024);  // a packet's size
		r.results.U32(0);     // how many to send
		r.results.U32(0);     // ms before the first
		r.results.U32(1000);  // ms to send them in
		r.results.U32(0);     // the download test's three times
		r.results.U32(0);
		r.results.U32(0);
		r.results.Byte(0);  // the port and address to send them to
		r.results.Byte(0);
		r.results.U32(0);
		r.results.U64(0);  // the test's ID, which the packets carry
	}
	else
	{
		// bytes received, ms taken; then the smallest, largest and mean gap. The client's speed is bytes x 8 / seconds
		// / 1024 x 1000 (140803070).
		r.results.U32(uploadSpeed / 1000 * 1024 / 8);
		r.results.U32(1000);
		r.results.U32(0);
		r.results.U32(0);
		r.results.U32(0);
	}
}

// createSession: a bdSessionID, the 8-byte ID the client advertises its session by (a typed blob)
void CreateSession(Reply &r)
{
	u8 id[8];
	if (!Random(id, sizeof(id)))
	{
		r.status = BD_HANDLE_TASK_FAILED;
		return;
	}
	r.results.Byte(19);
	r.results.Byte(core::typeUInt32);
	r.results.U32(sizeof(id));
	r.results.Bytes(id, sizeof(id));
	r.count = 1;
}

void HandleTask(u8 service, u8 task, const u8 *p, unsigned n, Reply &r)
{
	if (service == 0x26 && task == 4)
		return;  // the console report: acknowledged, not kept
	if (service == 0x43 && task == 5)
		return;  // the event log (the publisher's telemetry): acknowledged, not kept
	if (service == 0x44 && task == 1)
	{
		r.status = UpdatePresence(p, n);
		Reply online = r;
		if (!r.status)
			AccountTask(service, task, p, n, online);
	}
	else if (service == 0x44 && task == 2)
	{
		if (AccountTask(service, task, p, n, r) && !r.status)
			return;
		r.status = BD_NO_ERROR, r.count = 0, r.results.size = 0;
		QueryPresence(p, n, r);
	}
	else if (service == 0x06 && task == 0x12)
	{
		if (!AccountTask(service, task, p, n, r))
			r.status = BD_SERVICE_NOT_AVAILABLE;
	}
	else if (service == 0x51 && (task == 2 || task == 6 || task == 8))
		return;  // the local profile has no league teams or team members. Its solo team's ID (task 1) is refused below:
		         // the client then keeps 0, no team, where an empty answer would have it fetch that team's data
	else if (service == 0x37)
		core::VoteTask(task, p, n, r);  // votes on files (local_leaderboards.cpp)
	else if (service == 0x32)
		core::FileshareTask(task, p, n, r);  // content streaming: the fileshare (local_fileshare.cpp)
	else if (service == 0x34)
		core::TagsTask(task, p, n, r);  // tags: a search for files (local_fileshare.cpp)
	else if (service == 0x3A)
		core::PooledStorageTask(task, p, n, r);  // pooled storage: the films of matches (local_fileshare.cpp)
	else if (service == 0x08)
		core::ProfileTask(task, p, n, r);  // public profiles (local_profiles.cpp)
	else if (service == 0x17)
		core::CounterTask(task, p, n, r);  // counters (local_profiles.cpp)
	else if (service == 0x21)
		core::YouTubeTask(task, p, n, r);  // rendered videos (local_fileshare.cpp)
	else if (service == 0x1F && task == 3)
	{
		// bdTwitch isLinked: no account is
		r.results.Byte(core::typeBool);
		r.results.Byte(0);
		r.count = 1;
	}
	else if (service == 0x04)
		core::StatsTask(task, p, n, r);  // leaderboards (local_leaderboards.cpp)
	else if (service == 0x15 && OnlineTask(service, task, p, n, r))
		return;  // matchmaking, with an online server
	else if (service == 0x15 && task == 5)
		return;  // findSessions: there are no other sessions, so the client hosts its own
	else if (service == 0x15 && task == 1)
		CreateSession(r);
	else if (service == 0x15 && (task == 2 || task == 3 || task == 12))
		return;  // updateSession, deleteSession, updateSessionPlayers: no one else searches, nothing to keep
	else if (service == 0x0A && task == 1)
		UploadProfileFile(p, n, r);
	else if (service == 0x0A && task == 3)
		GetProfileFile(p, n, r);
	else if (service == 0x0A && task == 7)
		GetPublisherFile(p, n, r);
	else if (service == 0x0A && task == 6)
		ListPublisherFiles(p, n, r);
	else if (service == 0x12 && task == 1)
		BandwidthTest(p, n, r);
	else if (service == 0x0F && task == 2)
		return;  // bdKeyArchive read: the player's best league, which there is none of
	else if (service == 0x0C && task == 6)
	{
		r.results.Byte(8);
		r.results.U32(unsigned(UnixTime()));
		r.count = 1;
	}
	else if (service == 0x1C && task == 1)
	{
		r.status = SetGroups(p, n);
		Reply online = r;
		if (!r.status)
			OnlineTask(service, task, p, n, online);
	}
	else if (service == 0x1C && task == 4)
	{
		if (OnlineTask(service, task, p, n, r) && !r.status)
			return;
		r.status = BD_NO_ERROR, r.count = 0, r.results.size = 0;
		GroupCounts(p, n, r);
	}
	else if (service == 0x1B && task == 3)
	{
		// bdDMLHierarchicalInfo: four location strings, two float32 coordinates, five uint32 hierarchy fields
		static const char location[] = "\x10ZZ\0\x10Local\0\x10Local\0\x10Local";
		r.results.Bytes(location, sizeof(location));
		static const u8 tags[] = {13, 13, 8, 8, 8, 8, 8};
		for (u8 tag : tags)
		{
			r.results.Byte(tag);
			r.results.U32(0);
		}
		r.count = 1;
	}
	else
		r.status = BD_SERVICE_NOT_AVAILABLE;
}

void Iv8(const u8 seed[4], u8 iv[8])
{
	u8 full[24];
	InitialVector(U32(seed), full);
	memcpy(iv, full, 8);
}

// Encrypts what out has written from frame + 9 on, with the head of a frame before it: the frame's size, or -1
int Seal(const Session &session, u8 *frame, Out &out)
{
	u8 seed[4], iv[8];
	while (out.ok && out.size % 8)
		out.Byte(0);
	if (!out.ok || !Random(seed, 4))
		return -1;
	Iv8(seed, iv);
	if (!TripleDesCbc(true, session.key, iv, frame + 9, out.size))
		return -1;
	Out head{frame, 0, 9};
	head.U32(5 + out.size);
	head.Byte(1);
	head.Bytes(seed, 4);
	return int(9 + out.size);
}
}  // namespace

unsigned AnswerAuth(unsigned titleId, unsigned ivSeed, char *out, unsigned capacity)
{
	// The client ticket as the Store parser reads it (128 bytes); the server ticket is opaque to the client
	u8 client[ticketSize] = {0xDE, 0xAD, 0xBD, 0xEF}, server[ticketSize];
	Out c{client + 5, 0, 4};
	c.U32(titleId);
	const u64 user = AccountUserId();
	Out u{client + 25, 0, 8};
	u.U64(user);
	// the name (it has room up to the session key, 64 bytes)
	char name[accountNameSize];
	AccountName(name);
	memcpy(client + 33, name, strlen(name));
	if (!titleId || !user || !Random(client + 97, keySize) || !Random(server, ticketSize))
		return 0;
	if (!AddTicket(server, titleId, client + 97, MonotonicMs()))
		return 0;

	Out json{reinterpret_cast<u8 *>(out), 0, capacity};
	char number[16];
	json.Text("{\"auth_task\":45,\"code\":700,\"iv_seed\":");
	unsigned i = sizeof(number);
	number[--i] = 0;
	do
		number[--i] = char('0' + ivSeed % 10);
	while (ivSeed /= 10);
	json.Text(number + i);
	json.Text(",\"client_ticket\":\"");
	Base64(json, client, ticketSize);
	json.Text("\",\"server_ticket\":\"");
	Base64(json, server, ticketSize);
	json.Text("\",\"extra_data\":\"{\\\"sbx\\\":\\\"RETAIL\\\",\\\"dpi\\\":\\\"LOCAL\\\"}\"}\n");
	json.Byte(0);
	return json.ok ? json.size - 1 : 0;
}

bool Handshake(const u8 hello[8], const u8 *frame, unsigned size, Session &session, u8 reply[15])
{
	static const u8 expected[8] = {200, 0, 0, 0, 255, 255, 0, 0};
	if (memcmp(hello, expected, 8) || size != 140 || frame[0] != 0 || frame[1] != 7)
		return false;
	const u8 *bits = frame + 2;
	auto read = [bits](unsigned start, unsigned count) {
		unsigned v = 0;
		for (unsigned i = 0; i < count; ++i)
			v |= unsigned(bits[(start + i) / 8] >> ((start + i) % 8) & 1) << i;
		return v;
	};
	if (read(0, 1) != 1 || read(1, 5) != 8 || read(38, 5) != 8)
		return false;
	const unsigned title = read(6, 32);
	u8 ticket[ticketSize];
	for (unsigned i = 0; i < ticketSize; ++i)
		ticket[i] = u8(read(75 + i * 8, 8));
	if (!ConsumeTicket(ticket, title, MonotonicMs(), session.key))
	{
		Trace("T6 Demonware: lobby rejected an unknown or expired ticket\n");
		return false;
	}
	Lock();
	session.id = ++s_nextConnection;
	Unlock();
	const u8 head[7] = {11, 0, 0, 0, 0, 4, 10};
	memcpy(reply, head, 7);
	Out id{reply + 7, 0, 8};
	id.U64(session.id);
	return true;
}

int HandleFrame(Session &session, const u8 *frame, unsigned size, u8 *reply)
{
	if (!size)
	{
		memset(reply, 0, 4);  // a keepalive
		return 4;
	}
	if (size < 5 + 8 || frame[0] != 1 || (size - 5) % 8)
		return -1;
	u8 *plain = static_cast<u8 *>(Allocate(size));
	if (!plain)
		return -1;
	memcpy(plain, frame + 5, size - 5);
	u8 iv[8], mac[20];
	Iv8(frame + 1, iv);
	const unsigned plainSize = size - 5;
	if (!TripleDesCbc(false, session.key, iv, plain, plainSize) ||
	    !HmacSha1(session.key, keySize, plain + 5, plainSize - 5, mac) || memcmp(plain, mac, 4))
	{
		Free(plain);
		Trace("T6 Demonware: lobby rejected a frame\n");
		return -1;
	}
	// The task: service, the typed task ID, its payload. The bandwidth test writes both IDs untyped, and shares
	// the typed tasks' reply queue, so it gets its reply in order too.
	const u8 *task = plain + 4;
	const unsigned taskSize = plainSize - 4;
	u8 service, id;
	const u8 *payload;
	unsigned payloadSize;
	if (taskSize >= 2 && task[0] == 0x12 && task[1] == 1)
		service = task[0], id = task[1], payload = task + 2, payloadSize = taskSize - 2;
	else if (taskSize >= 3 && task[1] == 3)
		service = task[0], id = task[2], payload = task + 3, payloadSize = taskSize - 3;
	else
	{
		Free(plain);
		return 0;
	}

	u8 *results = static_cast<u8 *>(Allocate(frameLimit));
	if (!results)
	{
		Free(plain);
		return -1;
	}
	Reply r{BD_NO_ERROR, {results, 0, frameLimit}, 0};
	HandleTask(service, id, payload, payloadSize, r);
	Free(plain);
	if (!r.results.ok)
		r = {BD_SERVICE_NOT_AVAILABLE, {results, 0, frameLimit}, 0};

	// The reply: the magic word, a typed transaction ID and status, the task, then the results' count (twice,
	// typed) and the results
	Lock();
	const u64 transaction = ++s_nextTransaction;
	Unlock();
	Out out{reply + 9, 0, frameLimit - 5};
	out.U32(0xDEADBEEF);
	if (r.untyped)
	{
		// the bandwidth test's own kind of reply (5): the transaction ID, then the answer as it is
		out.Byte(5);
		out.U64(transaction);
		out.Bytes(results, r.results.size);
	}
	else
	{
		out.Byte(1);
		out.Byte(10);
		out.U64(transaction);
		out.Byte(8);
		out.U32(r.status);
		out.Byte(3);
		out.Byte(id);
	}
	if (r.status == BD_NO_ERROR && !r.untyped)
	{
		out.Byte(8);
		out.U32(r.count);
		if (r.count)
		{
			out.Byte(8);
			out.U32(r.count);
			out.Bytes(results, r.results.size);
		}
	}
	Free(results);
	const int frameSize = Seal(session, reply, out);
	if (frameSize < 0)
		return -1;
	char event[96] = "T6 Demonware: lobby task ";
	static const char hex[] = "0123456789abcdef";
	char *e = event + strlen(event);
	*e++ = hex[service >> 4], *e++ = hex[service & 15], *e++ = '/';
	*e++ = hex[id >> 4], *e++ = hex[id & 15];
	strcpy(e, r.status ? " failed\n" : " answered\n");
	Trace(event);
	return frameSize;
}

int PushFrame(Session &session, u8 *frame)
{
	PlayerMessage message;
	if (!TakePlayerMessage(message))
		return 0;
	// a push message (2) of the kind onGlobalInstantMessage: the sender's user ID and name, and the message
	Out out{frame + 9, 0, frameLimit - 5};
	out.U32(0xDEADBEEF);
	out.Byte(2);
	out.Byte(core::typeUInt32);
	out.U32(0x15);
	out.Byte(10);
	out.U64(message.sender);
	out.Byte(16);
	out.Text(message.name);
	out.Byte(0);
	out.Byte(19);
	out.Byte(core::typeUInt32);
	out.U32(sizeof(message.data));
	out.Bytes(message.data, sizeof(message.data));
	Trace("T6 Demonware: a message from another player\n");
	return Seal(session, frame, out);
}
}  // namespace LocalService
#endif
