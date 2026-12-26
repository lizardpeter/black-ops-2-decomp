// server_mp/zombies_players.cpp (P0185; Store ZM): the scripts' own limit of four players.
//
// The exe has no limit of four. Grief is eight players: party_maxplayers is 8 unless a playlist says otherwise, and the
// server's and the network's arrays hold 18 clients in both games. What ends a match with a fifth player is a script of
// patch_zm's that every map runs, maps/mp/zombies/_zm.gsc: as each player spawns, its player_too_many_players_check has
// a number, 4, and 8 for the two modes with teams, and ends the game when there are more. (There are values for the
// score each of up to eight players starts with, and what counts players elsewhere has no limit.)
//
// So where the match has room for more, that 4 is made the number it has room for, in the compiled script, when the
// game looks it up to load a map; and 4 again for a match of four. The place is found by the function's first
// instructions, up to the 4 and what follows it, and nothing is changed unless there is exactly one such place.
//
// Three of the unreleased maps have places for four that everyone is put on, each player on their own (P0188):
// - Kino der Toten's teleporter and Der Riese's: the rooms seen on the way and where they come out. A fifth player on
//   Kino's pad stopped its script half way, with everyone on it held for good; on Der Riese the fifth stayed behind.
// - Ascension's lander, which everyone arrives in. The fifth player stopped the script of the arrival.
// The places are entities the map names, and the scripts count to four in loops over them. For a match with more
// players the map gets four places more, each next to one of its own, and the scripts count to eight.
#if defined(T6_STORE) && defined(T6_STORE_ZM)
#include "client/cl_parse.h"
#include "enhanced/zombies_players.h"
#include "universal/dvar.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int Com_sprintf(char *dest, int size, const char *fmt, ...);
extern const dvar_t *com_maxclients;

struct ScriptParseTree
{
	const char *name;
	int len;
	unsigned char *buffer;
};
static_assert(sizeof(ScriptParseTree) == 0x18, "ScriptParseTree");

int ZombiesPlayers_Most()
{
	return com_maxclients ? Dvar_GetInt(com_maxclients) : zombiesPlayersOriginal;
}

