// enhanced/demonware/online_account.cpp (P0180, P0181; Store MP and ZM): the player's account on the online server
// (docs/online-server.md, "Accounts").
//
// The account is the one the local service made (local_account.cpp): its user ID. For the server it gets a key pair
// (ECDSA, P-256), made at the first contact and kept beside it in the save folder as demonware-account-key. The server
// binds the user ID to the first key that comes with it, and takes only requests signed with that key, each once: there
// is no password, and someone who reads the traffic of a plain HTTP server can't act for the player. Whoever has the
// file has the account, so it is how the player moves to another PC, and nothing here prints it.
//
// Signed in, the server gets copies of the player's files: the profile's (stats and classes), the leaderboards' rows
// and the public profile. The files on this PC stay the ones the game plays with. Each PC has a number, and the server
// keeps the copies apart by it, so two PCs never write over each other's. A PC that has no file of a name gets the
// server's.
//
// All of it runs on one thread, but for what the game waits for; a server that is gone costs the game nothing but that
// wait.
#ifdef T6_STORE
#include "enhanced/local_demonware.h"
#include "enhanced/local_service_core.h"
#include "enhanced/online_service.h"

#include "universal/dvar.h"

#include <windows.h>

const dvar_t *_Dvar_RegisterString(const char *dvarName, const char *value, unsigned int flags);

typedef void *BCRYPT_HANDLE;
typedef long NTSTATUS;
#define T6_BCRYPT extern "C" __declspec(dllimport) NTSTATUS WINAPI
T6_BCRYPT BCryptOpenAlgorithmProvider(BCRYPT_HANDLE *, const wchar_t *, const wchar_t *, unsigned long);
T6_BCRYPT BCryptGenerateKeyPair(BCRYPT_HANDLE, BCRYPT_HANDLE *, unsigned long, unsigned long);
T6_BCRYPT BCryptFinalizeKeyPair(BCRYPT_HANDLE, unsigned long);
T6_BCRYPT BCryptExportKey(BCRYPT_HANDLE, BCRYPT_HANDLE, const wchar_t *, u8 *, unsigned long, unsigned long *,
                          unsigned long);
T6_BCRYPT BCryptImportKeyPair(BCRYPT_HANDLE, BCRYPT_HANDLE, const wchar_t *, BCRYPT_HANDLE *, const u8 *, unsigned long,
                              unsigned long);
T6_BCRYPT BCryptSignHash(BCRYPT_HANDLE, void *, const u8 *, unsigned long, u8 *, unsigned long, unsigned long *,
                         unsigned long);
T6_BCRYPT BCryptDestroyKey(BCRYPT_HANDLE);
T6_BCRYPT BCryptCreateHash(BCRYPT_HANDLE, BCRYPT_HANDLE *, u8 *, unsigned long, const u8 *, unsigned long,
                           unsigned long);
T6_BCRYPT BCryptHashData(BCRYPT_HANDLE, const u8 *, unsigned long, unsigned long);
T6_BCRYPT BCryptFinishHash(BCRYPT_HANDLE, u8 *, unsigned long, unsigned long);
T6_BCRYPT BCryptDestroyHash(BCRYPT_HANDLE);

WINBASEAPI void WINAPI InitializeCriticalSection(LPCRITICAL_SECTION);
WINBASEAPI unsigned long long WINAPI GetTickCount64();

using namespace LocalService;

