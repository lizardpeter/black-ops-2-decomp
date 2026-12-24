// cgame_mp/cg_servercmds_mp.cpp, Store build: the dvars a server's script may set on a client. The comment gives the
// server's address, file and line and the Store MP's address.
#ifdef T6_STORE
#include "cgame_mp/cg_local_mp.h"
#include "universal/dvar.h"
#include "universal/q_shared.h"

void Dvar_SetFromStringFromSource(const dvar_t *dvar, const char *string, DvarSetSource source);

extern const dvar_t *aim_lockon_pitch_strength;
extern const dvar_t *ammoCounterHide;
extern const dvar_t *compass;
extern const dvar_t *cg_drawTalk;
extern const dvar_t *cg_fov;
extern const dvar_t *ui_hud_hardcore;
extern const dvar_t *player_sprintTime;
extern const dvar_t *miniscoreboardhide;
extern const dvar_t *scr_numLives;
extern const dvar_t *playerPushAmount;
extern const dvar_t *cg_thirdPerson;
extern const dvar_t *cg_thirdPersonAngle;

// 004ACF60  cgame_mp/cg_servercmds_mp.cpp:1804 (140155270). The server prints an error for the rest.
void CG_SetClientDvarFromServer(cg_t *cgameGlob, int dvarIndex, const char *value)
{
	const dvar_t *dvar;
	switch (dvarIndex)
	{
	case 0:
		dvar = aim_lockon_pitch_strength;
		break;
	case 1:
		dvar = ammoCounterHide;
		break;
	case 2:
		I_strncpyz(cgameGlob->objectiveText, value, sizeof(cgameGlob->objectiveText));
		return;
	case 3:
		dvar = compass;
		break;
	case 4:
		dvar = cg_drawTalk;
		break;
	case 5:
		dvar = cg_fov;
		break;
	case 6:
		dvar = ui_hud_hardcore;
		break;
	case 7:
		dvar = player_sprintTime;
		break;
	case 8:
		dvar = miniscoreboardhide;
		break;
	case 9:
		dvar = scr_numLives;
		break;
	case 10:
		dvar = playerPushAmount;
		break;
	case 12:
		I_strncpyz(cgameGlob->scriptMainMenu, value, sizeof(cgameGlob->scriptMainMenu));
		return;
	case 13:
		dvar = cg_thirdPerson;
		break;
	case 14:
		dvar = cg_thirdPersonAngle;
		break;
	default:
		return;
	}
	Dvar_SetFromStringFromSource(dvar, value, DVAR_SOURCE_SCRIPT);
}
#endif
