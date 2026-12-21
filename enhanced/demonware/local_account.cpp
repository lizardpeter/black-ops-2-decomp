// enhanced/demonware/local_account.cpp: the player's account on the local Demonware service.
//
// The account is the player's identity everywhere the client and the service see one: the user ID the auth ticket
// carries, the XUID the client names its profile and fileshare files by (the enhanced runtime initialisation sets
// s_gdkUserXuid from it: there is never an Xbox user), the owner of the player's fileshare files. The service makes
// it the first time it is asked, with a user ID of its own choosing, and the platform keeps it (ReadAccountFile,
// WriteAccountFile), so it stays the same from run to run. An online server would make it instead, and the local
// copy would say who the player is before the server is reached.
//
// The account file: "T6AC", a version (1), the user ID (little-endian).
//
// The user ID is shaped like an Xbox online XUID, 0x0009 then 48 random bits, so anything that checks a XUID's kind
// takes it for an ordinary online user. The player's name is not part of the account: it is the name setting
// (AccountName), which the player can change.
#if defined(T6_STORE) || defined(T6_HOST_TEST)
#include "enhanced/local_service.h"

#include <string.h>

namespace LocalService
{
namespace
{
constexpr u8 magic[4] = {'T', '6', 'A', 'C'};
constexpr unsigned version = 1, fileSize = 16;
constexpr u64 onlinePrefix = 0x0009000000000000ull, randomBits = 0x0000FFFFFFFFFFFFull;

bool s_loaded;
u64 s_userId;

u64 Read()
{
	u8 file[fileSize + 1];
	if (ReadAccountFile(file, sizeof(file)) != int(fileSize) || memcmp(file, magic, 4))
		return 0;
	const unsigned v = file[4] | file[5] << 8 | file[6] << 16 | unsigned(file[7]) << 24;
	u64 id = 0;
	for (int i = 7; i >= 0; --i)
		id = id << 8 | file[8 + i];
	return v == version ? id : 0;
}

u64 Create()
{
	u8 r[8];
	if (!Random(r, sizeof(r)))
		return 0;
	u64 bits = 0;
	for (u8 b : r)
		bits = bits << 8 | b;
	bits &= randomBits;
	const u64 id = onlinePrefix | (bits ? bits : 1);
	u8 file[fileSize];
	memcpy(file, magic, 4);
	for (unsigned i = 0; i < 4; ++i)
		file[4 + i] = u8(version >> 8 * i);
	for (unsigned i = 0; i < 8; ++i)
		file[8 + i] = u8(id >> 8 * i);
	if (!WriteAccountFile(file, fileSize))
		Trace("account: couldn't be saved; this run's user ID won't be kept\n");
	return id;
}
}  // namespace

u64 AccountUserId()
{
	Lock();
	if (!s_loaded)
	{
		s_userId = Read();
		if (!s_userId)
			s_userId = Create();
		s_loaded = s_userId != 0;
	}
	const u64 id = s_userId;
	Unlock();
	return id;
}

#ifdef T6_HOST_TEST
void ForgetAccount() { s_loaded = false, s_userId = 0; }
#endif
}  // namespace LocalService
#endif
