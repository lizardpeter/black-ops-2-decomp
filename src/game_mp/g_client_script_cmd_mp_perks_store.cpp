// game_mp/g_client_script_cmd_mp.cpp: player and weapon perks.
#ifdef T6_STORE
#include "game_mp/g_client_script_cmd_mp_store.h"
#include "bgame/bg_weapons_store.h"

static unsigned GetScriptPerk()
{
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	unsigned index = BG_GetPerkIndexForName(name);
	if (index == PERK_COUNT)
		SCR_ERROR(va("Unknown perk: %s\n", name));
	return index;
}

// BG_HasPerk: the Store checks the player's own bits before consulting the viewmodel weapon.
static bool BG_HasPerk(const playerState_s *ps, unsigned perk)
{
	return (ps->perks[perk >> 5] & (1u << (perk & 31))) ||
	       BG_WeaponHasPerk(BG_GetViewmodelWeaponIndex(ps), perk);
}

// 005CF730  g_client_script_cmd_mp.cpp:7079 (1402820F0)
void PlayerCmd_SetPerk(scr_entref_t entref)
{
	gentity_t *entity = GetCommandPlayer(entref);
	unsigned perk = GetScriptPerk();
	unsigned bit = 1u << (perk & 31);
	entity->client->ps.perks[perk >> 5] |= bit;
	entity->client->perks[perk >> 5] |= bit;
}

// 005CF820  g_client_script_cmd_mp.cpp:7109 (140282220)
void PlayerCmd_HasPerk(scr_entref_t entref)
{
	gentity_t *entity = GetCommandPlayer(entref);
	unsigned perk = GetScriptPerk();
	Scr_AddBool(SCRIPTINSTANCE_SERVER, BG_HasPerk(&entity->client->ps, perk));
}

// 005CF900  g_client_script_cmd_mp.cpp:7135 (1402823A0)
void PlayerCmd_GetPerks(scr_entref_t entref)
{
	gentity_t *entity = GetCommandPlayer(entref);
	Scr_MakeArray(SCRIPTINSTANCE_SERVER);
	for (unsigned perk = 0; perk < PERK_COUNT; ++perk)
	{
		if (BG_HasPerk(&entity->client->ps, perk))
		{
			Scr_AddString(SCRIPTINSTANCE_SERVER, BG_GetPerkNameForIndex(perk));
			Scr_AddArray(SCRIPTINSTANCE_SERVER);
		}
	}
}

// 005CFA10  g_client_script_cmd_mp.cpp:7164 (1402824B0)
void PlayerCmd_UnsetPerk(scr_entref_t entref)
{
	gentity_t *entity = GetCommandPlayer(entref);
	unsigned perk = GetScriptPerk();
	unsigned bit = 1u << (perk & 31);
	entity->client->ps.perks[perk >> 5] &= ~bit;
	entity->client->perks[perk >> 5] &= ~bit;
}
#endif
