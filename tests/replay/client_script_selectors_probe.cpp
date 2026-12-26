// Compare both the selector and the complete script entity reference at each shared dispatch target.
#include "clientscript/cscr_vm.h"
#include <cstring>

#define MS __attribute__((ms_abi))
enum dvar_cmd_t : int;
enum locSel_t : int;
struct Dispatch
{
	scr_entref_t entity;
	int selector;
	int target;
};
static Dispatch event;

void SetClientDvar(scr_entref_t entity, dvar_cmd_t dvar) { event = {entity, dvar, 1}; }
void PlayerCmd_BeginLocationTypeSelection(scr_entref_t entity, locSel_t type) { event = {entity, type, 2}; }
extern "C" MS void SetDvar(scr_entref_t entity, dvar_cmd_t dvar) { SetClientDvar(entity, dvar); }
extern "C" MS void Select(scr_entref_t entity, locSel_t type) { PlayerCmd_BeginLocationTypeSelection(entity, type); }

void PlayerCmd_SetClientAimLockonPitchStrength(scr_entref_t);
void PlayerCmd_SetClientAmmoCounterHide(scr_entref_t);
void PlayerCmd_SetClientCGObjectiveText(scr_entref_t);
void PlayerCmd_SetClientCompass(scr_entref_t);
void PlayerCmd_SetClientDrawTalk(scr_entref_t);
void PlayerCmd_SetClientFOV(scr_entref_t);
void PlayerCmd_SetClientHUDHardcore(scr_entref_t);
void PlayerCmd_SetClientPlayerSprintTime(scr_entref_t);
void PlayerCmd_SetClientMiniScoreboardHide(scr_entref_t);
void PlayerCmd_SetClientNumLives(scr_entref_t);
void PlayerCmd_SetClientPlayerPushAmount(scr_entref_t);
void PlayerCmd_SetClientScriptMainMenu(scr_entref_t);
void PlayerCmd_SetClientThirdPersonAngle(scr_entref_t);
void PlayerCmd_BeginLocationSelection(scr_entref_t);
void PlayerCmd_BeginLocationAirstrikeSelection(scr_entref_t);
void PlayerCmd_BeginLocationMortarSelection(scr_entref_t);
void PlayerCmd_BeginLocationArtillerySelection(scr_entref_t);
void PlayerCmd_BeginLocationComlinkSelection(scr_entref_t);
void PlayerCmd_BeginLocationNapalmSelection(scr_entref_t);

static void (*const methods[])(scr_entref_t) = {
	PlayerCmd_SetClientAimLockonPitchStrength,
	PlayerCmd_SetClientAmmoCounterHide,
	PlayerCmd_SetClientCGObjectiveText,
	PlayerCmd_SetClientCompass,
	PlayerCmd_SetClientDrawTalk,
	PlayerCmd_SetClientFOV,
	PlayerCmd_SetClientHUDHardcore,
	PlayerCmd_SetClientPlayerSprintTime,
	PlayerCmd_SetClientMiniScoreboardHide,
	PlayerCmd_SetClientNumLives,
	PlayerCmd_SetClientPlayerPushAmount,
	PlayerCmd_SetClientScriptMainMenu,
	PlayerCmd_SetClientThirdPersonAngle,
	PlayerCmd_BeginLocationSelection,
	PlayerCmd_BeginLocationAirstrikeSelection,
	PlayerCmd_BeginLocationMortarSelection,
	PlayerCmd_BeginLocationArtillerySelection,
	PlayerCmd_BeginLocationComlinkSelection,
	PlayerCmd_BeginLocationNapalmSelection,
};

extern "C" int CheckDispatch(unsigned char *image, const unsigned *rvas)
{
	for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
	{
		auto original = reinterpret_cast<void (MS *)(scr_entref_t)>(image + rvas[i]);
		for (unsigned seed = 0; seed < 128; ++seed)
		{
			scr_entref_t ref = {static_cast<unsigned short>(seed * 523), static_cast<unsigned short>(seed % 9),
			                    static_cast<int>(seed) - 1};
			event = {};
			original(ref);
			Dispatch expected = event;
			event = {};
			methods[i](ref);
			if (!expected.target || memcmp(&expected, &event, sizeof(event)))
				return i + 1;
		}
	}
	return 0;
}
