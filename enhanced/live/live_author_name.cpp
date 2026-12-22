// enhanced/live/live_author_name.cpp: a saved file's author (P0116, B0200; Store MP 14034FBC0, ZM 140350370).
//
// A film's, screenshot's or custom game's metadata carries its author's player ID and name. After reading both, the
// Store asks this function for the ID's current gamertag and puts the answer over the saved name. The original looks it
// up in Xbox Live (XblProfileGetUserProfileAsync), and answers an empty string when it can't: without Xbox services the
// Author and Saved by lines were always blank. Here the local player's ID gives the name in use now, and any other's
// the name saved in the file. The one caller (MP 140580DBD, ZM 14058247D) passes the ID inside its record, whose name
// follows it.
#ifdef T6_STORE
#include "enhanced/live_offline_name.h"
#include "enhanced/local_demonware.h"

// The Store's std::string
struct StoreString
{
	union
	{
		char buffer[16];
		char *text;
	};
	unsigned long long size, capacity;
};

struct StoreAuthor
{
	unsigned long long xuid;
	char name[64];
};

extern StoreString *StoreString_Assign(StoreString *string, const char *text, __SIZE_TYPE__ size);
extern StoreString *store_Live_GetGamertagForXuid(StoreString *out, const unsigned long long *xuid);

StoreString *store_Live_GetGamertagForXuid(StoreString *out, const unsigned long long *xuid)
{
	const StoreAuthor *author = reinterpret_cast<const StoreAuthor *>(xuid);
	const char *name = author->xuid == LocalDemonware_AccountUserId() ? OfflinePlayerName() : author->name;
	out->buffer[0] = 0;
	out->size = 0;
	out->capacity = sizeof(out->buffer) - 1;
	__SIZE_TYPE__ size = 0;
	while (size < sizeof(author->name) - 1 && name[size])
		++size;
	return StoreString_Assign(out, name, size);
}
#endif
