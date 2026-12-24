#pragma once

// The online server (server/, docs/online-server.md): what the local Demonware service hands on to it, and what the
// game needs to know to reach other players. Off unless online_server names one.

// Registers online_server: "http://host[:port]" or "https://host[:port]", empty for none.
void OnlineService_Register();
// Whether the server is set and answered with this machine's public address (IPv4, network order). Asked once, when
// the game starts its connections to other players.
bool OnlineService_PublicAddress(unsigned &address);
// Where the server helps players through their routers (P0168): its UDP address (network order) and port, when it
// answered there. Only after OnlineService_PublicAddress; false without one.
bool OnlineService_Introducer(unsigned &address, unsigned short &port);
// Whether the server is set and answers, asking it when that hasn't been done: what the two above do first. False
// before the settings are read.
bool OnlineService_Start();
// One HTTP request to it, a POST when there is a body: the reply's size, or -1 without one of status 200 that fits.
// status is the HTTP status, 0 without a reply.
int OnlineService_Request(const wchar_t *path, const unsigned char *body, unsigned size, unsigned char *reply,
                          unsigned capacity, unsigned &status);
constexpr unsigned onlineTokenSize = 16;
extern unsigned char onlineToken[onlineTokenSize];  // the server knows this process's sessions by it
#ifdef T6_STORE_ZM
constexpr unsigned onlineTitle = 2410;
#else
constexpr unsigned onlineTitle = 2405;
#endif
// The player's account there (online_account.cpp): signs in, on a thread of its own that also sends the files
void OnlineAccount_Start();
// Registers online_friends: names with commas between them, or "*" for everyone on the server
void OnlineAccount_Register();
bool OnlineAccount_SignIn();  // that thread's first part
// The friends list, for the menus (enhanced/live/live_friends.cpp): how many, once for each time the server has
// answered, or -1. It is asked again when this is and 15 seconds have passed; nothing here waits for it.
struct OnlineFriend
{
	unsigned long long userId;
	bool online;
	unsigned title;  // while online
	char name[16];
};
int OnlineAccount_Friends(OnlineFriend *out, int capacity);
void OnlineAccount_AskFriends();   // the account's thread's part of it
void OnlineAccount_AskMessages();  // that thread's too: what other players have sent (P0184)
// Whether the game may send to other players: once OnlineService_PublicAddress had an answer.
bool OnlineService_Active();
