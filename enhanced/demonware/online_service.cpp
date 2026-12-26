// enhanced/demonware/online_service.cpp (P0167; Store MP and ZM): the online server.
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
#include "demonware/bd_platform_socket.h"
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
__declspec(dllimport) __UINTPTR_TYPE__ WINAPI socket(int, int, int);
__declspec(dllimport) int WINAPI setsockopt(__UINTPTR_TYPE__, int, int, const char *, int);
__declspec(dllimport) int WINAPI connect(__UINTPTR_TYPE__, const void *, int);
__declspec(dllimport) int WINAPI send(__UINTPTR_TYPE__, const char *, int, int);
__declspec(dllimport) int WINAPI recv(__UINTPTR_TYPE__, char *, int, int);
__declspec(dllimport) int WINAPI closesocket(__UINTPTR_TYPE__);
__declspec(dllimport) unsigned short WINAPI htons(unsigned short);
}

namespace
{
constexpr unsigned tokenSize = onlineTokenSize, headerSize = 4 + 4 + tokenSize + 2;
constexpr int timeoutMs = 3000;

const dvar_t *online_server;
HINTERNET s_connection;
bool s_secure;
enum : long { Unasked, Asking, None, Active };
volatile long s_state;
unsigned s_address;
// Where the server answers UDP. No port: it doesn't.
unsigned s_introducer;
unsigned short s_introducerPort;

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
	return s_connection && LocalService::Random(onlineToken, tokenSize);
}

int Request(const wchar_t *path, const u8 *body, unsigned size, u8 *reply, unsigned capacity)
{
	unsigned status;
	return OnlineService_Request(path, body, size, reply, capacity, status);
}
}  // namespace

u8 onlineToken[onlineTokenSize];

int OnlineService_Request(const wchar_t *path, const u8 *body, unsigned size, u8 *reply, unsigned capacity,
                          unsigned &httpStatus)
{
	httpStatus = 0;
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
	    (httpStatus = status) == 200)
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

