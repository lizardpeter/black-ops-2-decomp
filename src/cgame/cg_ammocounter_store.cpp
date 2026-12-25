// cgame/cg_ammocounter.cpp, Store build: the HUD's weapons and equipment. Each comment gives the server's address and line
// and the Store MP's address.
#ifdef T6_STORE
#include "cgame_mp/cg_local_mp.h"

Weapon CG_AltWeaponToggleIndex(LocalClientNum_t localClientNum, const cg_t *cgameGlob, Weapon *altIndex);

enum ActionSlotType
{
	ACTIONSLOTTYPE_DONOTHING = 0,
	ACTIONSLOTTYPE_SPECIFYWEAPON = 1,
	ACTIONSLOTTYPE_ALTWEAPONTOGGLE = 2,
	ACTIONSLOTTYPE_NIGHTVISION = 3,
};

// 00419CF0  cgame/cg_ammocounter.cpp:892 (1400BC470; BG_PlayerHasWeapon inlined)
bool CG_ActionSlotIsUsable(LocalClientNum_t, unsigned int slotIdx)
{
	cg_t *cgameGlob = cgArray;
	const playerState_s *ps = &cgameGlob->predictedPlayerState;
	switch (ps->actionSlotType[slotIdx])
	{
	case ACTIONSLOTTYPE_SPECIFYWEAPON:
	{
		Weapon weapon;
		weapon.weaponData = ps->actionSlotParam[slotIdx];
		if (!weapon.weaponData || !weapon.weaponIdx)
			return false;
		for (const PlayerHeldWeapon &held : ps->heldWeapons)
		{
			if (held.weapon.weaponData == weapon.weaponData)
				return true;
		}
		return false;
	}
	case ACTIONSLOTTYPE_ALTWEAPONTOGGLE:
	{
		const Weapon weapon = CG_AltWeaponToggleIndex(LOCAL_CLIENT_0, cgameGlob, nullptr);
		return weapon.weaponData && weapon.weaponIdx;
	}
	case ACTIONSLOTTYPE_NIGHTVISION:
		return true;
	}
	return false;
}
#endif
