// game/g_missile.cpp, Store build: missiles that find their own way. Each comment gives the server's address and the Store
// MP's.
#define T6_SOURCE "game/g_missile.cpp"
#ifdef T6_STORE
#include "game_mp/g_local_mp.h"
#include "universal/dvar.h"

extern const dvar_t *missileDroneClimbCeilingDirect;
extern const dvar_t *missileDroneClimbCeilingTop;
extern const dvar_t *missileJavClimbCeilingDirect;
extern const dvar_t *missileJavClimbCeilingTop;
enum { MISSILEFIRE_DIRECT = 1 };  // name made up: missile.flightMode, 0 flies in from above

// 005F4950  game/g_missile.cpp:3683 (1402AB4A0)
float DroneClimbCeiling(gentity_t *ent)
{
	return Dvar_GetFloat(ent->missileFlight.mode == MISSILEFIRE_DIRECT ? missileDroneClimbCeilingDirect : missileDroneClimbCeilingTop);
}

// 005F58A0  game/g_missile.cpp:3999 (1402ABDE0)
float JavelinClimbCeiling(gentity_t *ent)
{
	return Dvar_GetFloat(ent->missileFlight.mode == MISSILEFIRE_DIRECT ? missileJavClimbCeilingDirect : missileJavClimbCeilingTop);
}
#endif
