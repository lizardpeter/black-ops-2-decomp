// enhanced/demonware/local_motd.cpp: the message of the day the local Demonware service puts in the online WADs it
// generates (motd-mp-english.json, motd-zm-english.json), as the Store client's MOTD parser (14040A860, called from
// LiveStorage_ProcessOnlineWAD) reads it:
//
// - An object whose first five pairs are, in any order: version (must be 3), motdVersion (the menu shows a message
//   once per version: raise it when the text changes), singleView (true: once per version; false: again every
//   motdDelay seconds), expiration (UTC seconds: shown only before it), imageCategory.
// - Then "data": the messages, each an object of "vis", the name of a global Lua function the menus define, called
//   with the controller (the entry applies when it returns more than 0: the main menu's MOTD_ShowDefaultMsg, or
//   MOTD_ShowTrialDLC1Msg), then "motd": title (64 characters), message (1024), image (32: a publisher file's
//   name, its file ID found among listAllPublisherFiles' answer and shown by the thumbnail viewer), action,
//   actionContext, actionString; then optionally "banner". A later entry that applies overwrites an earlier one.
// - Then optionally "elite" (eliteImage, founderImage).
//
// Numbers are read with atoi; strings are taken as written, without escapes. A key the parser doesn't know fails
// the whole file, and with no message the menu shows none.
#if defined(T6_STORE) || defined(T6_HOST_TEST)
#include "enhanced/local_service.h"

#include <string.h>

namespace LocalService
{
extern const char motd[] =
	R"({"version":3,"motdVersion":2,"singleView":true,"expiration":2147483647,"imageCategory":0,)"
	R"("data":[{"vis":"MOTD_ShowDefaultMsg","motd":{"title":"Welcome to Black Ops II","message":)"
	R"("You're connected to the local online service. Public Match hosts a lobby of your own, and your stats )"
	R"(and classes are saved on this PC. Playing with other people needs an online server, which isn't here )"
	R"(yet.","image":"motd_local"}}]})";
extern const char motdOnline[] =
	R"({"version":3,"motdVersion":3,"singleView":true,"expiration":2147483647,"imageCategory":0,)"
	R"("data":[{"vis":"MOTD_ShowDefaultMsg","motd":{"title":"Welcome to Black Ops II","message":)"
	R"("You're connected to an online server. Public Match finds the other players on it, and the leaderboards )"
	R"(are everyone's. Your stats and classes are saved on this PC, and the server keeps a copy.",)"
	R"("image":"motd_local"}}]})";

namespace
{
constexpr unsigned maxMotd = 2048;  // the server's: a title of 63 bytes and a message of 1023 at most
char s_online[maxMotd];
const char *s_motd;
char s_image[32];

// The value of the first "image", as the server writes it: "" when there is none or it isn't such a name
void FindImage(const char *text)
{
	constexpr char key[] = "\"image\":\"";
	const char *from = strstr(text, key);
	unsigned n = 0;
	if (!from)
		return;
	for (from += sizeof(key) - 1; from[n] != '"'; ++n)
	{
		const char c = from[n];
		if (n == sizeof(s_image) - 1 || !((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_'))
		{
			s_image[0] = 0;
			return;
		}
		s_image[n] = c;
	}
	s_image[n] = 0;
}
}  // namespace

// Chosen once for a run of the game. The game asks now and then whether its online file has changed, and when it has
// it closes the player's lobby and party before it reads it again (LiveStorage_GetOnlineWADTimestampSuccess): a new
// message has to wait for the next start.
const char *MessageOfTheDay()
{
	Lock();
	if (!s_motd)
	{
		s_motd = motd;
		if (OnlineServer())
		{
			const int size = OnlineMotd(reinterpret_cast<u8 *>(s_online), maxMotd - 1);
			s_online[size > 0 ? size : 0] = 0;
			s_motd = size > 0 ? s_online : motdOnline;
		}
		FindImage(s_motd);
	}
	Unlock();
	return s_motd;
}

const char *MessageImageName()
{
	MessageOfTheDay();
	return s_image;
}
}  // namespace LocalService
#endif