namespace
{
// one local variable; the byte n; into the variable; level.<name>
constexpr unsigned char pattern[] = {0x17, 0x01, 0, 0, 0x04, 0, 0x27, 0x00, 0x28, 0x0D};
constexpr bool any[] = {false, false, true, true, false, true, false, false, false, false};
constexpr unsigned number = 5, mostEver = 18;

unsigned char *FindLimit(unsigned char *code, int size)
{
	unsigned char *found = nullptr;
	for (int at = 0; at + int(sizeof(pattern)) <= size; ++at)
	{
		unsigned i = 0;
		while (i < sizeof(pattern) && (any[i] || code[at + i] == pattern[i]))
			++i;
		if (i < sizeof(pattern) || code[at + number] < zombiesPlayersOriginal || code[at + number] > mostEver)
			continue;
		if (found)
			return nullptr;
		found = code + at + number;
	}
	return found;
}

// The byte 4 and what is done with it next: compared in a loop's condition or an if's, or the end of a random number's
// range. `count`: how many a script has, all of them about the places.
struct Four
{
	const char *script;
	unsigned char next[2];
	int count;
};
constexpr Four fours[] = {
	{"maps/mp/zm_theater_teleporter.gsc", {0x48, 0x3B}, 3},
	{"maps/mp/zm_theater_teleporter.gsc", {0x4B, 0x3B}, 2},
	{"maps/mp/zm_theater_teleporter.gsc", {0x03, 0x2E}, 1},
	{"maps/mp/zm_factory_teleporter.gsc", {0x48, 0x3B}, 3},
	{"maps/mp/zm_factory_teleporter.gsc", {0x4B, 0x3B}, 1},
	{"maps/mp/zm_cosmodrome_lander.gsc", {0x48, 0x3B}, 3},
};
constexpr unsigned char pushByte = 0x04;
constexpr int places = 8;

// Where they were found: a script stays in memory from one match to the next, and one of them has an 8 of its own that
// is not to become a 4 (what it counts is not the places).
constexpr int mostFours = 3;
struct Found
{
	const unsigned char *code;
	int at[mostFours];
} s_found[sizeof(fours) / sizeof(fours[0])];

bool IsNumber(const ScriptParseTree *script, int at, const Four &four, unsigned char value)
{
	const unsigned char *code = script->buffer + at;
	return at >= 0 && at + 4 <= script->len && code[0] == pushByte && code[1] == value && code[2] == four.next[0] &&
	       code[3] == four.next[1];
}

// Writes `number` over them, if the script has as many as it should
void SetFours(ScriptParseTree *script, const Four &four, Found &found, int number)
{
	int count = 0;
	Found now{script->buffer, {}};
	for (int at = 0; at + 4 <= script->len; ++at)
		if (IsNumber(script, at, four, zombiesPlayersOriginal) && ++count <= four.count)
			now.at[count - 1] = at;
	if (count == four.count)
		found = now;
	else if (count || found.code != script->buffer)
		return;
	for (int i = 0; i < four.count; ++i)
		if (!IsNumber(script, found.at[i], four, zombiesPlayersOriginal) && !IsNumber(script, found.at[i], four, places))
			return;
	for (int i = 0; i < four.count; ++i)
		script->buffer[found.at[i] + 1] = static_cast<unsigned char>(number);
}

// The entities: `key` is `name`, with its number where it has one, and place i + 4 is `aside[i]` from place i. The
// lander's four have one name and are told apart by their order in the map.
struct Places
{
	const char *map, *key, *name;
	bool numbered;
	float aside[zombiesPlayersOriginal][2];
};
constexpr Places added[] = {
	{"zm_theater", "targetname", "teleport_room_", true, {{34, 0}, {34, 0}, {34, 0}, {34, 0}}},
	{"zm_theater", "targetname", "projroom_teleport_player", true, {{46, 0}, {49, 0}, {42, 0}, {0, 45}}},
	{"zm_theater", "targetname", "ee_teleport_player", true, {{34, 0}, {0, 34}, {34, 0}, {34, 0}}},
	{"zm_theater", "targetname", "theater_teleport_player", true, {{0, 64}, {0, -64}, {0, -64}, {0, 64}}},
	{"zm_factory", "targetname", "teleport_room_", true, {{34, 0}, {34, 0}, {34, 0}, {34, 0}}},
	{"zm_factory", "targetname", "origin_teleport_player_", true, {{0, -64}, {0, -64}, {0, 64}, {0, 64}}},
	{"zm_cosmodrome", "script_noteworthy", "zipline_spots", false, {{28, -31}, {-28, 31}, {28, 31}, {-28, -31}}},
};

// The map's text with more places in it, and whose text it stands in for
char *s_text;
MapEnts *s_changed;
char *s_original;
int s_originalChars;

// maps/mp/<map>.d3dbsp
bool IsMap(const char *file, const char *map)
{
	const char *name = file;
	while (const char *slash = strchr(name, '/'))
		name = slash + 1;
	const size_t length = strlen(map);
	return strlen(name) >= length && !memcmp(name, map, length) && (!name[length] || name[length] == '.');
}

// The value of a key of the entity from `entity` to `end`: "key" "value"
const char *Value(const char *entity, const char *end, const char *key, int *length)
{
	const size_t keyLength = strlen(key);
	const char *part[2] = {};
	int lengths[2] = {}, parts = 0;
	for (const char *at = entity; at < end; ++at)
	{
		if (*at != '"')
			continue;
		const char *close = strchr(at + 1, '"');
		if (!close || close >= end)
			return nullptr;
		part[parts] = at + 1;
		lengths[parts] = static_cast<int>(close - at - 1);
		at = close;
		if (++parts < 2)
			continue;
		parts = 0;
		if (lengths[0] == static_cast<int>(keyLength) && !memcmp(part[0], key, keyLength))
		{
			*length = lengths[1];
			return part[1];
		}
	}
	return nullptr;
}

// Which of the four places the entity is, or -1; `seen` counts those that have no number
int PlaceOf(const Places &group, const char *entity, const char *end, int *seen)
{
	int length;
	const int nameLength = static_cast<int>(strlen(group.name));
	const char *value = Value(entity, end, group.key, &length);
	if (!value || length != nameLength + group.numbered || memcmp(value, group.name, nameLength))
		return -1;
	const int place = group.numbered ? value[nameLength] - '0' : (*seen)++;
	return place >= 0 && place < zombiesPlayersOriginal ? place : -1;
}

// The entity again as place + 4. Returns the characters written, or -1 without a position.
int WritePlace(char *out, int room, const Places &group, int place, const char *entity, const char *end)
{
	int originLength, nameLength;
	const char *origin = Value(entity, end, "origin", &originLength), *name = Value(entity, end, group.key, &nameLength);
	if (!origin || originLength <= 0 || !name || nameLength <= 0)
		return -1;
	double at[3];
	const char *next = origin;
	for (double &number : at)
	{
		number = atof(next);
		while (*next == ' ')
			++next;
		while (*next && *next != ' ' && *next != '"')
			++next;
	}
	char moved[96], digitNow[2] = {static_cast<char>('0' + zombiesPlayersOriginal + place), 0};
	Com_sprintf(moved, sizeof(moved), "%g %g %g", at[0] + group.aside[place][0], at[1] + group.aside[place][1], at[2]);
	const char *digit = group.numbered ? name + nameLength - 1 : nullptr;
	int written = 0;
	for (const char *from = entity; from < end && written < room; ++from)
	{
		const char *with = from == origin ? moved : from == digit ? digitNow : nullptr;
		if (!with)
		{
			out[written++] = *from;
			continue;
		}
		while (*with && written < room)
			out[written++] = *with++;
		from += from == origin ? originLength - 1 : 0;
	}
	return written < room ? written : -1;
}

// The map's entities and its new places behind them, or null when it isn't one of the maps or lacks any of the places
char *WithPlaces(const MapEnts *ents, int *chars)
{
	constexpr int most = 0x2000;  // for the new ones
	char *text = nullptr;
	int size = 0, capacity = 0;
	for (const Places &group : added)
	{
		if (!IsMap(ents->name, group.map))
			continue;
		if (!text)
		{
			// Unrelated maps never need a scan of the entity lump.
			const size_t length = strlen(ents->entityString);
			if (length > 0x7fffffffu - most)
				return nullptr;
			size = static_cast<int>(length);
			capacity = size + most;
			text = static_cast<char *>(malloc(capacity));
			if (!text)
				return nullptr;
			memcpy(text, ents->entityString, length);
		}
		int found = 0, seen = 0;
		const char *entity = strchr(ents->entityString, '{');
		while (entity)
		{
			const char *end = strchr(entity, '}');
			if (!end)
				break;
			const int place = PlaceOf(group, entity, ++end, &seen);
			if (place >= 0)
			{
				text[size++] = '\n';
				const int written = WritePlace(text + size, capacity - 2 - size, group, place, entity, end);
				if (written < 0)
					break;
				size += written;
				++found;
			}
			entity = strchr(end, '{');
		}
		if (found != zombiesPlayersOriginal)
		{
			free(text);
			return nullptr;
		}
	}
	if (text)
		text[size++] = 0;
	*chars = size;
	return text;
}
}  // namespace

