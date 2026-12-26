// cgame/cg_weapons.cpp, Store build: choosing weapons, and the hands of the view model. Each comment gives the server's
// address and line and the Store MP's address.
#define T6_SOURCE "cgame/cg_weapons.cpp"
#ifdef T6_STORE
#include "bgame/bg_public.h"
#include "cgame_mp/cg_local_mp.h"
#include "bgame/bg_pmove_store.h"
#include "client/client.h"
#include "demo/demo.h"

bool WeaponCycleAllowed(cg_t *cgameGlob);
bool CycleWeapPrimary(LocalClientNum_t localClientNum, int cycleForward, int bIgnoreEmpty);
void CG_MenuShowNotify(LocalClientNum_t localClientNum, int menuToShow);
void *Hunk_AllocXModelPrecache(int size);
XModel *XModelPrecache(const char *name, void *(*Alloc)(int size), void *(*AllocColl)(int size));
void ChangeViewmodelDobj(LocalClientNum_t localClientNum, const playerState_s *ps, Weapon weapon, unsigned char weaponModel,
                         XModel *newHands, XModel *newGoggles, XModel *newRocket, bool updateClientInfo, bool unknown,  // not set in the Store
                         bool force);
extern WeaponVariantDef *bg_weaponVariantDefs[256];

struct ClientPlayerWeaponInfo
{
	XModel *handModel;
	XModel *gogglesModel;
	XModel *rocketModel;
	unsigned char weapModelIdx;
	int registered;
	Weapon weapon;
	const char *translatedDisplayName;
	const char *translatedModename;
	const char *translatedAIOverlayDescription;
};
static_assert(sizeof(ClientPlayerWeaponInfo) == 0x40, "ClientPlayerWeaponInfo (Store)");
extern ClientPlayerWeaponInfo *cg_weaponsArray[1];  // by local client, then by weapon

enum
{
	MENU_NOTIFY_WEAPON = 1,         // CG_MenuShowNotify's; descriptive
	MISSILE_GUIDANCE_TVGUIDED = 6,
	BUTTON_CANCEL_OFFHAND = 49,     // descriptive
	CS_HAND_MODELS = 0x436,         // the models' configstrings
};

// 004DDC30  cgame/cg_weapons.cpp:11629 (14018E190)
int CG_IsInGuidedMissile(const playerState_s *ps)
{
	if (!(ps->eFlags2 & EF2_VIEW_LOCKED))
	{
		const WeaponDef *weapDef = bg_weaponVariantDefs[ps->weapon.weaponIdx]->weapDef;
		if (weapDef->guidedMissileType != MISSILE_GUIDANCE_TVGUIDED || ps->fWeaponPosFrac < 0.5f)
			return 0;
	}
	return !(ps->fWeaponPosFrac < 0.95f) || ps->viewlocked_entNum != 0x3FF;
}

// 004DEC90  cgame/cg_weapons.cpp:2837 (14017E2E0)
void CG_UpdateHandViewmodel_Internal(LocalClientNum_t localClientNum, Weapon weapon, XModel *handModel)
{
	if (!weapon.weaponIdx)
		return;
	const playerState_s *ps = &cgArray->predictedPlayerState;
	const ClientPlayerWeaponInfo *weapInfo = &cg_weaponsArray[0][weapon.weaponIdx];
	// BG_GetHeldWeapon's search, inlined: the model of the one he holds
	unsigned char model = 0;
	if (weapon.weaponData)
	{
		for (const PlayerHeldWeapon &held : ps->heldWeapons)
		{
			if (held.weapon.weaponData == weapon.weaponData)
			{
				model = held.model;
				break;
			}
		}
	}
	if (weapInfo->handModel != handModel || weapInfo->weapModelIdx != model)
	{
		ChangeViewmodelDobj(localClientNum, ps, weapon, model, handModel, weapInfo->gogglesModel, weapInfo->rocketModel, true,
		                    false, false);
	}
}

// 004DEDB0  cgame/cg_weapons.cpp:2857 (14017E3A0; CG_GetHandViewmodel inlined)
void CG_UpdateWeaponAndHandViewmodels(LocalClientNum_t localClientNum)
{
	const cg_t *cgameGlob = cgArray;
	const int viewmodelIndex = cgameGlob->snap->ps.viewmodelIndex;
	if (viewmodelIndex <= 0)
		return;
	XModel *handModel = XModelPrecache(CL_GetConfigString(CS_HAND_MODELS + viewmodelIndex), Hunk_AllocXModelPrecache,
	                                   Hunk_AllocXModelPrecache);
	if (!handModel)
		return;
	for (int i = 0; i < 15; ++i)
		CG_UpdateHandViewmodel_Internal(localClientNum, cgameGlob->nextSnap->ps.heldWeapons[i].weapon, handModel);
	CG_UpdateHandViewmodel_Internal(localClientNum, cgameGlob->nextSnap->ps.offHandWeapon, handModel);
}

