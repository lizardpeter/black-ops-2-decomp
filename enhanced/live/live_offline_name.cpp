// enhanced/live/live_offline_name.cpp: the offline player's name (P0025; B0053; Store MP and ZM).
//
// The Store takes the player's name from the Xbox user: Com_Init (1403A06D0, at 1403A24BD) asks XUserGetGamertag for
// the default user and, when controller 0 is signed in (state 2) and its live user record has no name yet, copies the
// gamertag into the record (32 bytes at 143052692). Live_ControllerIndex_GetClientName (1406F5360) returns that field
// for controller 0, signed in or not, and the menus, the scoreboard and the lobby show it. The enhanced build runs
// without an Xbox user (the offline player of win_gdk.cpp), so nothing fills the field and the name is blank.
//
// Here the name is a setting, `name` (archived, so t6_enhanced.cfg keeps it; "Player" until set), and the record's field
// follows it: once the startup configs have run, when controller 0 isn't signed in, and each frame after. The offline
// player counts as signed in too (state 2, as the enhanced build's sign-in leaves it), so state alone can't tell it
// from an Xbox user. Com_Init's gamertag copy, which comes after the startup configs, can: for the offline player
// it copies an empty gamertag, clearing the field's first byte (the name read "\0layer" and the lobby showed none).
// So each frame the field follows the setting while it is empty or still holds what this file last wrote; an Xbox
// user's gamertag is neither, and stays. The startup copy keeps the state check, so it never takes the place of the
// gamertag Com_Init is about to copy.
#if defined(T6_STORE)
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
char s_writtenName[32];  // what this file last put in the field
}  // namespace

void OfflinePlayerName_Register()
{
	if (!s_name)
		s_name = _Dvar_RegisterString("name", "Player", DVAR_ARCHIVE);
}

const char *OfflinePlayerName()
{
	return s_name && s_name->current.string && *s_name->current.string ? s_name->current.string : "Player";
}

namespace
{
void CopyName()
{
	const char *name = OfflinePlayerName();
	if (!I_strncmp(store_143052692, name, sizeof(store_143052692) - 1))
		return;
	I_strncpyz(store_143052692, name, sizeof(store_143052692));
	I_strncpyz(s_writtenName, store_143052692, sizeof(s_writtenName));
}
}  // namespace

void OfflinePlayerName_Copy(char *out, unsigned size)
{
	unsigned n = 0;
	for (; n + 1 < size && n + 1 < sizeof(store_143052692) && store_143052692[n]; ++n)
		out[n] = store_143052692[n];
	out[n] = 0;
	if (!n)
		I_strncpyz(out, "Player", int(size));
}

void OfflinePlayerName_UpdateAtStartup()
{
	if (!s_name || store_143051578 == signedIn)
		return;  // Com_Init copies a signed-in player's gamertag next, into an empty field only
	CopyName();
}

void OfflinePlayerName_Update()
{
	if (!s_name)
		return;
	const bool ours = !store_143052692[0] || (s_writtenName[0] && !I_strncmp(store_143052692, s_writtenName, sizeof(s_writtenName) - 1));
	if (store_143051578 == signedIn && !ours)
		return;  // an Xbox user's gamertag is the game's own
	CopyName();
}
#endif
