// tests/demonware: the local Demonware service's protocol core (enhanced/demonware/local_service.cpp) built for the
// host, with its platform functions supplied by test_local_service.py through these callbacks.
#include "enhanced/local_service.h"
#include "enhanced/local_service_core.h"

#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

extern "C"
{
typedef int (*DesFn)(int encrypt, const u8 *key, const u8 *iv, u8 *data, unsigned size);
typedef int (*HmacFn)(const u8 *key, unsigned keySize, const u8 *data, unsigned size, u8 *out);
typedef void (*IvFn)(unsigned seed, u8 *iv);
typedef int (*RandomFn)(u8 *out, unsigned size);
typedef unsigned long long (*ClockFn)(int monotonic);
typedef void (*TraceFn)(const char *event);
typedef int (*ReadFn)(int publisher, const char *name, u8 *out, unsigned capacity);
typedef int (*WriteFn)(const char *name, const u8 *data, unsigned size);
typedef int (*FolderFn)();
typedef int (*LocationFn)(int *latitude, int *longitude);
typedef int (*AccountWriteFn)(const u8 *data, unsigned size);
typedef void (*NameFn)(u8 *out, unsigned size);
}

static DesFn s_des;
static HmacFn s_hmac;
static IvFn s_iv;
static RandomFn s_random;
static ClockFn s_clock;
static TraceFn s_trace;
static ReadFn s_read;
static WriteFn s_write;
static FolderFn s_folder;
static LocationFn s_location;
static AccountWriteFn s_writeAccount;
static NameFn s_name;
static bool s_online;  // an online server that answers
static std::string s_asked, s_answer;
// the online server's message of the day: "" for a server without one, and none at all with s_motdServer off
static bool s_motdServer;
static std::string s_motdText, s_motdImageName, s_motdImageData;
static unsigned s_motdAsked;

extern "C" void Setup(DesFn des, HmacFn hmac, IvFn iv, RandomFn random, ClockFn clock, TraceFn trace, ReadFn read,
                      WriteFn write, FolderFn folder, LocationFn location, AccountWriteFn writeAccount, NameFn name)
{
	s_des = des, s_hmac = hmac, s_iv = iv, s_random = random, s_clock = clock, s_trace = trace;
	s_read = read, s_write = write, s_folder = folder, s_location = location, s_writeAccount = writeAccount;
	s_name = name;
}

namespace LocalService
{
bool TripleDesCbc(bool encrypt, const u8 key[keySize], const u8 iv[8], u8 *data, unsigned size)
{
	return s_des(encrypt, key, iv, data, size);
}
bool HmacSha1(const u8 *key, unsigned n, const u8 *data, unsigned size, u8 out[20]) { return s_hmac(key, n, data, size, out); }
void InitialVector(unsigned seed, u8 iv[24]) { s_iv(seed, iv); }
// no online server unless TestOnline says so; the account's tasks are in tests/enhanced/test_online_account.py
bool OnlineTask(u8 service, u8 task, const u8 *p, unsigned n, core::Reply &r)
{
	if (!s_online)
		return false;
	s_asked = std::string{char(service), char(task)} + std::string(reinterpret_cast<const char *>(p), n);
	memcpy(&r.status, s_answer.data(), 4);
	memcpy(&r.count, s_answer.data() + 4, 4);
	r.results.Bytes(s_answer.data() + 8, unsigned(s_answer.size() - 8));
	return true;
}
bool AccountTask(u8, u8, const u8 *, unsigned, core::Reply &) { return false; }
bool OnlineServer() { return s_motdServer; }
int OnlineMotd(u8 *out, unsigned capacity)
{
	++s_motdAsked;
	if (s_motdText.empty() || s_motdText.size() >= capacity)
		return -1;
	return int(s_motdText.copy(reinterpret_cast<char *>(out), capacity));
}
int OnlineMotdImage(const char *name, u8 *out, unsigned capacity)
{
	++s_motdAsked;
	if (name != s_motdImageName || s_motdImageData.size() >= capacity)
		return -1;
	return int(s_motdImageData.copy(reinterpret_cast<char *>(out), capacity));
}
static PlayerMessage s_message;  // the one that waits, when it has a sender
bool TakePlayerMessage(PlayerMessage &message)
{
	message = s_message;
	s_message.sender = 0;
	return message.sender != 0;
}
void OnlineFileChanged(const char *, const char *, u8) {}
void OnlineFileFlush(const char *, const char *) {}
int OnlineFileFetch(u64, const char *, const char *, u8 *, unsigned) { return -1; }
bool Random(u8 *out, unsigned size) { return s_random(out, size); }
u64 UnixTime() { return s_clock(0); }
u64 MonotonicMs() { return s_clock(1); }
void Lock() {}
void Unlock() {}
void *Allocate(unsigned size) { return std::malloc(size); }
void Free(void *p) { std::free(p); }
void Trace(const char *event) { s_trace(event); }
int ReadProfileFile(const char *name, u8 *out, unsigned capacity) { return s_read(0, name, out, capacity); }
bool WriteProfileFile(const char *name, const u8 *data, unsigned size) { return s_write(name, data, size); }
bool HasPublisherFolder() { return s_folder(); }
int ReadPublisherFile(const char *name, u8 *out, unsigned capacity) { return s_read(1, name, out, capacity); }
bool LocalPlayerLocation(int &latitude, int &longitude) { return s_location(&latitude, &longitude); }
// the account file (read with kind 2) and the player's name
int ReadAccountFile(u8 *out, unsigned capacity) { return s_read(2, "", out, capacity); }
bool WriteAccountFile(const u8 *data, unsigned size) { return s_writeAccount(data, size); }
void AccountName(char out[accountNameSize])
{
	s_name(reinterpret_cast<u8 *>(out), accountNameSize);
	out[accountNameSize - 1] = 0;
}
void ForgetAccount();

// the fileshare's files, kept here (TestFileshareFile reads them)
static std::map<std::string, std::string> s_fileshare;
int ReadFileshareFile(const char *name, u8 *out, unsigned capacity)
{
	const auto f = s_fileshare.find(name);
	if (f == s_fileshare.end())
		return -1;
	if (f->second.size() > capacity)
		return -2;
	memcpy(out, f->second.data(), f->second.size());
	return int(f->second.size());
}
int ReadFileshareFilePart(const char *name, unsigned offset, u8 *out, unsigned size)
{
	const auto f = s_fileshare.find(name);
	if (f == s_fileshare.end())
		return -1;
	return int(f->second.copy(reinterpret_cast<char *>(out), size, offset));
}
bool WriteFileshareFile(const char *name, const u8 *data, unsigned size)
{
	s_fileshare[name] = std::string(reinterpret_cast<const char *>(data), size);
	return true;
}
bool AppendFileshareFile(const char *name, const u8 *data, unsigned size, bool first)
{
	std::string &file = s_fileshare[name];
	if (first)
		file.clear();
	file.append(reinterpret_cast<const char *>(data), size);
	return true;
}
bool DeleteFileshareFile(const char *name) { return s_fileshare.erase(name) > 0; }
bool RenameFileshareFile(const char *name, const char *to)
{
	const auto file = s_fileshare.find(name);
	if (file == s_fileshare.end())
		return false;
	const auto bytes = file->second;
	s_fileshare.erase(file);
	s_fileshare[to] = bytes;
	return true;
}
// the videos folder: "video:<title>" among the fileshare's files
bool KeepVideo(const char *name, const char *title)
{
	return RenameFileshareFile(name, (std::string("video:") + title).c_str());
}
}  // namespace LocalService

