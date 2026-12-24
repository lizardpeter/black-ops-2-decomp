// include/enhanced/local_service_core.h: what the local Demonware service's sources share inside the core (the
// byte-buffer helpers, a task's reply, and the bdByteBuffer typed encoding); the core's interface to the platform
// and to the Store hooks is include/enhanced/local_service.h.
#pragma once
#include "enhanced/local_service.h"

#include <string.h>

namespace LocalService
{
namespace core
{
// ---- little helpers over a byte buffer ----
struct Out
{
	u8 *data;
	unsigned size, capacity;
	bool ok = true;

	void Bytes(const void *p, unsigned n)
	{
		if (size + n > capacity)
		{
			ok = false;
			return;
		}
		memcpy(data + size, p, n);
		size += n;
	}
	void Byte(u8 b) { Bytes(&b, 1); }
	void U32(unsigned v)
	{
		const u8 b[4] = {u8(v), u8(v >> 8), u8(v >> 16), u8(v >> 24)};
		Bytes(b, 4);
	}
	void U64(u64 v)
	{
		U32(unsigned(v));
		U32(unsigned(v >> 32));
	}
	void U32BE(unsigned v)
	{
		const u8 b[4] = {u8(v >> 24), u8(v >> 16), u8(v >> 8), u8(v)};
		Bytes(b, 4);
	}
	void Text(const char *s) { Bytes(s, unsigned(strlen(s))); }
};

inline unsigned U32(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | unsigned(p[3]) << 24; }
inline u64 U64(const u8 *p) { return U32(p) | u64(U32(p + 4)) << 32; }

// A task's reply: its status, and its results back to back
struct Reply
{
	unsigned status;
	Out results;
	unsigned count;
	bool untyped = false;  // the results are the whole answer, with no types, status or count (the bandwidth test)
};

bool IsLocalUser(u64 id);

// whether text starts with prefix
inline bool StartsWith(const char *text, const char *prefix)
{
	for (; *prefix; ++text, ++prefix)
		if (*text != *prefix)
			return false;
	return true;
}

// The bdByteBuffer types a task's arguments and results are written with (bdByteBuffer::writeDataType)
enum : u8
{
	typeBool = 1,
	typeUInt16 = 6,
	typeUInt32 = 8,
	typeUInt64 = 10,
	typeString = 16,
	typeBlob = 19,
	typeArray = 100,  // plus the element type: an array of uint64 is 110
};

// Reads a task's typed arguments in order; any mismatch or overrun clears ok, and every later read then fails
struct In
{
	const u8 *p;
	unsigned n;
	bool ok = true;

	bool Type(u8 type)
	{
		if (!ok || !n || *p != type)
			return ok = false;
		++p, --n;
		return true;
	}
	const u8 *Take(unsigned size)
	{
		if (!ok || n < size)
		{
			ok = false;
			return nullptr;
		}
		const u8 *at = p;
		p += size, n -= size;
		return at;
	}
	bool Bool()
	{
		const u8 *b = Type(typeBool) ? Take(1) : nullptr;
		return b && *b;
	}
	unsigned UInt16()
	{
		const u8 *b = Type(typeUInt16) ? Take(2) : nullptr;
		return b ? unsigned(b[0] | b[1] << 8) : 0;
	}
	unsigned UInt32()
	{
		const u8 *b = Type(typeUInt32) ? Take(4) : nullptr;
		return b ? U32(b) : 0;
	}
	u64 UInt64()
	{
		const u8 *b = Type(typeUInt64) ? Take(8) : nullptr;
		return b ? U64(b) : 0;
	}
	// a string of at most capacity - 1 characters, terminated
	bool String(char *out, unsigned capacity)
	{
		if (!Type(typeString))
			return false;
		unsigned length = 0;
		while (length < n && p[length])
			++length;
		if (length == n || length >= capacity)
			return ok = false;
		memcpy(out, p, length);
		out[length] = 0;
		Take(length + 1);
		return true;
	}
	// a blob: its bytes stay in the frame
	bool Blob(const u8 *&data, unsigned &size)
	{
		const u8 *b = Type(typeBlob) && Type(typeUInt32) ? Take(4) : nullptr;
		if (!b)
			return false;
		size = U32(b);
		data = Take(size);
		return data != nullptr;
	}
	// an array of uint64: up to capacity elements
	bool UInt64s(u64 *out, unsigned capacity, unsigned &count)
	{
		const u8 *b = Type(typeArray + typeUInt64) && Type(typeUInt32) ? Take(8) : nullptr;
		if (!b)
			return false;
		count = U32(b + 4);
		if (U32(b) != count * 8 || count > capacity)
			return ok = false;
		for (unsigned i = 0; i < count; ++i)
		{
			const u8 *e = Take(8);
			if (!e)
				return false;
			out[i] = U64(e);
		}
		return true;
	}
};

// Typed results
inline void PutUInt16(Out &out, unsigned v)
{
	out.Byte(typeUInt16);
	out.Byte(u8(v));
	out.Byte(u8(v >> 8));
}
inline void PutUInt32(Out &out, unsigned v)
{
	out.Byte(typeUInt32);
	out.U32(v);
}
inline void PutUInt64(Out &out, u64 v)
{
	out.Byte(typeUInt64);
	out.U64(v);
}
inline void PutString(Out &out, const char *s)
{
	out.Byte(typeString);
	out.Bytes(s, unsigned(strlen(s)) + 1);
}
inline void PutBlob(Out &out, const u8 *data, unsigned size)
{
	out.Byte(typeBlob);
	PutUInt32(out, size);
	out.Bytes(data, size);
}
inline void PutUInt64s(Out &out, const u64 *values, unsigned count)
{
	out.Byte(typeArray + typeUInt64);
	PutUInt32(out, count * 8);
	out.U32(count);
	for (unsigned i = 0; i < count; ++i)
		out.U64(values[i]);
}

// Content streaming (0x32: the fileshare): enhanced/demonware/local_fileshare.cpp
void FileshareTask(u8 task, const u8 *p, unsigned n, Reply &r);
// Rendered videos: Theater publishes them on YouTube, here in the videos folder (local_fileshare.cpp)
void YouTubeTask(u8 task, const u8 *p, unsigned n, Reply &r);
void PooledStorageTask(u8 task, const u8 *p, unsigned n, Reply &r);  // the films of matches
void TagsTask(u8 task, const u8 *p, unsigned n, Reply &r);           // finding files by their tags
// Leaderboards (4: bdStats): enhanced/demonware/local_leaderboards.cpp
void StatsTask(u8 task, const u8 *p, unsigned n, Reply &r);
// Forgets the leaderboards and the public profile in memory: their files are new. Under Lock()
void ReloadLeaderboards();
void ReloadProfile();
void VoteTask(u8 task, const u8 *p, unsigned n, Reply &r);  // votes on files (0x37: bdVoteRank)
unsigned FileCategory(u64 id);  // a kept file's category (local_fileshare.cpp), 0 when there is none; under Lock()
void ForgetVote(u64 file);      // when a file is deleted or replaced; under Lock()
// Public profiles (8: bdProfiles) and counters (0x17: bdCounter): enhanced/demonware/local_profiles.cpp
void ProfileTask(u8 task, const u8 *p, unsigned n, Reply &r);
void CounterTask(u8 task, const u8 *p, unsigned n, Reply &r);
}  // namespace core
}  // namespace LocalService
