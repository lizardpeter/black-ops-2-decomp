// enhanced/demonware/local_service_win32.cpp: the local Demonware service's platform side (include/enhanced/
// local_service.h): Windows' CNG for Triple DES, HMAC-SHA1 and randomness (bcrypt.dll is one of the exe's imports),
// the client's own Tiger-based IV, the loopback TCP listener on the lobby port with one thread per connection, and
// the profile's files.
//
// The profile's files are kept in <game folder>\save\demonware\ (GdkSavePath's folder), one file each, written
// whole through a temporary file. A folder named publisher beside the exe, when there is one, serves the publisher
// files by name in place of the generated bundles.
#ifdef T6_STORE
#include "demonware/bd_reference.h"
#include "enhanced/live_offline_name.h"
#include "enhanced/local_demonware.h"
#include "enhanced/local_service.h"

#include <string.h>
#include <windows.h>

typedef void *BCRYPT_ALG_HANDLE;
typedef void *BCRYPT_HANDLE;
typedef long NTSTATUS;
extern "C" __declspec(dllimport) NTSTATUS WINAPI BCryptOpenAlgorithmProvider(BCRYPT_ALG_HANDLE *, const wchar_t *,
                                                                               const wchar_t *, unsigned long);
extern "C" __declspec(dllimport) NTSTATUS WINAPI BCryptSetProperty(BCRYPT_HANDLE, const wchar_t *, u8 *, unsigned long,
                                                                     unsigned long);
extern "C" __declspec(dllimport) NTSTATUS WINAPI BCryptGenerateSymmetricKey(BCRYPT_ALG_HANDLE, BCRYPT_HANDLE *, u8 *,
                                                                              unsigned long, const u8 *, unsigned long,
                                                                              unsigned long);
extern "C" __declspec(dllimport) NTSTATUS WINAPI BCryptEncrypt(BCRYPT_HANDLE, u8 *, unsigned long, void *, u8 *,
                                                                 unsigned long, u8 *, unsigned long, unsigned long *,
                                                                 unsigned long);
extern "C" __declspec(dllimport) NTSTATUS WINAPI BCryptDecrypt(BCRYPT_HANDLE, u8 *, unsigned long, void *, u8 *,
                                                                 unsigned long, u8 *, unsigned long, unsigned long *,
                                                                 unsigned long);
extern "C" __declspec(dllimport) NTSTATUS WINAPI BCryptDestroyKey(BCRYPT_HANDLE);
extern "C" __declspec(dllimport) NTSTATUS WINAPI BCryptCreateHash(BCRYPT_ALG_HANDLE, BCRYPT_HANDLE *, u8 *,
                                                                    unsigned long, const u8 *, unsigned long,
                                                                    unsigned long);
extern "C" __declspec(dllimport) NTSTATUS WINAPI BCryptHashData(BCRYPT_HANDLE, const u8 *, unsigned long,
                                                                  unsigned long);
extern "C" __declspec(dllimport) NTSTATUS WINAPI BCryptFinishHash(BCRYPT_HANDLE, u8 *, unsigned long, unsigned long);
extern "C" __declspec(dllimport) NTSTATUS WINAPI BCryptDestroyHash(BCRYPT_HANDLE);
extern "C" __declspec(dllimport) NTSTATUS WINAPI BCryptGenRandom(BCRYPT_ALG_HANDLE, u8 *, unsigned long,
                                                                   unsigned long);

typedef unsigned long long SOCKET;
constexpr SOCKET invalidSocket = ~0ull;
struct sockaddr_in4
{
	unsigned short family;
	unsigned short port;  // network order
	unsigned address;     // network order
	u8 zero[8];
};
extern "C" __declspec(dllimport) SOCKET WINAPI socket(int, int, int);
extern "C" __declspec(dllimport) int WINAPI bind(SOCKET, const void *, int);
extern "C" __declspec(dllimport) int WINAPI listen(SOCKET, int);
extern "C" __declspec(dllimport) SOCKET WINAPI accept(SOCKET, void *, int *);
extern "C" __declspec(dllimport) int WINAPI recv(SOCKET, char *, int, int);
extern "C" __declspec(dllimport) int WINAPI select(int, void *, void *, void *, const void *);
extern "C" __declspec(dllimport) int WINAPI send(SOCKET, const char *, int, int);
extern "C" __declspec(dllimport) int WINAPI setsockopt(SOCKET, int, int, const char *, int);
extern "C" __declspec(dllimport) int WINAPI closesocket(SOCKET);
extern "C" __declspec(dllimport) int WINAPI getsockname(SOCKET, void *, int *);