namespace
{
// ---- the key ----
constexpr unsigned coordinateSize = 32, publicSize = 2 * coordinateSize, signatureSize = 64;
constexpr unsigned privateMagic = 0x32534345;  // BCRYPT_ECDSA_PRIVATE_P256_MAGIC
constexpr wchar_t privateBlob[] = L"ECCPRIVATEBLOB";

struct KeyFile
{
	u8 magic[4];  // T6AK
	unsigned version;
	u8 key[publicSize + coordinateSize];  // the public key's x and y, and the private key (as CNG has them)
};
struct KeyBlob
{
	unsigned magic, coordinate;
	u8 key[publicSize + coordinateSize];
};
constexpr char keyFile[] = "-key", deviceFile[] = "-device";  // after the account file's name

BCRYPT_HANDLE s_sha256, s_key;
u8 s_public[publicSize], s_device[8];

bool ImportKey(BCRYPT_HANDLE algorithm, const KeyFile &file)
{
	KeyBlob blob{privateMagic, coordinateSize, {}};
	memcpy(blob.key, file.key, sizeof(blob.key));
	memcpy(s_public, file.key, publicSize);
	return BCryptImportKeyPair(algorithm, nullptr, privateBlob, &s_key, reinterpret_cast<const u8 *>(&blob),
	                           sizeof(blob), 0) >= 0;
}

// Reads the account's key, or makes one when there is none. A file that isn't one stays as it is, and there is no
// account then: a new key would not be the account's.
bool LoadKey()
{
	BCRYPT_HANDLE algorithm = nullptr;
	if (BCryptOpenAlgorithmProvider(&s_sha256, L"SHA256", nullptr, 0) < 0 ||
	    BCryptOpenAlgorithmProvider(&algorithm, L"ECDSA_P256", nullptr, 0) < 0)
		return false;
	KeyFile file;
	const int size = ReadIdentityFile(keyFile, reinterpret_cast<u8 *>(&file), sizeof(file));
	if (size >= 0)
		return size == sizeof(file) && !memcmp(file.magic, "T6AK", 4) && file.version == 1 && ImportKey(algorithm, file);
	KeyBlob blob;
	BCRYPT_HANDLE pair;
	unsigned long written = 0;
	if (BCryptGenerateKeyPair(algorithm, &pair, 256, 0) < 0)
		return false;
	const bool made = BCryptFinalizeKeyPair(pair, 0) >= 0 &&
	                  BCryptExportKey(pair, nullptr, privateBlob, reinterpret_cast<u8 *>(&blob), sizeof(blob), &written,
	                                  0) >= 0 &&
	                  written == sizeof(blob);
	BCryptDestroyKey(pair);
	if (!made)
		return false;
	memcpy(file.magic, "T6AK", 4);
	file.version = 1;
	memcpy(file.key, blob.key, sizeof(file.key));
	// an account whose key is lost at the end of the run would be lost with it
	return WriteIdentityFile(keyFile, reinterpret_cast<const u8 *>(&file), sizeof(file)) && ImportKey(algorithm, file);
}

bool LoadDevice()
{
	return ReadIdentityFile(deviceFile, s_device, sizeof(s_device)) == sizeof(s_device) ||
	       (Random(s_device, sizeof(s_device)) && WriteIdentityFile(deviceFile, s_device, sizeof(s_device)));
}

bool Sign(const u8 *data, unsigned size, u8 signature[signatureSize])
{
	BCRYPT_HANDLE h;
	u8 hash[32];
	if (BCryptCreateHash(s_sha256, &h, nullptr, 0, nullptr, 0, 0) < 0)
		return false;
	const bool hashed = BCryptHashData(h, data, size, 0) >= 0 && BCryptFinishHash(h, hash, sizeof(hash), 0) >= 0;
	BCryptDestroyHash(h);
	unsigned long written = 0;
	return hashed && BCryptSignHash(s_key, nullptr, hash, sizeof(hash), signature, signatureSize, &written, 0) >= 0 &&
	       written == signatureSize;
}

// ---- requests ----
constexpr u8 accountService = 0xF0;
enum : u8 { signIn = 1, putFile = 2, getFile = 3, listFriends = 4, getMessages = 5 };
constexpr unsigned headSize = 4 + 4 + onlineTokenSize + 2 + 8 + 16 + 8, largest = 128 * 1024;

CRITICAL_SECTION s_requests;  // one at a time: the server takes them in the order of their times
u8 *s_buffer;                 // under s_requests
u8 s_run[16];                 // the server's run and its time at s_at, which each request is signed for
u64 s_time, s_at, s_last;

bool AskTime()
{
	u8 reply[32];
	unsigned status;
	if (OnlineService_Request(L"/v1/time", nullptr, 0, reply, sizeof(reply), status) != 24)
		return false;
	memcpy(s_run, reply, 16);
	s_time = core::U64(reply + 16);
	s_at = GetTickCount64();
	s_last = 0;
	return true;
}

// A signed request with the parts of its payload one after the other: the reply (its size at least 8, in s_buffer) or
// -1. Under s_requests.
struct Part
{
	const void *data;
	unsigned size;
};
int Request(u8 service, u8 task, const Part *parts, unsigned count, unsigned &status)
{
	status = 0;
	for (int attempt = 0; attempt < 2; ++attempt)
	{
		if (!s_time && !AskTime())
			return -1;
		u64 time = s_time + (GetTickCount64() - s_at);
		s_last = time = time > s_last ? time : s_last + 1;
		core::Out out{s_buffer, 0, largest};
		out.Text("T6S2");
		out.U32(onlineTitle);
		out.Bytes(onlineToken, onlineTokenSize);
		out.Byte(service);
		out.Byte(task);
		out.U64(AccountUserId());
		out.Bytes(s_run, sizeof(s_run));
		out.U64(time);
		for (unsigned i = 0; i < count; ++i)
			out.Bytes(parts[i].data, parts[i].size);
		u8 signature[signatureSize];
		if (!out.ok || !Sign(s_buffer, out.size, signature))
			return -1;
		out.Bytes(signature, sizeof(signature));
		if (!out.ok)
			return -1;
		const int size = OnlineService_Request(L"/v1/account", s_buffer, out.size, s_buffer, largest, status);
		if (status != 409)
			return size >= 8 ? size : -1;
		s_time = 0;  // another run of the server, or the clocks have drifted apart
	}
	return -1;
}

// ---- files ----
// The files the server hasn't got as they are now. Their names; the contents are read when they are sent.
constexpr unsigned maxWaiting = 160, nameSize = 150;
struct Waiting
{
	char name[nameSize];
	u8 visibility;
};
Waiting s_waiting[maxWaiting];  // under Lock()
unsigned s_waitingCount;

enum : long { Starting, SignedIn, NoAccount };
volatile long s_state;

int ReadFile(const char *name, u8 *out, unsigned capacity)
{
	return core::StartsWith(name, profileFiles)
	           ? ReadProfileFile(name + sizeof(profileFiles) - 1, out, capacity)
	           : ReadFileshareFile(name + sizeof(fileshareFiles) - 1, out, capacity);
}

void Wait(const char *name, u8 visibility)
{
	Lock();
	unsigned i = 0;
	while (i < s_waitingCount && strcmp(s_waiting[i].name, name))
		++i;
	if (i < maxWaiting)
	{
		if (i == s_waitingCount)
		{
			strcpy(s_waiting[i].name, name);
			s_waiting[i].visibility = visibility;
			++s_waitingCount;
		}
		else if (visibility != 2)
			s_waiting[i].visibility = visibility;
	}
	Unlock();
}

// Sends one of the files that wait, the one of that name or with none the first. It waits on when there is no answer.
enum Sent { NoneWaits, Taken, NoAnswer };
Sent SendFile(const char *name)
{
	u8 *data = static_cast<u8 *>(Allocate(largest));
	if (!data)
		return NoneWaits;
	Waiting file;
	int size = -1;
	Lock();
	unsigned i = 0;
	while (name && i < s_waitingCount && strcmp(s_waiting[i].name, name))
		++i;
	const bool found = i < s_waitingCount;
	if (found)
	{
		file = s_waiting[i];
		s_waiting[i] = s_waiting[--s_waitingCount];
		size = ReadFile(file.name, data, largest);
	}
	Unlock();
	bool answered = true;
	if (size >= 0)
	{
		const Part parts[] = {{s_device, sizeof(s_device)}, {&file.visibility, 1},
		                      {file.name, unsigned(strlen(file.name)) + 1}, {data, unsigned(size)}};
		unsigned status;
		EnterCriticalSection(&s_requests);
		Request(accountService, putFile, parts, 4, status);
		LeaveCriticalSection(&s_requests);
		answered = status && status != 429 && status < 500;
		if (!answered)
			Wait(file.name, file.visibility);
	}
	Free(data);
	return !found ? NoneWaits : answered ? Taken : NoAnswer;
}

bool FileName(const char *folder, const char *name, char (&out)[nameSize])
{
	const __SIZE_TYPE__ first = strlen(folder), size = strlen(name);
	if (first + size >= nameSize)
		return false;
	memcpy(out, folder, first);
	memcpy(out + first, name, size + 1);
	return true;
}

// The server's copy into out: its size, or -1
int Fetch(u64 owner, const char *name, u8 *out, unsigned capacity)
{
	const Part parts[] = {{&owner, sizeof(owner)}, {name, unsigned(strlen(name)) + 1}};
	unsigned status;
	EnterCriticalSection(&s_requests);
	int size = Request(accountService, getFile, parts, 2, status) - 8;
	if (size < 0 || core::U32(s_buffer) || unsigned(size) > capacity)
		size = -1;
	else
		memcpy(out, s_buffer + 8, unsigned(size));
	LeaveCriticalSection(&s_requests);
	return size;
}

// The leaderboards and the public profile: the server's when this PC has none, or else this PC's to the server
void Exchange(const char *own)
{
	char name[nameSize];
	FileName(fileshareFiles, own, name);
	u8 *data = static_cast<u8 *>(Allocate(largest));
	if (!data)
		return;
	Lock();
	bool have = ReadFileshareFilePart(own, 0, data, 1) >= 0;
	Unlock();
	const int size = have ? -1 : Fetch(0, name, data, largest);
	if (size > 0)
	{
		Lock();
		u8 first;
		have = ReadFileshareFilePart(own, 0, &first, 1) >= 0;  // one made meanwhile stays
		if (!have && WriteFileshareFile(own, data, unsigned(size)))
			core::ReloadLeaderboards(), core::ReloadProfile();
		Unlock();
	}
	Free(data);
	if (have)
		Wait(name, 0);
}

// ---- friends ----
constexpr int maxFriends = 100;
constexpr unsigned friendsEveryMs = 15 * 1000;
const dvar_t *online_friends;
OnlineFriend s_friends[maxFriends];  // under Lock()
int s_friendCount = -1;              // -1: no new list
volatile long s_friendsWanted;
u64 s_friendsAsked;

}  // namespace

