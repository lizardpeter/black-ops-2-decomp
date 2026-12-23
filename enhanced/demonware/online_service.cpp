// enhanced/demonware/online_service.cpp (P0161; Store MP and ZM): the online server.
//
// The game's Demonware service runs inside the game and knows one player. What needs others goes on from it to a server
// of ours (server/, in Rust; docs/online-server.md), one HTTP request a task: the lobbies players have open, so far.
// Players' games then connect to each other with the game's own code, which encrypts with the key in the lobby's session.
//
// online_server names the server (t6_enhanced.cfg keeps it). Empty, the default, there is none, and everything is as
// without one. A server that doesn't answer when the game starts its networking counts as none until the next start.
// It can be plain HTTP for a server at home; over the internet it should be HTTPS, since a session's key goes through it.
#ifdef T6_STORE
#include "enhanced/online_service.h"
#include "enhanced/local_demonware.h"
#include "enhanced/local_service.h"
#include "enhanced/local_service_core.h"

#include "universal/dvar.h"

#include <windows.h>

#include <string.h>

const dvar_t *_Dvar_RegisterString(const char *dvarName, const char *value, unsigned int flags);

typedef void *HINTERNET;
extern "C"
{
__declspec(dllimport) HINTERNET WINAPI WinHttpOpen(const wchar_t *, DWORD, const wchar_t *, const wchar_t *, DWORD);
__declspec(dllimport) BOOL WINAPI WinHttpSetTimeouts(HINTERNET, int, int, int, int);
__declspec(dllimport) HINTERNET WINAPI WinHttpConnect(HINTERNET, const wchar_t *, unsigned short, DWORD);
__declspec(dllimport) HINTERNET WINAPI WinHttpOpenRequest(HINTERNET, const wchar_t *, const wchar_t *, const wchar_t *,
                                                          const wchar_t *, const wchar_t **, DWORD);
__declspec(dllimport) BOOL WINAPI WinHttpSendRequest(HINTERNET, const wchar_t *, DWORD, void *, DWORD, DWORD,
                                                     __UINTPTR_TYPE__);
__declspec(dllimport) BOOL WINAPI WinHttpReceiveResponse(HINTERNET, void *);
__declspec(dllimport) BOOL WINAPI WinHttpQueryHeaders(HINTERNET, DWORD, const wchar_t *, void *, DWORD *, DWORD *);
__declspec(dllimport) BOOL WINAPI WinHttpReadData(HINTERNET, void *, DWORD, DWORD *);
__declspec(dllimport) BOOL WINAPI WinHttpCloseHandle(HINTERNET);
}