struct FileTime
{
	DWORD low, high;
};
constexpr DWORD genericRead = 0x80000000, openExisting = 3;
constexpr DWORD memCommit = 0x1000, memReserve = 0x2000, memRelease = 0x8000, pageReadWrite = 4;
WINBASEAPI int WINAPI GetUserGeoID(int geoClass);
WINBASEAPI int WINAPI GetGeoInfoW(int location, int geoType, wchar_t *data, int size, unsigned short language);
WINBASEAPI BOOL WINAPI ReadFile(HANDLE, void *, DWORD, DWORD *, void *);
WINBASEAPI DWORD WINAPI SetFilePointer(HANDLE, long, long *, DWORD);
WINBASEAPI void *WINAPI VirtualAlloc(void *, __SIZE_TYPE__, DWORD, DWORD);
WINBASEAPI BOOL WINAPI VirtualFree(void *, __SIZE_TYPE__, DWORD);
WINBASEAPI void WINAPI InitializeCriticalSection(LPCRITICAL_SECTION);
WINBASEAPI unsigned long long WINAPI GetTickCount64();
WINBASEAPI void WINAPI GetSystemTimeAsFileTime(FileTime *);
WINBASEAPI void WINAPI GetLocalTime(void *);
WINBASEAPI int WINAPI WideCharToMultiByte(UINT, DWORD, const wchar_t *, int, char *, int, const char *, BOOL *);
WINBASEAPI DWORD WINAPI GetFileAttributesW(const wchar_t *);
WINBASEAPI BOOL WINAPI DeleteFileW(const wchar_t *);
WINBASEAPI BOOL WINAPI CreateDirectoryW(const wchar_t *, void *);
WINBASEAPI DWORD WINAPI GetLastError();
WINBASEAPI BOOL WINAPI MoveFileExW(const wchar_t *, const wchar_t *, DWORD);
WINBASEAPI BOOL WINAPI GetFileSizeEx(HANDLE, LARGE_INTEGER *);
WINBASEAPI int WINAPI MultiByteToWideChar(UINT, DWORD, const char *, int, wchar_t *, int);
WINBASEAPI HANDLE WINAPI CreateThread(void *, __SIZE_TYPE__, DWORD(WINAPI *)(void *), void *, DWORD, DWORD *);
WINBASEAPI void WINAPI OutputDebugStringA(const char *);

// The client's own IV derivation: Tiger192 of the seed's four bytes (Store MP 14080E950, ZM 14080C490)
struct bdCryptoUtils
{
	static void calculateInitialVector(unsigned seed, unsigned char *iv);
};

extern "C" char t6_store_save_path[260];