void OnlineAccount_AskFriends()
{
	const char *names = online_friends ? online_friends->current.string : "*";
	const Part part{names, unsigned(strlen(names))};
	unsigned status;
	EnterCriticalSection(&s_requests);
	const int size = Request(accountService, listFriends, &part, 1, status);
	if (size >= 8 && !core::U32(s_buffer))
	{
		// for each the user ID, whether it is online, its title, its name with a zero
		constexpr unsigned fixed = 8 + 1 + 4;
		const u8 *p = s_buffer + 8, *const end = s_buffer + size;
		Lock();
		s_friendCount = 0;
		while (s_friendCount < maxFriends && end - p > int(fixed))
		{
			OnlineFriend &f = s_friends[s_friendCount];
			unsigned n = 0;
			while (p + fixed + n < end && p[fixed + n])
				++n;
			if (p + fixed + n == end)
				break;
			f = {};
			f.userId = core::U64(p);
			f.online = p[8] != 0;
			f.title = core::U32(p + 9);
			memcpy(f.name, p + fixed, n < sizeof(f.name) ? n : sizeof(f.name) - 1);
			p += fixed + n + 1;
			++s_friendCount;
		}
		Unlock();
	}
	LeaveCriticalSection(&s_requests);
}

namespace
{
// ---- messages from other players ----
constexpr unsigned maxMessages = 8;
constexpr u64 messagesEveryMs = 1500;
PlayerMessage s_messages[maxMessages];  // under Lock()
unsigned s_messageCount;
u64 s_messagesAsked;

}  // namespace

