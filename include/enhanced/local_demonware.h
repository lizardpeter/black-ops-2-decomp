#pragma once

// The local Demonware service (enhanced/demonware/local_service*.cpp), always on in the enhanced Store build: the
// Store auth is answered in process, the lobby listens on a loopback TCP port inside the game.
// The lobby port the game connects to (the Store client's), redirected to the service's own.
constexpr unsigned short demonwareLobbyPort = 3074;
// 127.0.0.1 in network byte order, as an integer on the x64 Store build.
constexpr unsigned demonwareLoopback = 0x0100007f;
// The URL the native auth response is formed with (the request never leaves the process).
constexpr char demonwareAuthUrl[] = "http://127.0.0.1/auth/";

// Starts the service (once; the first auth or lobby lookup does).
void LocalDemonware_Start();
// The player's account's user ID (starting the service, which loads the account or makes it): the XUID the client
// names its profile and fileshare files by. 0 when no account could be made.
unsigned long long LocalDemonware_AccountUserId();
// The service's lobby port in network order (0 when it couldn't listen).
unsigned short LocalDemonware_LobbyPort();
// Where rendered videos are kept (UTF-8, with a \ at the end; empty when there is no save folder)
const char *LocalDemonware_VideosFolder();
// Answers the auth request formed for the native response (the HTTP request object): true when it holds a reply.
bool LocalDemonware_AnswerAuth(void *request, unsigned titleId);
// Answers an HTTP request to one of the service's fileshare URLs (the native response object, as
// bdHTTPRequest::start makes it): true when the URL is the service's, with the response's status and body filled.
bool LocalDemonware_AnswerHttp(void *request);
// Takes a transfer with one of the service's URLs that the client streams piece by piece (a film, as its match is played
// or shown): true when it did. A thread then moves the pieces until the end, calls complete(request, 0 or an HRESULT) and releases
// the reference to the response the caller added for it.
bool LocalDemonware_Stream(void *request, void (*complete)(void *, unsigned));
void LocalDemonware_Trace(const char *event);
void IdentityAudit_Enable();
bool IdentityAudit_IsEnabled();
void IdentityAudit_Trace(const char *event);