namespace
{
CRITICAL_SECTION s_lock;
volatile long s_state;     // the lobby: 0 not started, 1 starting, 2 started
volatile long s_prepared;  // the service's state (lock, crypto, folders): the same, so the account can load early
BCRYPT_ALG_HANDLE s_des, s_hmac;
SOCKET s_listener = invalidSocket;
unsigned short s_lobbyPort;  // the listener's port (network order), 0 when it isn't listening
wchar_t s_profileDir[300], s_fileshareDir[300], s_publisherDir[300], s_accountPath[300], s_videosDir[300];
bool s_publisherFolder;

bool Utf16(const char *in, wchar_t *out, int capacity)
{
	return MultiByteToWideChar(65001, 0, in, -1, out, capacity) > 0;
}

// dir + name (as a file name when escaped: characters other than letters, digits, '.', '-' and '_' written %XX)
bool FilePath(const wchar_t *dir, const char *name, wchar_t *out, unsigned capacity, const wchar_t *suffix = L"",
              bool escape = true)
{
	unsigned n = 0;
	for (; dir[n] && n < capacity; ++n)
		out[n] = dir[n];
	static const char hex[] = "0123456789ABCDEF";
	for (const unsigned char *c = reinterpret_cast<const unsigned char *>(name); *c; ++c)
	{
		const bool plain = (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') ||
		                   *c == '-' || *c == '_' || (*c == '.' && c != reinterpret_cast<const unsigned char *>(name));
		if (n + 4 >= capacity)
			return false;
		if (plain || !escape)
			out[n++] = *c;
		else
			out[n++] = '%', out[n++] = hex[*c >> 4], out[n++] = hex[*c & 15];
	}
	for (; *suffix; ++suffix)
	{
		if (n + 1 >= capacity)
			return false;
		out[n++] = *suffix;
	}
	out[n] = 0;
	return true;
}

int ReadWholeFile(const wchar_t *path, u8 *out, unsigned capacity)
{
	const HANDLE file = CreateFileW(path, genericRead, FILE_SHARE_READ, nullptr, openExisting, FILE_ATTRIBUTE_NORMAL,
	                                nullptr);
	if (file == INVALID_HANDLE_VALUE)
		return GetLastError() == 2 || GetLastError() == 3 ? -1 : -2;  // not found: no file
	LARGE_INTEGER size;
	int result = -2;
	if (GetFileSizeEx(file, &size) && size.QuadPart <= capacity)
	{
		DWORD read = 0;
		if (ReadFile(file, out, DWORD(size.QuadPart), &read, nullptr) && read == size.QuadPart)
			result = int(read);
	}
	CloseHandle(file);
	return result;
}

bool EnsureDirectory(const wchar_t *path)
{
	if (CreateDirectoryW(path, nullptr))
		return true;
	const DWORD attributes = GetFileAttributesW(path);
	return attributes != 0xFFFFFFFFu && (attributes & 0x10);
}

void Directories()
{
	// the profile's files: <save folder>\demonware\ (the folder is made on the first write)
	wchar_t save[260];
	if (t6_store_save_path[0] && Utf16(t6_store_save_path, save, 260))
	{
		FilePath(save, "", s_profileDir, 300, L"\\demonware\\");
		// the fileshare's files: <save folder>\demonware\fileshare\ (enhanced/demonware/local_fileshare.cpp)
		FilePath(save, "", s_fileshareDir, 300, L"\\demonware\\fileshare\\");
		// the account: beside the profile's folder, where no name the client gives a file can reach
		FilePath(save, "", s_accountPath, 300, L"\\demonware-account");
		// the videos Theater renders, for the player
		FilePath(save, "", s_videosDir, 300, L"\\videos\\");
	}
	// publisher files: <exe folder>\publisher\, when it exists
	wchar_t exe[260];
	DWORD n = GetModuleFileNameW(nullptr, exe, 260);
	while (n && exe[n - 1] != '\\')
		--n;
	if (n && n < 240)
	{
		exe[n] = 0;
		FilePath(exe, "", s_publisherDir, 300, L"publisher");
		const DWORD attributes = GetFileAttributesW(s_publisherDir);
		s_publisherFolder = attributes != 0xFFFFFFFFu && (attributes & 0x10);
		FilePath(exe, "", s_publisherDir, 300, L"publisher\\");
	}
}

bool ReadExact(SOCKET s, u8 *p, unsigned n)
{
	while (n)
	{
		const int got = recv(s, reinterpret_cast<char *>(p), int(n), 0);
		if (got <= 0)
			return false;
		p += got, n -= unsigned(got);
	}
	return true;
}

bool SendAll(SOCKET s, const u8 *p, unsigned n)
{
	while (n)
	{
		const int sent = send(s, reinterpret_cast<const char *>(p), int(n), 0);
		if (sent <= 0)
			return false;
		p += sent, n -= unsigned(sent);
	}
	return true;
}

// A frame's length and contents (the length at most the client's advertised limit).
bool ReadFrame(SOCKET s, u8 *frame, unsigned &size)
{
	u8 length[4];
	if (!ReadExact(s, length, 4))
		return false;
	size = length[0] | length[1] << 8 | length[2] << 16 | unsigned(length[3]) << 24;
	return size <= LocalService::frameLimit && ReadExact(s, frame, size);
}

void Timeouts(SOCKET s, DWORD receiveMs)
{
	constexpr int solSocket = 0xFFFF, soSndTimeo = 0x1005, soRcvTimeo = 0x1006;
	const DWORD sendMs = 5000;
	setsockopt(s, solSocket, soRcvTimeo, reinterpret_cast<const char *>(&receiveMs), sizeof(receiveMs));
	setsockopt(s, solSocket, soSndTimeo, reinterpret_cast<const char *>(&sendMs), sizeof(sendMs));
}

// Whether something can be read, or the client is gone, within a quarter of a second: 1 or 0, and -1 for an error
int Readable(SOCKET s)
{
	struct
	{
		unsigned count;
		SOCKET sockets[1];
	} set{1, {s}};
	const struct
	{
		long seconds, microseconds;
	} wait{0, 250 * 1000};
	return select(0, &set, nullptr, nullptr, &wait);
}

DWORD WINAPI Connection(void *argument)
{
	const SOCKET s = SOCKET(argument);
	u8 *frame = static_cast<u8 *>(LocalService::Allocate(2 * (LocalService::frameLimit + 8)));
	if (frame)
	{
		u8 *reply = frame + LocalService::frameLimit + 8;
		LocalService::Session session;
		u8 hello[8], ack[15];
		unsigned size;
		// five seconds for the handshake; then none, since the client pauses lobby traffic while a map loads
		Timeouts(s, 5000);
		if (ReadExact(s, hello, 8) && ReadFrame(s, frame, size) &&
		    LocalService::Handshake(hello, frame, size, session, ack) && SendAll(s, ack, sizeof(ack)))
		{
			LocalDemonware_Trace("T6 Demonware: lobby connection authenticated\n");
			Timeouts(s, 0);
			for (;;)
			{
				const int waits = Readable(s);
				if (waits < 0 || (waits && !ReadFrame(s, frame, size)))
					break;
				// nothing asked for the moment: what others have sent the player
				const int n = waits ? LocalService::HandleFrame(session, frame, size, reply)
				                    : LocalService::PushFrame(session, reply);
				if (n < 0 || (n > 0 && !SendAll(s, reply, unsigned(n))))
					break;
			}
		}
		LocalService::Free(frame);
	}
	closesocket(s);
	return 0;
}

DWORD WINAPI Listener(void *)
{
	for (;;)
	{
		const SOCKET client = accept(s_listener, nullptr, nullptr);
		if (client == invalidSocket)
			continue;
		const HANDLE thread = CreateThread(nullptr, 0, Connection, reinterpret_cast<void *>(client), 0, nullptr);
		if (thread)
			CloseHandle(thread);
		else
			closesocket(client);
	}
}
}  // namespace

// The service's own state: the lock, CNG's algorithms and the folders. The account needs it at the runtime's
// initialisation, before the game has started Winsock, so it comes apart from the lobby.
static void Prepare()
{
	if (s_prepared == 2 || _InterlockedCompareExchange(&s_prepared, 1, 0) != 0)
	{
		while (s_prepared != 2)
			Sleep(0);
		return;
	}
	InitializeCriticalSection(&s_lock);
	BCryptOpenAlgorithmProvider(&s_des, L"3DES", nullptr, 0);
	if (s_des)
		BCryptSetProperty(s_des, L"ChainingMode", reinterpret_cast<u8 *>(const_cast<wchar_t *>(L"ChainingModeCBC")),
		                  sizeof(L"ChainingModeCBC"), 0);
	constexpr unsigned long hmacFlag = 8;  // BCRYPT_ALG_HANDLE_HMAC_FLAG
	BCryptOpenAlgorithmProvider(&s_hmac, L"SHA1", nullptr, hmacFlag);
	Directories();
	_InterlockedExchange(&s_prepared, 2);
}

void LocalDemonware_Start()
{
	if (s_state == 2 || _InterlockedCompareExchange(&s_state, 1, 0) != 0)
	{
		while (s_state != 2)
			Sleep(0);
		return;
	}
	Prepare();

	// the lobby, on a loopback port of its own (the game still asks for 3074: BdConnectStream redirects it), so
	// nothing else on the machine using 3074 gets in the way
	s_listener = socket(2, 1, 6);  // AF_INET, SOCK_STREAM, IPPROTO_TCP
	sockaddr_in4 at = {2, 0, demonwareLoopback, {}};
	int size = sizeof(at);
	HANDLE thread = nullptr;
	if (s_listener != invalidSocket && !bind(s_listener, &at, sizeof(at)) && !listen(s_listener, 8) &&
	    !getsockname(s_listener, &at, &size))
		thread = CreateThread(nullptr, 0, Listener, nullptr, 0, nullptr);
	if (thread)
	{
		CloseHandle(thread);
		s_lobbyPort = at.port;
		LocalDemonware_Trace("T6 Demonware: lobby listening on loopback\n");
	}
	else
	{
		if (s_listener != invalidSocket)
			closesocket(s_listener);
		s_listener = invalidSocket;
		OutputDebugStringA("T6 Demonware: the lobby could not listen on loopback\n");
	}
	_InterlockedExchange(&s_state, 2);
}

const char *LocalDemonware_VideosFolder()
{
	static char folder[3 * 300];  // (the account has had the folders made up since the runtime's initialisation)
	if (!folder[0] && s_videosDir[0])
		WideCharToMultiByte(65001, 0, s_videosDir, -1, folder, sizeof(folder), nullptr, nullptr);
	return folder;
}

unsigned short LocalDemonware_LobbyPort()
{
	LocalDemonware_Start();
	return s_lobbyPort;
}

namespace
{
// The native WinHTTP response object (bdHTTPResponseWinHTTP, made by BdConstructWinHttpResponse) the auth pump and
// the content streaming HTTP wrapper read
// bdUploadInterceptor: the next piece of a streamed upload, given the bytes sent so far. 0 ends it.
struct UploadInterceptor
{
	virtual void destroy(unsigned) = 0;
	virtual unsigned handleUpload(void *data, unsigned size, unsigned sent) = 0;
};
constexpr unsigned uploadPause = 0x10000001;  // nothing to send yet

// bdDownloadInterceptor: takes the next piece of a streamed download; 0 gives it up
struct DownloadInterceptor
{
	virtual void destroy(unsigned) = 0;
	virtual unsigned unknown() = 0;
	virtual unsigned handleDownload(void *data, unsigned size) = 0;
};

struct AuthRequest
{
	unsigned char prefix[0x14];
	DWORD status;
	volatile unsigned char error;  // set when the client gives the request up
	unsigned char beforeDownload[7];
	char *download;
	DWORD downloadCapacity;
	unsigned char padding[4];
	void *upload;
	DWORD uploadLength;
	unsigned char beforeInterceptor[4];
	DownloadInterceptor *downloadInterceptor;  // a streamed download's
	UploadInterceptor *interceptor;            // a streamed upload's
	unsigned char beforeDownloadLength[0x60 - 0x50];
	DWORD downloadLength;
	DWORD sentLength;
	unsigned char beforeState[0x7c - 0x68];
	volatile long state;  // 0 ready, 1 pending, 2 failed, 3 done
	unsigned char beforeUrl[0x88 - 0x80];
	wchar_t url[0x810];  // as WinHttpCrackUrl takes it (BdBeginWinHttpRequest)
	unsigned char beforeHeaders[0x20d0 - 0x10a8];
	wchar_t headers[0x4000];  // as WinHttpAddRequestHeaders takes them
};
static_assert(__builtin_offsetof(AuthRequest, download) == 0x20, "AuthRequest");
static_assert(__builtin_offsetof(AuthRequest, url) == 0x88, "AuthRequest");
static_assert(__builtin_offsetof(AuthRequest, upload) == 0x30, "AuthRequest");
static_assert(__builtin_offsetof(AuthRequest, interceptor) == 0x48, "AuthRequest");
static_assert(__builtin_offsetof(AuthRequest, headers) == 0x20d0, "AuthRequest");
static_assert(__builtin_offsetof(AuthRequest, sentLength) == 0x64, "AuthRequest");
static_assert(__builtin_offsetof(AuthRequest, state) == 0x7c, "AuthRequest");
static_assert(__builtin_offsetof(AuthRequest, downloadLength) == 0x60, "AuthRequest");
}  // namespace

bool LocalDemonware_AnswerAuth(void *request, unsigned titleId)
{
	LocalDemonware_Start();
	auto &auth = *static_cast<AuthRequest *>(request);
	if (!auth.upload || !auth.uploadLength || !auth.download || auth.downloadCapacity < 2)
		return false;
	// the request is the one BdHandleGdkAuthTask formed ({"auth_task":44,"iv_seed":0,"title_id":<title>})
	const unsigned length = LocalService::AnswerAuth(titleId, 0, auth.download, auth.downloadCapacity);
	if (!length)
		return false;
	auth.status = 200;
	auth.sentLength = auth.uploadLength;
	auth.downloadLength = length;
	return true;
}

namespace
{
// The request's URL, when it is one of the service's
bool ServiceUrl(const AuthRequest &http, char (&url)[0x810])
{
	unsigned i = 0;
	for (; i + 1 < sizeof(url) && http.url[i]; ++i)
	{
		if (http.url[i] > 0x7E)
			return false;  // not one of the service's (they are plain ASCII)
		url[i] = char(http.url[i]);
	}
	url[i] = 0;
	for (unsigned k = 0; k + 1 < sizeof(LocalService::fileshareUrl); ++k)
		if (url[k] != LocalService::fileshareUrl[k])
			return false;
	return true;
}

// The Destination header of an HTTP COPY ("Destination: <url>")
bool Destination(const AuthRequest &http, char (&url)[0x810])
{
	static const char key[] = "Destination:";
	for (unsigned i = 0; i < 0x4000 && http.headers[i]; ++i)
	{
		unsigned k = 0;
		while (key[k] && i + k < 0x4000 && http.headers[i + k] == wchar_t(key[k]))
			++k;
		if (key[k])
			continue;
		for (i += k; i < 0x4000 && http.headers[i] == ' '; ++i)
			;
		unsigned n = 0;
		for (; i < 0x4000 && n + 1 < sizeof(url) && http.headers[i] > ' ' && http.headers[i] < 0x7F; ++i)
			url[n++] = char(http.headers[i]);
		url[n] = 0;
		return true;
	}
	return false;
}

struct Stream
{
	AuthRequest *http;
	void (*complete)(void *, unsigned);
	char url[0x810];
	unsigned begin, end;  // the range asked for, end included
	u8 piece[0x1000];     // as the client's own worker moves them
};

// The Range header ("bytes=<first>-<last>" or "bytes=<first>-"), or the whole file
bool Range(const AuthRequest &http, unsigned &begin, unsigned &end)
{
	begin = 0, end = ~0u;
	static const char key[] = "bytes=";
	for (unsigned i = 0; i < 0x4000 && http.headers[i]; ++i)
	{
		unsigned k = 0;
		while (key[k] && i + k < 0x4000 && http.headers[i + k] == wchar_t(key[k]))
			++k;
		if (key[k])
			continue;
		unsigned *const out[2] = {&begin, &end};
		const wchar_t *c = http.headers + i + k;
		for (int part = 0; part < 2; ++part)
		{
			u64 value = 0;
			const wchar_t *const first = c;
			for (; *c >= '0' && *c <= '9' && value < 0x80000000u; ++c)
				value = value * 10 + unsigned(*c - '0');
			if (c != first)
				*out[part] = unsigned(value);
			if (*c++ != '-')
				break;
		}
		return true;
	}
	return false;
}

// Does what the client's HTTP worker does on each write (140877740), with the local service at the other end
DWORD WINAPI StreamUpload(void *argument)
{
	Stream *stream = static_cast<Stream *>(argument);
	AuthRequest &http = *stream->http;
	bool ok = true, done = false;
	while (ok && !done && !http.error && http.state == 1)
	{
		const unsigned size = http.interceptor->handleUpload(stream->piece, sizeof(stream->piece), http.sentLength);
		if (size == uploadPause)
		{
			Sleep(10);
			continue;
		}
		done = size == 0;
		ok = size <= sizeof(stream->piece) &&
		     LocalService::FilmUpload(stream->url, stream->piece, size, http.sentLength + size, done);
		if (ok)
			http.sentLength += size;
	}
	if (!done)
		LocalService::FilmUpload(stream->url, stream->piece, 0, 0, true);  // given up: not kept
	LocalDemonware_Trace(ok && done ? "T6 Demonware: a film was received\n" : "T6 Demonware: a film was given up\n");
	http.status = ok && done ? 200 : 0;
	stream->complete(&http, ok && done ? 0 : 0x80072efeu);  // ERROR_WINHTTP_CONNECTION_ERROR
	reinterpret_cast<BdReferencable &>(http).release();
	LocalService::Free(stream);
	return 0;
}

// Downloads to the client's callback, piece by piece, as its worker does on each read (140875AE6)
DWORD WINAPI StreamDownload(void *argument)
{
	Stream *stream = static_cast<Stream *>(argument);
	AuthRequest &http = *stream->http;
	unsigned offset = stream->begin, size, total = 0, status = 200;
	while (status == 200 && offset <= stream->end && !http.error && http.state == 1)
	{
		const unsigned left = stream->end - offset, most = sizeof(stream->piece);
		status = LocalService::FileshareRead(stream->url, offset, stream->piece, left < most ? left + 1 : most, size, total);
		if (status != 200)
			break;
		http.downloadLength += size;
		if (!http.downloadInterceptor->handleDownload(stream->piece, size))
			status = 500;
		offset += size;
		if (offset >= total)
			break;
	}
	const bool ok = status == 200 && !http.error && http.state == 1;
	http.status = ok && (stream->begin || offset < total) ? 206 : status;
	stream->complete(&http, ok ? 0 : 0x80072efeu);  // ERROR_WINHTTP_CONNECTION_ERROR
	reinterpret_cast<BdReferencable &>(http).release();
	LocalService::Free(stream);
	return 0;
}
}  // namespace

bool LocalDemonware_Stream(void *request, void (*complete)(void *, unsigned))
{
	auto &http = *static_cast<AuthRequest *>(request);
	char url[0x810];
	if ((!http.interceptor && !http.downloadInterceptor) || !ServiceUrl(http, url))
		return false;
	auto *stream = static_cast<Stream *>(LocalService::Allocate(sizeof(Stream)));
	if (!stream)
		return false;
	stream->http = &http;
	stream->complete = complete;
	memcpy(stream->url, url, sizeof(url));
	Range(http, stream->begin, stream->end);
	_InterlockedExchange(&http.state, 1);
	const HANDLE thread = CreateThread(nullptr, 0, http.interceptor ? StreamUpload : StreamDownload, stream, 0, nullptr);
	if (!thread)
	{
		_InterlockedExchange(&http.state, 0);
		LocalService::Free(stream);
		return false;
	}
	CloseHandle(thread);
	return true;
}

bool LocalDemonware_AnswerHttp(void *request)
{
	auto &http = *static_cast<AuthRequest *>(request);
	char url[0x810];
	if (!ServiceUrl(http, url))
		return false;
	LocalDemonware_Start();
	char destination[0x810];
	if (Destination(http, destination))
	{
		http.status = LocalService::FileshareCopy(url, destination);
		return true;
	}
	unsigned length = 0, begin, end;
	if (Range(http, begin, end) && http.download)
	{
		unsigned total;
		const unsigned size = end - begin < http.downloadCapacity ? end - begin + 1 : http.downloadCapacity;
		http.status = LocalService::FileshareRead(url, begin, reinterpret_cast<u8 *>(http.download), size, length, total);
		if (http.status == 200)
			http.status = 206;
		http.downloadLength = length;
		return true;
	}
	const unsigned status =
		LocalService::FileshareHttp(url, static_cast<const u8 *>(http.upload), http.upload ? http.uploadLength : 0,
		                            reinterpret_cast<u8 *>(http.download), http.download ? http.downloadCapacity : 0,
		                            length);
	http.status = status;
	http.sentLength = http.upload ? http.uploadLength : 0;
	http.downloadLength = length;
	return status != 0;
}

unsigned long long LocalDemonware_AccountUserId()
{
	Prepare();
	return LocalService::AccountUserId();
}

namespace LocalService
{
void AccountName(char out[accountNameSize]) { OfflinePlayerName_Copy(out, accountNameSize); }
bool TripleDesCbc(bool encrypt, const u8 key[keySize], const u8 iv[8], u8 *data, unsigned size)
{
	BCRYPT_HANDLE k = nullptr;
	if (!s_des || BCryptGenerateSymmetricKey(s_des, &k, nullptr, 0, key, keySize, 0) < 0)
		return false;
	u8 chain[8];
	memcpy(chain, iv, 8);
	unsigned long done = 0;
	const NTSTATUS status = encrypt ? BCryptEncrypt(k, data, size, nullptr, chain, 8, data, size, &done, 0)
	                                : BCryptDecrypt(k, data, size, nullptr, chain, 8, data, size, &done, 0);
	BCryptDestroyKey(k);
	return status >= 0 && done == size;
}

bool HmacSha1(const u8 *key, unsigned keyLength, const u8 *data, unsigned size, u8 out[20])
{
	BCRYPT_HANDLE h = nullptr;
	if (!s_hmac || BCryptCreateHash(s_hmac, &h, nullptr, 0, key, keyLength, 0) < 0)
		return false;
	const bool ok = BCryptHashData(h, data, size, 0) >= 0 && BCryptFinishHash(h, out, 20, 0) >= 0;
	BCryptDestroyHash(h);
	return ok;
}

void InitialVector(unsigned seed, u8 iv[24]) { bdCryptoUtils::calculateInitialVector(seed, iv); }

bool Random(u8 *out, unsigned size)
{
	constexpr unsigned long systemRng = 2;  // BCRYPT_USE_SYSTEM_PREFERRED_RNG
	return BCryptGenRandom(nullptr, out, size, systemRng) >= 0;
}

u64 UnixTime()
{
	FileTime t;
	GetSystemTimeAsFileTime(&t);
	return ((u64(t.high) << 32 | t.low) - 116444736000000000ull) / 10000000;
}

u64 MonotonicMs() { return GetTickCount64(); }
void Lock() { EnterCriticalSection(&s_lock); }
void Unlock() { LeaveCriticalSection(&s_lock); }
void *Allocate(unsigned size) { return VirtualAlloc(nullptr, size, memCommit | memReserve, pageReadWrite); }
void Free(void *p)
{
	if (p)
		VirtualFree(p, 0, memRelease);
}
void Trace(const char *event) { LocalDemonware_Trace(event); }

int ReadProfileFile(const char *name, u8 *out, unsigned capacity)
{
	wchar_t path[600];
	if (!s_profileDir[0] || !FilePath(s_profileDir, name, path, 600))
		return -1;
	const int size = ReadWholeFile(path, out, capacity);
	return size < 0 ? -1 : size;
}

bool WriteProfileFile(const char *name, const u8 *data, unsigned size)
{
	wchar_t path[600], temporary[600];
	if (!s_profileDir[0] || !EnsureDirectory(s_profileDir) || !FilePath(s_profileDir, name, path, 600) ||
	    !FilePath(s_profileDir, name, temporary, 600, L".tmp"))
		return false;
	const HANDLE file = CreateFileW(temporary, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE)
		return false;
	DWORD written = 0;
	const bool ok = (!size || WriteFile(file, data, size, &written, nullptr)) && written == size;
	CloseHandle(file);
	constexpr DWORD replaceExisting = 1, writeThrough = 8;
	return ok && MoveFileExW(temporary, path, replaceExisting | writeThrough);
}

int ReadFileshareFile(const char *name, u8 *out, unsigned capacity)
{
	wchar_t path[600];
	if (!s_fileshareDir[0] || !FilePath(s_fileshareDir, name, path, 600))
		return -1;
	const int size = ReadWholeFile(path, out, capacity);
	return size < 0 ? -1 : size;
}

int ReadFileshareFilePart(const char *name, unsigned offset, u8 *out, unsigned size)
{
	wchar_t path[600];
	if (!s_fileshareDir[0] || !FilePath(s_fileshareDir, name, path, 600))
		return -1;
	const HANDLE file = CreateFileW(path, genericRead, FILE_SHARE_READ, nullptr, openExisting, FILE_ATTRIBUTE_NORMAL,
	                                nullptr);
	if (file == INVALID_HANDLE_VALUE)
		return -1;
	DWORD read = 0;
	const bool ok = SetFilePointer(file, long(offset), nullptr, 0) == offset && ReadFile(file, out, size, &read, nullptr);
	CloseHandle(file);
	return ok ? int(read) : -1;
}

bool WriteFileshareFile(const char *name, const u8 *data, unsigned size)
{
	wchar_t path[600], temporary[600];
	if (!s_fileshareDir[0] || !EnsureDirectory(s_profileDir) || !EnsureDirectory(s_fileshareDir) ||
	    !FilePath(s_fileshareDir, name, path, 600) || !FilePath(s_fileshareDir, name, temporary, 600, L".tmp"))
		return false;
	const HANDLE file = CreateFileW(temporary, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE)
		return false;
	DWORD written = 0;
	const bool ok = (!size || WriteFile(file, data, size, &written, nullptr)) && written == size;
	CloseHandle(file);
	constexpr DWORD replaceExisting = 1, writeThrough = 8;
	return ok && MoveFileExW(temporary, path, replaceExisting | writeThrough);
}

bool AppendFileshareFile(const char *name, const u8 *data, unsigned size, bool first)
{
	wchar_t path[600];
	if (!s_fileshareDir[0] || !EnsureDirectory(s_profileDir) || !EnsureDirectory(s_fileshareDir) ||
	    !FilePath(s_fileshareDir, name, path, 600))
		return false;
	constexpr DWORD appendData = 4, openAlways = 4;  // FILE_APPEND_DATA, OPEN_ALWAYS
	const HANDLE file = CreateFileW(path, first ? GENERIC_WRITE : appendData, 0, nullptr,
	                                first ? CREATE_ALWAYS : openAlways, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE)
		return false;
	DWORD written = 0;
	const bool ok = WriteFile(file, data, size, &written, nullptr) && written == size;
	CloseHandle(file);
	return ok;
}

bool DeleteFileshareFile(const char *name)
{
	wchar_t path[600];
	return s_fileshareDir[0] && FilePath(s_fileshareDir, name, path, 600) && DeleteFileW(path);
}

bool RenameFileshareFile(const char *name, const char *to)
{
	wchar_t path[600], target[600];
	constexpr DWORD replaceExisting = 1, writeThrough = 8;
	return s_fileshareDir[0] && FilePath(s_fileshareDir, name, path, 600) &&
	       FilePath(s_fileshareDir, to, target, 600) && MoveFileExW(path, target, replaceExisting | writeThrough);
}

bool KeepVideo(const char *name, const char *title)
{
	struct SystemTime
	{
		unsigned short year, month, dayOfWeek, day, hour, minute, second, milliseconds;
	} now;
	GetLocalTime(&now);
	wchar_t path[600];
	if (!s_videosDir[0] || !EnsureDirectory(s_videosDir) || !FilePath(s_fileshareDir, name, path, 600))
		return false;
	// "<title> 2026-12-22 14.28.05.webm"
	char file[100];
	unsigned n = 0;
	for (; title[n] && n < 64; ++n)
		file[n] = title[n];
	const auto number = [&](char before, unsigned value, unsigned digits) {
		file[n++] = before;
		for (unsigned i = digits; i--; value /= 10)
			file[n + i] = char('0' + value % 10);
		n += digits;
	};
	number(' ', now.year, 4), number('-', now.month, 2), number('-', now.day, 2);
	number(' ', now.hour, 2), number('.', now.minute, 2), number('.', now.second, 2);
	file[n] = 0;
	wchar_t target[600];
	constexpr DWORD copyAllowed = 2, writeThrough = 8;
	return FilePath(s_videosDir, file, target, 600, L".webm", false) && MoveFileExW(path, target, copyAllowed | writeThrough);
}

int ReadAccountFile(u8 *out, unsigned capacity)
{
	if (!s_accountPath[0])
		return -1;
	const int size = ReadWholeFile(s_accountPath, out, capacity);
	return size < 0 ? -1 : size;
}

int ReadIdentityFile(const char *name, u8 *out, unsigned capacity)
{
	wchar_t path[330];
	if (!s_accountPath[0] || !FilePath(s_accountPath, name, path, 330))
		return -1;
	const int size = ReadWholeFile(path, out, capacity);
	return size < 0 ? -1 : size;
}

bool WriteIdentityFile(const char *name, const u8 *data, unsigned size)
{
	wchar_t path[330];
	if (!s_accountPath[0] || !FilePath(s_accountPath, name, path, 330))
		return false;
	const HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE)
		return false;
	DWORD written = 0;
	const bool ok = WriteFile(file, data, size, &written, nullptr) && written == size;
	CloseHandle(file);
	return ok;
}

bool WriteAccountFile(const u8 *data, unsigned size)
{
	wchar_t temporary[310];
	if (!s_accountPath[0] || !FilePath(s_accountPath, "", temporary, 310, L".tmp", false))
		return false;
	const HANDLE file = CreateFileW(temporary, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE)
		return false;
	DWORD written = 0;
	const bool ok = WriteFile(file, data, size, &written, nullptr) && written == size;
	CloseHandle(file);
	constexpr DWORD replaceExisting = 1, writeThrough = 8;
	return ok && MoveFileExW(temporary, s_accountPath, replaceExisting | writeThrough);
}

bool HasPublisherFolder() { return s_publisherFolder; }

int ReadPublisherFile(const char *name, u8 *out, unsigned capacity)
{
	wchar_t path[600];
	// (the name is already a plain local file name: LocalFileName in local_service.cpp)
	if (!FilePath(s_publisherDir, name, path, 600, L"", false))
		return -1;
	return ReadWholeFile(path, out, capacity);
}

// The local player's location, for the globe: the middle of the country Windows' region setting names (its
// GEO_LATITUDE and GEO_LONGITUDE, decimal degrees as text). Read on this machine only, for the heatmap the local
// service gives the game over loopback.
bool LocalPlayerLocation(int &latitude, int &longitude)
{
	constexpr int nation = 16, geoLatitude = 2, geoLongitude = 3, invalidGeoId = -1;
	const int geo = GetUserGeoID(nation);
	if (geo == invalidGeoId)
		return false;
	int *const out[2] = {&latitude, &longitude};
	const int types[2] = {geoLatitude, geoLongitude};
	for (int i = 0; i < 2; ++i)
	{
		wchar_t text[32];
		if (GetGeoInfoW(geo, types[i], text, 32, 0) <= 0)
			return false;
		// [-]degrees[.fraction], to hundredths of a degree (rounded)
		const wchar_t *c = text;
		const bool negative = *c == L'-';
		if (negative || *c == L'+')
			++c;
		if (*c < L'0' || *c > L'9')
			return false;
		int value = 0;
		for (; *c >= L'0' && *c <= L'9'; ++c)
			if ((value = value * 10 + (*c - L'0')) > 1000)
				return false;
		value *= 1000;
		if (*c == L'.' || *c == L',')
			for (int scale = 100; *++c >= L'0' && *c <= L'9'; scale /= 10)
				value += (*c - L'0') * scale;
		value = (value + 5) / 10;
		*out[i] = negative ? -value : value;
	}
	return true;
}
}  // namespace LocalService
#endif
