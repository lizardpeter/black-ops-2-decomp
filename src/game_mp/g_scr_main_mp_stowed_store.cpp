// game_mp/g_scr_main_mp.cpp, Store MP and Zombies
#ifdef T6_STORE
#include "game/g_script_args_store.h"
#include "bgame/bg_weapons_store.h"
#include "bgame/bg_animation_store.h"

extern bgs_t level_bgs;
static_assert(__builtin_offsetof(playerState_s, eFlags2) == 0x100, "playerState_s.eFlags2");
static_assert(__builtin_offsetof(clientInfo_t, dobjDirty) == 0x4F8, "clientInfo_t.dobjDirty");

// 00615440  g_scr_main_mp.cpp:1298 (1402D04D0)
void GScr_GetAmmoCount(scr_entref_t entref)
{
	gentity_t *ent = GetPlayerEntity(entref);
	Weapon weapon = G_GetWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	Scr_AddInt(SCRIPTINSTANCE_SERVER, isWeaponNone(weapon) ? 0 : BG_WeaponAmmo(&ent->client->ps, weapon));
}

// 00616860  g_scr_main_mp.cpp:2197 (1402D2280)
void ScrCmd_SetStowedWeapon(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	if (!ent->client)
		return;
	playerState_s &ps = ent->client->ps;
	if (*name)
	{
		ps.stowedWeapon = G_GetWeaponForName(name);
		Weapon clip = BG_GetWeaponForAmmoClip(ps.stowedWeapon);
		int i = 0;
		while (i < NUM_HELD_WEAPONS && ps.heldWeapons[i].weapon.weaponData != clip.weaponData)
			++i;
		if (i == NUM_HELD_WEAPONS || !ps.ammoInClip[i].count)
			ps.eFlags2 |= 0x800;
		else
			ps.eFlags2 &= ~0x800;
	}
	else
		ps.stowedWeapon = {};  // B1028: unlike clearstowedweapon this leaves the empty clip flag alone.
	level_bgs.clientinfo[ent->s.number].dobjDirty = 1;
}

// 00616910  g_scr_main_mp.cpp:2238 (1402D2380)
void ScrCmd_ClearStowedWeapon(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (ent->client)
	{
		ent->client->ps.stowedWeapon = {};
		ent->client->ps.eFlags2 &= ~0x800;
		level_bgs.clientinfo[ent->s.number].dobjDirty = 1;
	}
}

// 00616960  g_scr_main_mp.cpp:2262 (1402D23D0)
void ScrCmd_GetStowedWeapon(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (ent->client)
	{
		Weapon weapon = ent->client->ps.stowedWeapon;
		if (weapon.weaponIdx && weapon.weaponIdx != 255)
		{
			char name[1024];
			Scr_AddString(SCRIPTINSTANCE_SERVER, BG_GetWeaponName(weapon, name, sizeof(name)));
			return;
		}
	}
	Scr_AddString(SCRIPTINSTANCE_SERVER, "none");
}
#endif
