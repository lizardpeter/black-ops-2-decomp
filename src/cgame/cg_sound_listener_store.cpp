// cgame/cg_sound.cpp, Store.
#ifdef T6_STORE
#include "cgame/cg_sound_spatial_store.h"
#include "client/client.h"
#include "sound/snd_bank_store.h"
#include "sound/snd_globals_store.h"
#include <string.h>

#ifdef T6_STORE_SP
extern int campaign_menuState;
#else
extern "C" int store_uiRefresh_menuType;
static_assert(__builtin_offsetof(cg_t, predictedPlayerState.eFlags) == 0x481A4 &&
              __builtin_offsetof(cg_t, predictedPlayerState.fWeaponPosFrac) == 0x48288 &&
              __builtin_offsetof(cg_t, refdef.viewaxis) == 0x4D934 &&
              __builtin_offsetof(cg_t, bgs.clientinfo[0].team) == 0x6B9B4 &&
              __builtin_offsetof(snapshot_s, ps.clientNum) == 0x1B0, "MP/ZM listener state");
#endif

// SND_SetDuck (008C1580) inlined at both sites, with the same fixed amount.
static void SetListenerDuck(SndDuckCategoryType type, const char *name)
{
	if (!g_snd_init)
		return;
	unsigned int id = SND_FindAliasId(name);
	if (!SND_GetDuckById(id))
		id = g_snd_defaultHash;
	if (SndCommand *cmd = SND_GetNewCommand())
	{
		cmd->type = SND_COMMAND_DUCK;
		cmd->context.duck.type = type;
		cmd->context.duck.id = id;
		cmd->context.duck.amount = 1.0f;
		SND_CommandPush(cmd);
	}
}

// 004B6DE0:758 / 14015F2F0 / 140162470 / 14015B020
void CG_SoundUpdateListeners(LocalClientNum_t localClientNum)
{
	SndCommandSetListener listener;
	listener.listener = localClientNum;
#ifdef T6_STORE_SP
	const auto *cg = reinterpret_cast<const cg_sp_t *>(cgArray);
	listener.clientNum = static_cast<ClientNum_t>(cg->nextSnap->clientNum);
	listener.team = cg->clientTeams[cg->clientNum].team;
	listener.origin = cg->vieworg;
	memcpy(listener.axis, cg->viewaxis, sizeof(listener.axis));
	const auto &ps = *cg;
	const int &menu = campaign_menuState;
#else
	const cg_t *cg = cgArray;
	listener.clientNum = static_cast<ClientNum_t>(cg->nextSnap->ps.clientNum);
	listener.team = cg->bgs.clientinfo[cg->clientNum].team;
	listener.origin = cg->refdef.vieworg;
	memcpy(listener.axis, cg->refdef.viewaxis, sizeof(listener.axis));
	const auto &ps = cg->predictedPlayerState;
	const int &menu = store_uiRefresh_menuType;
#endif
	// SND_SetListener (008C0F00) inlined. B0762: nextSnap was read before even checking sound initialization.
	if (g_snd_init)
	{
		if (SndCommand *cmd = SND_GetNewCommand())
		{
			cmd->type = SND_COMMAND_SET_LISTENER;
			cmd->context.set_listener = listener;
			SND_CommandPush(cmd);
		}
	}
	SetListenerDuck(SND_DUCK_CATEGORY_ADS, ps.fWeaponPosFrac <= 0.1f ? "default" : "cod_ads");
	const bool inMenu = (clientUIActives[0].keyCatchers & KEYCATCH_UI) && menu == 3;
	SetListenerDuck(SND_DUCK_CATEGORY_MENU, inMenu ? "cod_menu" : "default");
	SND_SetContext("plr_stance", ps.eFlags & 8 ? "prone" : ps.eFlags & 4 ? "crouch" : "stand");
}
#endif