namespace
{
#ifdef T6_STORE_ZM
constexpr unsigned title = 2410;
#else
constexpr unsigned title = 2405;
#endif
constexpr unsigned tokenSize = 16, headerSize = 4 + 4 + tokenSize + 2;
constexpr int timeoutMs = 3000;

const dvar_t *online_server;
HINTERNET s_connection;
bool s_secure;
u8 s_token[tokenSize];  // the server knows this process's sessions by it
enum : int { Unasked, None, Active };
int s_state;
unsigned s_address;

// "https://host:port/" taken apart. False when it isn't one.
bool ParseUrl(const char *url, wchar_t (&host)[256], unsigned short &port, bool &secure)
{
	secure = LocalService::core::StartsWith(url, "https://");
	if (!secure && !LocalService::core::StartsWith(url, "http://"))
		return false;
	url += secure ? 8 : 7;
	unsigned n = 0;
	for (; *url && *url != ':' && *url != '/'; ++url)
	{
		if (n == 255)
			return false;
		host[n++] = static_cast<unsigned char>(*url);
	}
	host[n] = 0;
	unsigned number = 0;
	if (*url == ':')
		while (*++url >= '0' && *url <= '9')
			if ((number = number * 10 + unsigned(*url - '0')) > 65535)
				return false;
	port = static_cast<unsigned short>(number ? number : secure ? 443 : 80);
	return n && (!*url || (*url == '/' && !url[1]));
}

bool Connect()
{
	wchar_t host[256];
	unsigned short port;
	if (!online_server || !ParseUrl(online_server->current.string, host, port, s_secure))
		return false;
	const HINTERNET session = WinHttpOpen(L"t6_enhanced", 0, nullptr, nullptr, 0);
	if (!session)
		return false;
	WinHttpSetTimeouts(session, timeoutMs, timeoutMs, timeoutMs, timeoutMs);
	s_connection = WinHttpConnect(session, host, port, 0);
	return s_connection && LocalService::Random(s_token, tokenSize);
}

// One request: the reply's size, or -1 when there is no reply with status 200 that fits
int Request(const wchar_t *path, const u8 *body, unsigned size, u8 *reply, unsigned capacity)
{
	constexpr DWORD flagSecure = 0x800000, bypassCache = 0x100;
	const HINTERNET request = WinHttpOpenRequest(s_connection, body ? L"POST" : L"GET", path, nullptr, nullptr, nullptr,
	                                             bypassCache | (s_secure ? flagSecure : 0));
	if (!request)
		return -1;
	int length = -1;
	DWORD status = 0, statusSize = sizeof(status);
	constexpr DWORD queryStatusCode = 19, queryAsNumber = 0x20000000;
	if (WinHttpSendRequest(request, nullptr, 0, const_cast<u8 *>(body), size, size, 0) &&
	    WinHttpReceiveResponse(request, nullptr) &&
	    WinHttpQueryHeaders(request, queryStatusCode | queryAsNumber, nullptr, &status, &statusSize, nullptr) &&
	    status == 200)
	{
		unsigned total = 0;
		DWORD read = 0;
		while (total < capacity && WinHttpReadData(request, reply + total, capacity - total, &read) && read)
			total += read, read = 0;
		if (total < capacity)
			length = int(total);
	}
	WinHttpCloseHandle(request);
	return length;
}
// "T6S1", the title, the token, the service and the task
void Header(u8 *out, u8 service, u8 task)
{
	memcpy(out, "T6S1", 4);
	memcpy(out + 4, &title, 4);
	memcpy(out + 8, s_token, tokenSize);
	out[8 + tokenSize] = service;
	out[9 + tokenSize] = task;
}

// The server forgets a game that says nothing for 100 seconds, and its lobby with it.
DWORD WINAPI Alive(void *)
{
	u8 header[headerSize], reply[8];
	Header(header, 0, 0);
	for (;;)
	{
		Sleep(30 * 1000);
		Request(L"/v1/alive", header, headerSize, reply, sizeof(reply));
	}
}
}  // namespace

void OnlineService_Register() { online_server = _Dvar_RegisterString("online_server", "", DVAR_ARCHIVE); }

bool OnlineService_Active() { return s_state == Active; }

// The game also asks when it only makes its networking object, before the settings are read: no server yet, and it asks
// again when it starts.
bool OnlineService_PublicAddress(unsigned &address)
{
	if (s_state == Unasked && online_server && *online_server->current.string)
	{
		u8 reply[8];
		const bool answered =
		    Connect() && Request(L"/v1/address", nullptr, 0, reply, sizeof(reply)) == sizeof(s_address);
		if (answered)
		{
			memcpy(&s_address, reply, sizeof(s_address));
			if (const HANDLE thread = CreateThread(nullptr, 0, Alive, nullptr, 0, nullptr))
				CloseHandle(thread);
		}
		LocalDemonware_Trace(answered ? "T6 Demonware: the online server answered\n"
		                              : "T6 Demonware: the online server didn't answer\n");
		s_state = answered ? Active : None;
	}
	address = s_address;
	return s_state == Active;
}

namespace LocalService
{
bool OnlineTask(u8 service, u8 task, const u8 *p, unsigned n, core::Reply &r)
{
	if (!OnlineService_Active())
		return false;
	constexpr unsigned largestTask = 4096;
	u8 *const buffer = n <= largestTask - headerSize ? static_cast<u8 *>(Allocate(frameLimit)) : nullptr;
	if (!buffer)
		return false;
	Header(buffer, service, task);
	memcpy(buffer + headerSize, p, n);
	const int size = Request(L"/v1/task", buffer, headerSize + n, buffer, frameLimit);
	if (size >= 8)
	{
		memcpy(&r.status, buffer, 4);
		memcpy(&r.count, buffer + 4, 4);
		r.results.Bytes(buffer + 8, unsigned(size) - 8);
	}
	Free(buffer);
	return size >= 8;
}
}  // namespace LocalService
#endif