namespace
{

// Whether the server's UDP side answers the question the game's networking will ask it (what is my address?). A network
// that lets no UDP through, or a server whose ports are closed, must not keep the game offline: it has the public
// address from the server's HTTP side then, and only players without a router in the way can connect to it.
bool IntroducerAnswers(unsigned address, unsigned short port)
{
	struct
	{
		unsigned short family, port;
		unsigned address;
		unsigned char padding[8];
	} const to{2, htons(port), address, {}};
	constexpr unsigned char question[] = {30, 2, 0};
	constexpr int solSocket = 0xffff, soRcvTimeo = 0x1006, tries = 4;
	const DWORD waitMs = 500;
	const auto s = socket(2, 2, 17);  // AF_INET, SOCK_DGRAM, IPPROTO_UDP
	if (s == ~static_cast<__UINTPTR_TYPE__>(0))
		return false;
	bool answered = false;
	setsockopt(s, solSocket, soRcvTimeo, reinterpret_cast<const char *>(&waitMs), sizeof(waitMs));
	if (!connect(s, &to, sizeof(to)))
		for (int i = 0; i < tries && !answered; ++i)
		{
			char reply[16];
			answered = send(s, reinterpret_cast<const char *>(question), sizeof(question), 0) == sizeof(question) &&
			           recv(s, reply, sizeof(reply), 0) == 9 && reply[0] == 31;
		}
	closesocket(s);
	return answered;
}

// The rest of the server's answer about addresses: its UDP port, and the name to reach that by when it isn't
// online_server's
void FindIntroducer(const u8 *reply, unsigned size)
{
	unsigned short port;
	char host[256];
	memcpy(&port, reply, sizeof(port));
	memcpy(host, reply + sizeof(port), size - sizeof(port));
	host[size - sizeof(port)] = 0;
	if (!*host)
	{
		const char *const from = online_server->current.string + (s_secure ? 8 : 7);  // after "https://" or "http://"
		unsigned n = 0;
		for (; n < sizeof(host) - 1 && from[n] && from[n] != ':' && from[n] != '/'; ++n)
			host[n] = from[n];
		host[n] = 0;
	}
	BdSocketAddress address{};
	if (!port || !BdGetHostByNameImpl(host, &address, 1))
		return;
	memcpy(&s_introducer, address.address, sizeof(s_introducer));
	if (IntroducerAnswers(s_introducer, port))
		s_introducerPort = port;
}

// "T6S1", the title, the token, the service and the task
void Header(u8 *out, u8 service, u8 task)
{
	memcpy(out, "T6S1", 4);
	memcpy(out + 4, &onlineTitle, 4);
	memcpy(out + 8, onlineToken, tokenSize);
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

void OnlineService_Register()
{
	online_server = _Dvar_RegisterString("online_server", "", DVAR_ARCHIVE);
	OnlineAccount_Register();
}

bool OnlineService_Active() { return s_state == Active; }

bool OnlineService_Introducer(unsigned &address, unsigned short &port)
{
	if (s_state != Active || !s_introducerPort)
		return false;
	address = s_introducer;
	port = s_introducerPort;
	return true;
}

// The game's networking asks for the address, and the local service for what the server keeps: whichever comes first
// finds out whether there is a server, and the other waits. Both also ask before the settings are read (the game when
// it only makes its networking object): no server yet, and they ask again.
bool OnlineService_Start()
{
	if (s_state >= None || !online_server || !*online_server->current.string)
		return s_state == Active;
	if (_InterlockedCompareExchange(&s_state, Asking, Unasked) != Unasked)
	{
		while (s_state == Asking)
			Sleep(1);
		return s_state == Active;
	}
	u8 reply[256];
	const int size = Connect() ? Request(L"/v1/address", nullptr, 0, reply, sizeof(reply)) : -1;
	const bool answered = size >= int(sizeof(s_address) + sizeof(s_introducerPort));
	if (answered)
	{
		memcpy(&s_address, reply, sizeof(s_address));
		FindIntroducer(reply + sizeof(s_address), unsigned(size) - sizeof(s_address));
		if (const HANDLE thread = CreateThread(nullptr, 0, Alive, nullptr, 0, nullptr))
			CloseHandle(thread);
		OnlineAccount_Start();
	}
	LocalDemonware_Trace(!answered          ? "T6 Demonware: the online server didn't answer\n"
	                     : s_introducerPort ? "T6 Demonware: the online server answered\n"
	                                        : "T6 Demonware: the online server answered, but not over UDP\n");
	_InterlockedExchange(&s_state, answered ? Active : None);
	return answered;
}

bool OnlineService_PublicAddress(unsigned &address)
{
	const bool active = OnlineService_Start();
	address = s_address;
	return active;
}

namespace LocalService
{
bool OnlineServer() { return OnlineService_Start(); }

int OnlineMotd(u8 *out, unsigned capacity)
{
	return OnlineService_Active() ? Request(onlineTitle == 2410 ? L"/v1/motd/zm" : L"/v1/motd/mp", nullptr, 0, out, capacity)
	                              : -1;
}

int OnlineMotdImage(const char *name, u8 *out, unsigned capacity)
{
	constexpr wchar_t folder[] = L"/v1/motd/image/";
	constexpr unsigned length = sizeof(folder) / sizeof(*folder) - 1;
	wchar_t path[length + 32];
	memcpy(path, folder, sizeof(folder));
	for (unsigned i = 0; i < 32; ++i)
		if (!(path[length + i] = static_cast<unsigned char>(name[i])))
			return OnlineService_Active() ? Request(path, nullptr, 0, out, capacity) : -1;
	return -1;
}

bool OnlineTask(u8 service, u8 task, const u8 *p, unsigned n, core::Reply &r)
{
	if (!OnlineService_Active())
		return false;
	constexpr unsigned largestTask = 8192;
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
