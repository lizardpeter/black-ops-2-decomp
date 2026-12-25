// live/live_youtube.cpp, live_twitch.cpp, live_twitter.cpp: the player's accounts at other services (Store builds)
#pragma once
#ifdef T6_STORE

// The status at which a service's answer is in, by service (names made up): the account isn't linked, or is
enum
{
	YOUTUBE_STATUS_UNREGISTERED = 6,
	YOUTUBE_STATUS_REGISTERED = 7,
	TWITCH_STATUS_UNREGISTERED = 5,
	TWITCH_STATUS_REGISTERED = 6,
	TWITTER_STATUS_REGISTERED = 2,
	TWITTER_STATUS_UNREGISTERED = 3,
};

struct youTubeUser_t  // name made up; only what is used here is named
{
	unsigned long long xuid;
	int status;
	int retryCount;
	unsigned char token;  // the account's name follows
	unsigned char unknown11[0x18E0 - 0x11];
	bool registered;
	unsigned char unknown18E1[7];
};
static_assert(sizeof(youTubeUser_t) == 0x18E8, "youTubeUser_t");
extern youTubeUser_t s_youTube[1];

struct twitchUser_t  // name made up
{
	unsigned long long xuid;
	unsigned char unknown8[0x18 - 8];
	char account[0x502];  // m_token[1025], m_username[257]
	unsigned char unknown51A[0x520 - 0x51A];
	int status;
	int retryCount;
	int nextRetryTime;
};
static_assert(sizeof(twitchUser_t) == 0x530 && __builtin_offsetof(twitchUser_t, status) == 0x520, "twitchUser_t");
extern twitchUser_t s_twitch[1];

struct twitterUser_t  // name made up
{
	unsigned long long xuid;
	void *accountVtable;
	unsigned long long accountID;
	char accountName[0x80];
	int status;
	int retryCount;
	int nextRetryTime;
};
static_assert(sizeof(twitterUser_t) == 0xA8 && __builtin_offsetof(twitterUser_t, status) == 0x98, "twitterUser_t");
extern twitterUser_t s_twitter[1];
#endif