extern "C" unsigned TestFileshareRead(const char *url, unsigned offset, u8 *out, unsigned capacity, unsigned *outSize,
                                      unsigned *total)
{
	return LocalService::FileshareRead(url, offset, out, capacity, *outSize, *total);
}

extern "C" unsigned TestFileshareCopy(const char *url, const char *destination)
{
	return LocalService::FileshareCopy(url, destination);
}
extern "C" bool TestFilmUpload(const char *url, const u8 *data, unsigned size, unsigned total, bool last)
{
	return LocalService::FilmUpload(url, data, size, total, last);
}

extern "C" unsigned TestFileshareHttp(const char *url, const u8 *body, unsigned size, u8 *out, unsigned capacity,
                                      unsigned *outSize)
{
	return LocalService::FileshareHttp(url, body, size, out, capacity, *outSize);
}

// the account as the service holds it, and forgetting it (the next use loads the account file again, or makes one)
extern "C" unsigned long long TestAccountUserId() { return LocalService::AccountUserId(); }
extern "C" void TestForgetAccount() { LocalService::ForgetAccount(); }

// from here on an online server answers this (its status, count and results), or with none there is no server
extern "C" void TestOnline(const char *answer, unsigned size)
{
	s_online = answer != nullptr;
	s_answer.assign(answer ? answer : "", answer ? size : 0);
}
extern "C" unsigned TestOnlineAsked(char *out, unsigned capacity) { return unsigned(s_asked.copy(out, capacity)); }

// an online server with this message of the day and image; how often it was asked for them
extern "C" void TestMotdServer(const char *text, const char *imageName, const char *image, unsigned size)
{
	s_motdServer = true;
	s_motdText = text, s_motdImageName = imageName;
	s_motdImageData.assign(image, size);
}
extern "C" unsigned TestMotdAsked() { return s_motdAsked; }
extern "C" const char *TestMotd() { return LocalService::MessageOfTheDay(); }

extern "C" unsigned TestMotdImage(u8 *out, unsigned capacity) { return LocalService::MotdImage(out, capacity); }

// a fileshare file's size (copied to out when it fits), or -1 when there is none
extern "C" int TestFileshareFile(const char *name, u8 *out, unsigned capacity)
{
	return LocalService::ReadFileshareFile(name, out, capacity);
}

extern "C" unsigned TestAnswerAuth(unsigned title, unsigned seed, char *out, unsigned capacity)
{
	return LocalService::AnswerAuth(title, seed, out, capacity);
}

extern "C" int TestHandshake(const u8 *hello, const u8 *frame, unsigned size, LocalService::Session *session, u8 *reply)
{
	return LocalService::Handshake(hello, frame, size, *session, reply);
}

extern "C" int TestHandleFrame(LocalService::Session *session, const u8 *frame, unsigned size, u8 *reply)
{
	return LocalService::HandleFrame(*session, frame, size, reply);
}

extern "C" int TestPushFrame(LocalService::Session *session, const LocalService::PlayerMessage *message, u8 *frame)
{
	if (message)
		LocalService::s_message = *message;
	return LocalService::PushFrame(*session, frame);
}