void ZombiesPlayers_Script(const char *name, ScriptParseTree *script)
{
	const bool main = !strcmp(name, "maps/mp/zombies/_zm.gsc");
	bool ours = main;
	for (const Four &four : fours)
		ours = ours || !strcmp(name, four.script);
	if (!ours || !script || !script->buffer)
		return;
	const int most = ZombiesPlayers_Most();
	const bool more = most > zombiesPlayersOriginal;
	unsigned char *limit = main ? FindLimit(script->buffer, script->len) : nullptr;
	if (limit)
		*limit = static_cast<unsigned char>(more ? most : zombiesPlayersOriginal);
	for (unsigned i = 0; i < sizeof(fours) / sizeof(fours[0]); ++i)
		if (!strcmp(name, fours[i].script))
			SetFours(script, fours[i], s_found[i], more ? places : zombiesPlayersOriginal);
}

void ZombiesPlayers_MapStart()
{
	MapEnts *ents = cm.mapEnts;
	if (s_changed && s_changed == ents && ents->entityString == s_text)
	{
		ents->entityString = s_original;  // the same map again
		ents->numEntityChars = s_originalChars;
		// B0911: detach before releasing the expansion. A four-player restart
		// or a failed rebuild will never reach the replacement below.
		free(s_text);
		s_text = nullptr;
		s_original = nullptr;
		s_originalChars = 0;
	}
	s_changed = nullptr;
	if (!ents || !ents->name || !ents->entityString || ZombiesPlayers_Most() <= zombiesPlayersOriginal)
		return;
	int chars;
	char *text = WithPlaces(ents, &chars);
	if (!text)
		return;
	if (s_text)
		free(s_text);
	s_text = text;
	s_changed = ents;
	s_original = ents->entityString;
	s_originalChars = ents->numEntityChars;
	ents->entityString = text;
	ents->numEntityChars = chars;
}
#endif