// The server gives each once, and keeps only messages about parties (server/src/messages.rs). Here too nothing else
// goes on: the game would do other things for other kinds, console commands among them.
void OnlineAccount_AskMessages()
{
	unsigned status;
	EnterCriticalSection(&s_requests);
	const int size = Request(accountService, getMessages, nullptr, 0, status);
	if (size > 8 && !core::U32(s_buffer))
	{
		const u8 *p = s_buffer + 8, *const end = s_buffer + size;
		Lock();
		while (end - p > 8)
		{
			PlayerMessage m{};
			m.sender = core::U64(p);
			p += 8;
			unsigned n = 0;
			while (p + n < end && p[n])
				++n;
			if (n >= sizeof(m.name) || end - p < int(n + 1 + playerMessageSize))
				break;
			memcpy(m.name, p, n);
			memcpy(m.data, p + n + 1, playerMessageSize);
			p += n + 1 + playerMessageSize;
			if (m.data[0] == 0x31 && m.data[1] == 0x66 && s_messageCount < maxMessages)
				s_messages[s_messageCount++] = m;
		}
		Unlock();
	}
	LeaveCriticalSection(&s_requests);
}

namespace
{
// ---- signing in ----
// True when that is settled: signed in, or no account here for good
bool SignIn()
{
	char name[accountNameSize];
	AccountName(name);
	const Part parts[] = {{s_public, publicSize}, {name, unsigned(strlen(name))}};
	unsigned status;
	EnterCriticalSection(&s_requests);
	const int size = Request(accountService, signIn, parts, 2, status);
	char message[96] = "T6 Demonware: signed in to the online server as ";
	if (size > 8 && unsigned(size) - 8 < sizeof(message) - strlen(message) - 2)
	{
		char *end = message + strlen(message);
		memcpy(end, s_buffer + 8, unsigned(size) - 8);
		strcpy(end + size - 8, "\n");
	}
	LeaveCriticalSection(&s_requests);
	if (size > 8)
	{
		LocalDemonware_Trace(message);
		_InterlockedExchange(&s_state, SignedIn);
		return true;
	}
	if (status != 403 && status != 400 && status != 404)
		return false;
	LocalDemonware_Trace(status == 403 ? "T6 Demonware: this account has another key on the online server\n"
	                                   : "T6 Demonware: the online server has no accounts\n");
	_InterlockedExchange(&s_state, NoAccount);
	return true;
}

}  // namespace

