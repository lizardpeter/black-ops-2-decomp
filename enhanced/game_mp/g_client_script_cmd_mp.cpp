// game_mp/g_client_script_cmd_mp.cpp, enhanced (P0186; Store ZM): a player doesn't start inside another one.
//
// Zombies' maps have a place for each of four players to start at. Their script gives the fifth and those after it the
// first one's (getfreespawnpoint's last line), so with more than four (P0185) players stand in each other. Here, a
// player who is put where another stands goes to the nearest free place around: one a player can walk to from there in a
// straight line, with a floor under it. When there is none, and in a match for up to four, all is as it was.
#if defined(T6_STORE) && defined(T6_STORE_ZM)
#define T6_SOURCE "game_mp/g_client_script_cmd_mp.cpp"
#include "enhanced/zombies_players.h"
#include "game/g_script.h"

void ClientSpawn(gentity_t *ent, const vec3_t &origin, const vec3_t &angles);

// SV_Trace's last parameter, as this build has it
struct IgnoreEntParams
{
	int baseEntity, parentEntity;
	bool ignoreSelf, ignoreParent, ignoreSiblings, ignoreChildren;
};
struct TraceContext
{
	int mask;
	void *prims;
	int nprims;
	const IgnoreEntParams *ignore;
	int passEntityNum0, passEntityNum1;
	int unknown28[6];
};
static_assert(__builtin_offsetof(TraceContext, ignore) == 0x18 && sizeof(TraceContext) == 0x40, "TraceContext");
struct alignas(16) TraceResults
{
	unsigned char unknown0[0x10];
	float fraction;
	unsigned char unknown14[0x6C];
};
void SV_Trace(TraceResults *results, const vec3_t &start, const vec3_t &mins, const vec3_t &maxs, const vec3_t &end,
              TraceContext *context);

namespace
{
constexpr int noEntity = 0x3FF, walls = 0x820011;  // what playerPhysicsTrace asks for: the map, not the players
constexpr float width = 32.0f, height = 72.0f;     // a player's, with a little room
const vec3_t playerMins{{-15.0f, -15.0f, 0.0f}}, playerMaxs{{15.0f, 15.0f, 70.0f}};

float Fraction(const vec3_t &start, const vec3_t &end)
{
	const IgnoreEntParams ignore{noEntity, -1, true, false, true, true};
	TraceContext context{walls, nullptr, 0, &ignore, noEntity, noEntity, {}};
	TraceResults results{};
	SV_Trace(&results, start, playerMins, playerMaxs, end, &context);
	return results.fraction;
}

bool Overlap(float a, float b, float room)
{
	return a - b < room && b - a < room;
}

bool Occupied(const gentity_t *self, const vec3_t &place)
{
	for (int i = 0; i < ZombiesPlayers_Most(); ++i)
	{
		const gentity_t &other = level.gentities[i];
		const vec3_t &at = other.currentOrigin;
		if (&other != self && other.r.inuse && other.client && other.health > 0 && Overlap(at.x, place.x, width) &&
		    Overlap(at.y, place.y, width) && Overlap(at.z, place.z, height))
			return true;
	}
	return false;
}

// `origin`, or a free place near it
vec3_t FreePlace(const gentity_t *self, const vec3_t &origin)
{
	if (ZombiesPlayers_Most() <= zombiesPlayersOriginal || !Occupied(self, origin))
		return origin;
	constexpr float diagonal = 0.70710678f, distances[] = {40.0f, 80.0f, 120.0f}, deepest = 128.0f;
	constexpr float around[][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1},
		{diagonal, diagonal}, {-diagonal, diagonal}, {-diagonal, -diagonal}, {diagonal, -diagonal}};
	for (const float distance : distances)
		for (const auto &direction : around)
		{
			const vec3_t place{{origin.x + direction[0] * distance, origin.y + direction[1] * distance, origin.z}};
			if (Occupied(self, place) || Fraction(origin, place) < 1.0f)
				continue;
			if (Fraction(place, {{place.x, place.y, place.z - deepest}}) < 1.0f)
				return place;
		}
	return origin;
}
}  // namespace

// Store ZM 14027AC70. The original also reads a setting at the end and does nothing with it.
void PlayerCmd_spawn(scr_entref_t entref)
{
	gentity_t *ent = GetPlayerEntity(entref);
	vec3_t origin, angles;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 0, origin);
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 1, angles);
	ClientSpawn(ent, FreePlace(ent, origin), angles);
}
#endif
