// enhanced/live/live_offline_name.cpp: the offline player's name (P0025; B0053; Store MP).
//
// The Store takes the player's name from the Xbox user: Com_Init (1403A06D0, at 1403A24BD) asks XUserGetGamertag for
// the default user and, when controller 0 is signed in (state 2) and its live user record has no name yet, copies the
// gamertag into the record (32 bytes at 143052692). Live_ControllerIndex_GetClientName (1406F5360) returns that field
// for controller 0, signed in or not, and the menus, the scoreboard and the lobby show it. The enhanced build runs
// without an Xbox user (the offline player of win_gdk.cpp), so nothing fills the field and the name is blank.
//
// Here the name is a setting, `name` (archived, so t6_enhanced.cfg keeps it; "Player" until set), and the record's field
// follows it whenever no Xbox user is signed in: once the startup configs have run, and each frame after.
#if defined(T6_STORE) && !defined(T6_STORE_ZM)
#include "enhanced/live_offline_name.h"

#include "universal/dvar.h"
#include "universal/q_shared.h"

// 14046CA30: the server's _Dvar_RegisterString without the description the Store build strips
const dvar_t *_Dvar_RegisterString(const char *dvarName, const char *value, unsigned int flags);

extern int store_143051578;        // controller 0's live user record: its sign-in state (2: signed in), its first field
extern char store_143052692[32];   // ... and its name, the gamertag when signed in (Live_ControllerIndex_GetClientName)

namespace
{
constexpr int signedIn = 2;
const dvar_t *s_name;
}  // namespace

void OfflinePlayerName_Register()
{
	if (!s_name)
		s_name = _Dvar_RegisterString("name", "Player", DVAR_ARCHIVE);
}

void OfflinePlayerName_Update()
{
	if (!s_name || store_143051578 == signedIn)
		return;  // an Xbox user's gamertag is the game's own
	const char *name = s_name->current.string && *s_name->current.string ? s_name->current.string : "Player";
	if (!I_strncmp(store_143052692, name, sizeof(store_143052692) - 1))
		return;
	I_strncpyz(store_143052692, name, sizeof(store_143052692));
}
#endif