// The key, signing in, and the two files the server reads. False when there is no account to go on with.
bool OnlineAccount_SignIn()
{
	if (!AccountUserId() || !LoadKey() || !LoadDevice())
	{
		LocalDemonware_Trace("T6 Demonware: the account's key couldn't be read or made\n");
		_InterlockedExchange(&s_state, NoAccount);
		return false;
	}
	while (!SignIn())
		Sleep(30 * 1000);
	if (s_state != SignedIn)
		return false;
	Exchange("leaderboards");
	Exchange("publicprofile");
	return true;
}

namespace
{
DWORD WINAPI Worker(void *)
{
	if (!OnlineAccount_SignIn())
		return 0;
	constexpr DWORD pause[] = {500, 100, 30 * 1000};  // by what became of the last
	for (;;)
	{
		if (_InterlockedExchange(&s_friendsWanted, 0))
			OnlineAccount_AskFriends();
		if (GetTickCount64() - s_messagesAsked >= messagesEveryMs)
		{
			OnlineAccount_AskMessages();
			s_messagesAsked = GetTickCount64();
		}
		Sleep(pause[SendFile(nullptr)]);
	}
}

// Signed in, or -1 when there is no server or account; a game that has just started may wait for it
bool Ready(bool wait)
{
	if (!OnlineService_Start())
		return false;
	for (int i = 0; wait && s_state == Starting && i < 500; ++i)
		Sleep(10);
	return s_state == SignedIn;
}
}  // namespace

void OnlineAccount_Register() { online_friends = _Dvar_RegisterString("online_friends", "*", DVAR_ARCHIVE); }

int OnlineAccount_Friends(OnlineFriend *out, int capacity)
{
	if (!OnlineService_Active() || s_state != SignedIn)
		return -1;
	const u64 now = GetTickCount64();
	if (!s_friendsAsked || now - s_friendsAsked >= friendsEveryMs)
	{
		s_friendsAsked = now;
		_InterlockedExchange(&s_friendsWanted, 1);
	}
	Lock();
	int count = s_friendCount;
	s_friendCount = -1;
	if (count > capacity)
		count = capacity;
	if (count > 0)
		memcpy(out, s_friends, count * sizeof(*out));
	Unlock();
	return count;
}

void OnlineAccount_Start()
{
	InitializeCriticalSection(&s_requests);
	s_buffer = static_cast<u8 *>(Allocate(largest));
	const HANDLE thread = s_buffer ? CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr) : nullptr;
	if (thread)
		CloseHandle(thread);
	else
		s_state = NoAccount;
}

namespace LocalService
{
bool TakePlayerMessage(PlayerMessage &message)
{
	if (s_state != SignedIn)
		return false;
	Lock();
	const bool any = s_messageCount != 0;
	if (any)
	{
		message = s_messages[0];
		memmove(s_messages, s_messages + 1, --s_messageCount * sizeof(*s_messages));
	}
	Unlock();
	return any;
}

bool AccountTask(u8 service, u8 task, const u8 *p, unsigned n, core::Reply &r)
{
	if (!Ready(false))
		return false;
	const Part part{p, n};
	unsigned status;
	EnterCriticalSection(&s_requests);
	const int size = Request(service, task, &part, 1, status);
	if (size >= 8)
	{
		r.status = core::U32(s_buffer);
		r.count = core::U32(s_buffer + 4);
		r.results.Bytes(s_buffer + 8, unsigned(size) - 8);
	}
	LeaveCriticalSection(&s_requests);
	return size >= 8;
}

void OnlineFileChanged(const char *folder, const char *name, u8 visibility)
{
	char full[nameSize];
	if (s_state != NoAccount && FileName(folder, name, full))
		Wait(full, visibility);  // (the game may read its files before it asks for the server)
}

void OnlineFileFlush(const char *folder, const char *name)
{
	char full[nameSize];
	if (Ready(false) && FileName(folder, name, full))
		SendFile(full);
}

int OnlineFileFetch(u64 owner, const char *folder, const char *name, u8 *out, unsigned capacity)
{
	char full[nameSize];
	return Ready(!owner) && FileName(folder, name, full) ? Fetch(owner, full, out, capacity) : -1;
}
}  // namespace LocalService
#endif