// 004E4300  cgame/cg_weapons.cpp:7430 (1401873D0)
void CG_NextWeapon_f()
{
	cg_t *cgameGlob = cgArray;
	if (!cgameGlob->nextSnap || !WeaponCycleAllowed(cgameGlob))
		return;
	cgameGlob->weaponSelectTime = cgameGlob->time;
	CG_MenuShowNotify(LOCAL_CLIENT_0, MENU_NOTIFY_WEAPON);
	CycleWeapPrimary(LOCAL_CLIENT_0, 1, 0);
}

// 004E4340  cgame/cg_weapons.cpp:7451 (1401874F0)
void CG_PrevWeapon_f()
{
	cg_t *cgameGlob = cgArray;
	if (!cgameGlob->nextSnap || !WeaponCycleAllowed(cgameGlob))
		return;
	cgameGlob->weaponSelectTime = cgameGlob->time;
	CycleWeapPrimary(LOCAL_CLIENT_0, 0, 0);
}

// cgame/cg_weapons.cpp's CG_CancelOffhand (inlined): the button that puts a held grenade away, if it can be
static bool CG_CancelOffhand(cg_t *cgameGlob)
{
	const playerState_s *ps = &cgameGlob->predictedPlayerState;
	if (ps->weaponstate < WEAPONSTATE_OFFHAND_FIRST || ps->weaponstate > WEAPONSTATE_OFFHAND_FIRST + 5)
		return false;
	if (!bg_weaponVariantDefs[ps->offHandWeapon.weaponIdx]->weapDef->offhandHoldIsCancelable)
		return false;
	cgameGlob->extraButton_bits[BUTTON_CANCEL_OFFHAND / 32] |= 0x80000000 >> BUTTON_CANCEL_OFFHAND % 32;
	return true;
}

// 004E0E20  cgame/cg_weapons.cpp:7371 (1401872F0; Demo_IsPlaying inlined). cg_weaponCycleDelay is a constant 0 here.
bool WeaponCycleAllowed(cg_t *cgameGlob)
{
	const playerState_s *ps = &cgameGlob->predictedPlayerState;
	if (demo.state == DEMO_STATE_PLAYING)
		return false;
	if (ps->pm_flags & (PMF_FROZEN | 0x400) || ps->weaponstate == 0x2C)
		return false;
	if (ps->otherFlags & POF_NO_MOVE_INPUT || ps->pm_type == 7 || ps->pm_type == 8)
		return false;
	if (ps->weapFlags & 0x80 || ps->weapFlags & 0x200 || ps->otherFlags & 0x2000)
		return false;
	if (cgameGlob->time - cgameGlob->weaponSelectTime < 0)
		return false;
	if (ps->waterlevel >= 4 || ps->pm_flags & 4 || ps->pm_flags & PMF_DTP)
		return false;
	if (!(cgameGlob->nextSnap->ps.otherFlags & 4) || cgameGlob->weaponForcedSelect)
		return false;
	return !CG_CancelOffhand(cgameGlob);
}

// 004E15F0  cgame/cg_weapons.cpp:7815 (140188010)
void CG_CycleWeapon(LocalClientNum_t localClientNum, int cycleForward)
{
	cg_t *cgameGlob = cgArray;
	if (!cgameGlob->nextSnap || !WeaponCycleAllowed(cgameGlob) || CG_CancelOffhand(cgameGlob))
		return;
	cgameGlob->weaponSelectTime = cgameGlob->time;
	CG_MenuShowNotify(localClientNum, MENU_NOTIFY_WEAPON);
	CycleWeapPrimary(localClientNum, cycleForward, 0);
}

// 004EA310  cgame/offhandweapons.cpp:434 (140192550)
void CG_SetEquippedOffHand(LocalClientNum_t localClientNum, Weapon offHandWeapon)
{
	cgArray->equippedOffHand = offHandWeapon;
	CG_MenuShowNotify(localClientNum, MENU_NOTIFY_WEAPON);
}
#endif
