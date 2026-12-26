// The local Demonware service the enhanced Store build runs in process (enhanced/demonware/local_service.cpp):
// Store auth answered directly, and the lobby protocol on a loopback TCP listener. This header is the protocol core,
// free of Windows, so tests/demonware can build it for the host; enhanced/demonware/local_service_win32.cpp supplies
// the platform functions below and the sockets and threads.
#pragma once

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned long long u64;

namespace LocalService
{
constexpr unsigned frameLimit = 65535;              // the client's advertised lobby frame limit
constexpr unsigned ticketSize = 128;
constexpr unsigned keySize = 24;                    // Triple DES
constexpr unsigned maxPendingTickets = 128;
constexpr u64 ticketLifetimeMs = 60 * 1000;
constexpr unsigned maxProfileFiles = 128;
// The largest file one reply carries: five bytes before the cipher blocks and 37 before the blob's data.
constexpr unsigned maxStorageFile = (frameLimit - 5) / 8 * 8 - 37;
// The fileshare (enhanced/demonware/local_fileshare.cpp): the URLs the service hands out for its HTTP transfers, and
// the largest file it keeps
constexpr char fileshareUrl[] = "https://fileshare.demonware.local/";
constexpr unsigned maxFileshareFile = 64u << 20;

// Demonware result codes
enum : unsigned
{
	BD_NO_ERROR = 0,
	BD_HANDLE_TASK_FAILED = 4,
	BD_SERVICE_NOT_AVAILABLE = 108,
	BD_NO_FILE = 1000,
	BD_CONTENTSTREAMING_FILE_NOT_AVAILABLE = 2000,
	BD_CONTENTSTREAMING_STORAGE_SPACE_EXCEEDED = 2001,
	BD_CONTENTSTREAMING_NUM_FILES_EXCEEDED = 2002,
};

// ---- what the platform provides ----
bool TripleDesCbc(bool encrypt, const u8 key[keySize], const u8 iv[8], u8 *data, unsigned size);
bool HmacSha1(const u8 *key, unsigned keySize, const u8 *data, unsigned size, u8 out[20]);
void InitialVector(unsigned seed, u8 iv[24]);  // the client's own: bdCryptoUtils::calculateInitialVector
bool Random(u8 *out, unsigned size);
u64 UnixTime();
u64 MonotonicMs();
void Lock();  // one lock for the service's shared state (tickets, presence, profile files)
void Unlock();
void *Allocate(unsigned size);
void Free(void *p);
void Trace(const char *event);
// The profile's stored files (persisted by the platform): the file's size, or -1 when there is none.
int ReadProfileFile(const char *name, u8 *out, unsigned capacity);
bool WriteProfileFile(const char *name, const u8 *data, unsigned size);
// Publisher files from a folder of them, when there is one: as above; -2 when the file is too large or unreadable.
bool HasPublisherFolder();
int ReadPublisherFile(const char *name, u8 *out, unsigned capacity);
// Where the local player is, for the Online menu's globe: latitude and longitude in hundredths of a degree, false
// when the platform doesn't know.
bool LocalPlayerLocation(int &latitude, int &longitude);
// The player's account file (local_account.cpp: kept apart from the profile's files, whose names the client
// chooses): its size, or -1 when there is none; and the player's name (the name setting, which the account
// doesn't fix), copied into out, terminated
int ReadAccountFile(u8 *out, unsigned capacity);
bool WriteAccountFile(const u8 *data, unsigned size);
constexpr unsigned accountNameSize = 32;
void AccountName(char out[accountNameSize]);
// The player's fileshare files (kept by the platform, under the names the core gives): as the profile's files, and
// DeleteFileshareFile to remove one.
int ReadFileshareFile(const char *name, u8 *out, unsigned capacity);
// Up to size bytes from offset: how many there were, or -1
int ReadFileshareFilePart(const char *name, unsigned offset, u8 *out, unsigned size);
bool WriteFileshareFile(const char *name, const u8 *data, unsigned size);
// Adds to the end of a fileshare file, which first makes anew
bool AppendFileshareFile(const char *name, const u8 *data, unsigned size, bool first);
bool DeleteFileshareFile(const char *name);
bool RenameFileshareFile(const char *name, const char *to);  // in place of a file already there
// Moves a fileshare file, a rendered video, to the player's videos folder, named by its title and the time
bool KeepVideo(const char *name, const char *title);

// A task that needs other players, answered by the online server (enhanced/demonware/online_service.cpp): false when there
// is none or it didn't answer, and the reply is as it was.
namespace core
{
struct Reply;
}
bool OnlineTask(u8 service, u8 task, const u8 *p, unsigned n, core::Reply &r);
// The same for a task about the players' accounts (enhanced/demonware/online_account.cpp), signed as the player's:
// false too when the player isn't signed in.
bool AccountTask(u8 service, u8 task, const u8 *p, unsigned n, core::Reply &r);
// A message from another player's game (P0184) that waits for this one, once: an invitation, or a request to join and
// the answer to it. False when there is none.
constexpr unsigned playerMessageSize = 2 + 0x60;
struct PlayerMessage
{
	u64 sender;
	char name[16];
	u8 data[playerMessageSize];
};
bool TakePlayerMessage(PlayerMessage &message);
// Whether there is an online server. The first time this asks it, which can take some seconds.
bool OnlineServer();
// The server's copies of the player's files. A name is profileFiles or fileshareFiles and the file's own.
constexpr char profileFiles[] = "profile/", fileshareFiles[] = "fileshare/";
// A file was written, or read for the first time: the server gets a copy soon. Who may read that: 0 the player,
// 1 everyone, 2 as before.
void OnlineFileChanged(const char *folder, const char *name, u8 visibility);
// Sends it now if it still waits
void OnlineFileFlush(const char *folder, const char *name);
// The server's copy: of another player's file, or with owner 0 of the player's own, for a PC that has none. Its size,
// or -1.
int OnlineFileFetch(u64 owner, const char *folder, const char *name, u8 *out, unsigned capacity);
// The key and the PC's number of the account (online_account.cpp), beside the account file: as ReadAccountFile
int ReadIdentityFile(const char *name, u8 *out, unsigned capacity);
bool WriteIdentityFile(const char *name, const u8 *data, unsigned size);

// The playlists the generated online WADs carry (enhanced/demonware/local_playlists.cpp)
extern const char playlistsMp[], playlistsZm[];
// The message of the day the generated online WADs carry (enhanced/demonware/local_motd.cpp), and the one with an
// online server that has none
extern const char motd[], motdOnline[];
// The online server's own (server/src/motd.rs), a file as MOTD_Parse reads it, and an image it names, a PNG: its size,
// or -1 without one
int OnlineMotd(u8 *out, unsigned capacity);
int OnlineMotdImage(const char *name, u8 *out, unsigned capacity);
// The COD TV menu tree the generated online WADs carry (enhanced/demonware/local_codtv.cpp)
extern const char codtv[];

// ---- the core ----

// The player's account (local_account.cpp): its user ID, made and saved the first time; 0 only when it couldn't be
// made (no randomness). It is the auth ticket's user ID and the XUID the client names its own files by.
u64 AccountUserId();

// The message of the day for this run of the game: the online server's, or one of the two above
const char *MessageOfTheDay();
// The name of its image, "" for none. At most 31 characters: small letters, digits, - and _.
const char *MessageImageName();

// The generated image (local_motd_image.cpp): the name the MOTD's "image" gives and its publisher-file
// category (the MOTD's imageCategory)
constexpr char motdImageName[] = "motd_local";
constexpr unsigned short motdImageCategory = 0;
// The image as a PNG (256 x 256 RGBA): its size, or 0 when it doesn't fit.
unsigned MotdImage(u8 *buffer, unsigned capacity);

// A piece of a film streamed to its preUpload's URL: size bytes, total with those before; last ends it (size may be 0).
// False when the film can't be kept (anymore), which ends it too.
bool FilmUpload(const char *url, const u8 *data, unsigned size, unsigned total, bool last);

// An HTTP COPY of one of the fileshare's URLs to another (preCopy's): the HTTP status.
unsigned FileshareCopy(const char *url, const char *destination);

// An HTTP request to one of the service's fileshare URLs (fileshareUrl): the HTTP status, with the reply's body in
// out (outSize bytes); 0 when the URL isn't the service's.
unsigned FileshareHttp(const char *url, const u8 *body, unsigned bodySize, u8 *out, unsigned capacity,
                       unsigned &outSize);
// Part of a file or summary one of those URLs downloads: up to capacity bytes from offset, and the whole's size.
// 200, or 416 from the end on, or 404.
unsigned FileshareRead(const char *url, unsigned offset, u8 *out, unsigned capacity, unsigned &outSize,
                       unsigned &total);

// The Store auth reply for a sign-in (the JSON the game's parser reads, with the tickets the lobby will accept), or
// 0 when it can't be issued (too many sign-ins pending, or no randomness).
unsigned AnswerAuth(unsigned titleId, unsigned ivSeed, char *out, unsigned capacity);

struct Session
{
	u64 id;
	u8 key[keySize];
};

// The lobby handshake: the client's 8-byte hello and its auth frame (after the frame's length). True with the
// session and the 15-byte reply to send, false to close the connection.
bool Handshake(const u8 hello[8], const u8 *frame, unsigned size, Session &session, u8 reply[15]);

// One lobby frame (after its length) from an authenticated client: the bytes to send back (0 for none), or -1 to
// close the connection. `reply` holds frameLimit + 4 bytes.
int HandleFrame(Session &session, const u8 *frame, unsigned size, u8 *reply);

// What the service has to say to that client without having been asked: the bytes to send, 0 for nothing. `frame` holds
// frameLimit + 4 bytes.
int PushFrame(Session &session, u8 *frame);
}  // namespace LocalService
