// Drive the complete reload through the weapon and attachment getters on each side.
#include "bgame/bg_weapons_store.h"
#include "bgame/bg_vehicle_store.h"
#include <cmath>
#include <cstring>

#define MS __attribute__((ms_abi))
WeaponVariantDef *bg_weaponVariantDefs[256];
const dvar_t *player_clipSizeMultiplier, *player_disableWeaponsOnVehicle;

extern "C" int CheckReload(unsigned char *image, const unsigned *rva, unsigned seed)
{
	unsigned state = seed;
	auto next = [&]() { state = state * 1664525u + 1013904223u; return state >> 8; };
	WeaponDef defs[3] = {};
	WeaponVariantDef variants[3] = {};
	WeaponAttachment attachments[4] = {};
	WeaponAttachmentUnique uniques[4] = {};
	WeaponAttachment *regular[4];
	WeaponAttachmentUnique *specific[4];
	dvar_t multiplier = {}, disable = {};
	multiplier.type = DVAR_TYPE_FLOAT;
	multiplier.current.value = float(next() % 8 + 1) * 0.25f;
	disable.type = DVAR_TYPE_BOOL;
	disable.current.enabled = next() & 1;
	player_disableWeaponsOnVehicle = &disable;
	player_clipSizeMultiplier = &multiplier;
	*reinterpret_cast<const dvar_t **>(image + rva[2]) = &multiplier;
	*reinterpret_cast<const dvar_t **>(image + rva[3]) = &disable;

	for (int i = 0; i < 4; ++i)
	{
		regular[i] = &attachments[i];
		specific[i] = i && next() % 4 == 0 ? nullptr : &uniques[i];
		attachments[i].clipSizeScale = next() % 3 ? 1.0f : 1.25f;
		attachments[i].iClipSize = next() % 128;
		attachments[i].attachmentType = next() % 5 ? (eAttachment)i : ATTACHMENT_STACKFIRE;
		uniques[i].iReloadAmmoAdd = next() % 2 ? next() % 20 : 0;
		uniques[i].iReloadStartAdd = next() % 2 ? next() % 10 : 0;
	}
	for (int i = 1; i < 3; ++i)
	{
		bg_weaponVariantDefs[i] = &variants[i];
		reinterpret_cast<WeaponVariantDef **>(image + rva[1])[i] = &variants[i];
		variants[i].weapDef = &defs[i];
		variants[i].iClipSize = next() % 50 + 1;
		variants[i].attachments = regular;
		variants[i].attachmentUniques = specific;
		defs[i].bDualWield = true;
		defs[i].inventoryType = i == 1 ? WEAPINVENTORY_PRIMARY : WEAPINVENTORY_DWLEFTHAND;
		defs[i].dualWieldWeaponIndex = 3 - i;
		defs[i].fuelTankWeapon = next() % 4 == 0;
		defs[i].iReloadStartAdd = next() % 2 ? next() % 12 : 0;
		defs[i].iReloadAmmoAdd = next() % 2 ? next() % 30 : 0;
	}
	playerState_s a = {};
	a.weapon.weaponIdx = 1;
	a.weapon.attachment1 = next() % 4;
	a.weapon.attachment2 = next() % 4;
	a.weapon.attachment3 = next() % 4;
	for (int i = 1; i < 3; ++i)
	{
		int slot = i == 1 ? next() % 7 : 7 + next() % 8;
		a.heldWeapons[slot].weapon = a.weapon;
		a.heldWeapons[slot].weapon.weaponIdx = i;
		a.heldWeapons[slot].fuelTankTime = 93;
		a.ammoInClip[slot].count = next() % 64;
		a.ammoNotInClip[slot].count = next() % 4 ? next() % 120 : 0;
	}
	a.bRunLeftGun = next() & 1;
	a.weaponstate = 11 + next() % 8;
	a.weaponstateLeft = 11 + next() % 8;
	a.eFlags = next();
	a.eFlags2 = next();
	a.predictableEventSequence = seed % 256;
	for (int i = 0; i < 4; ++i)
	{
		a.predictableEvents[i] = next();
		a.predictableEventParms[i] = next();
	}
	playerState_s b = a;
	reinterpret_cast<void (MS *)(playerState_s *)>(image + rva[0])(&a);
	PM_ReloadClip(&b);
	const auto *original = reinterpret_cast<const unsigned char *>(&a);
	const auto *rebuilt = reinterpret_cast<const unsigned char *>(&b);
	for (unsigned i = 0; i < sizeof(a); ++i)
		if (original[i] != rebuilt[i])
			return i + 1;
	return 0;
}

const dvar_t *bg_weaponOffscreenReloadScale;
WeaponAttachment *bg_weaponAttachmentDefault;

extern "C" int CheckInventory(unsigned char *image, const unsigned *rva, unsigned seed)
{
	unsigned state = seed;
	auto next = [&]() { state = state * 1664525u + 1013904223u; return state >> 8; };
	auto value = [&]() { return float(int(next() % 401) - 200) / 127.0f; };
	WeaponDef defs[8] = {};
	WeaponVariantDef variants[8] = {};
	WeaponAttachment attachments[4] = {};
	WeaponAttachmentUnique uniques[4] = {};
	WeaponAttachment *regular[4];
	WeaponAttachmentUnique *specific[4];
	dvar_t multiplier = {};
	multiplier.type = DVAR_TYPE_FLOAT;
	multiplier.current.value = value() * 4.0f;
	bg_weaponOffscreenReloadScale = &multiplier;
	bg_weaponAttachmentDefault = &attachments[0];
	*reinterpret_cast<const dvar_t **>(image + rva[12]) = &multiplier;
	*reinterpret_cast<WeaponAttachment **>(image + rva[11]) = bg_weaponAttachmentDefault;
	for (int i = 0; i < 4; ++i)
	{
		regular[i] = &attachments[i];
		specific[i] = &uniques[i];
		attachments[i].fAdsZoomFov1 = next() % 3;
		attachments[i].fAdsZoomFov2 = next() % 3;
		attachments[i].fAdsZoomFov3 = next() % 3;
		attachments[i].fReloadTimeScale = 0.25f * (next() % 9);
		attachments[i].bDualMag = next() & 1;
		uniques[i].bSegmentedReload = next() & 1;
	}
	Weapon weapons[8] = {};
	for (int i = 0; i < 8; ++i)
	{
		bg_weaponVariantDefs[i] = &variants[i];
		reinterpret_cast<WeaponVariantDef **>(image + rva[10])[i] = &variants[i];
		WeaponDef &def = defs[i];
		WeaponVariantDef &var = variants[i];
		weapons[i].weaponIdx = i;
		weapons[i].attachment1 = next() % 4;
		weapons[i].attachment2 = next() % 4;
		weapons[i].attachment3 = next() % 4;
		var.weapDef = &def;
		var.attachments = regular;
		var.attachmentUniques = specific;
		var.bDualMag = next() % 4 == 0;
		var.bIgnoreAttachments = next() % 3 == 0;
		var.iReloadTime = next() % 4000;
		var.fAdsZoomFov1 = next() % 3;
		var.fAdsZoomFov2 = next() % 3;
		var.fAdsZoomFov3 = next() % 3;
		var.altWeaponIndex = next() % 8;
		def.offhandSlot = next() % 2 ? 0 : next() % 5;
		def.weapType = (weapType_t)(next() % 9);
		def.weapClass = (weapClass_t)(next() % 14);
		def.inventoryType = (weapInventoryType_t)(next() % 6);
		def.dualWieldWeaponIndex = next() % 8;
		def.bDualWield = next() & 1;
		def.bCanUseInVehicle = next() % 5 == 0;
		def.bSegmentedReload = next() % 4 == 0;
		def.hasDetonator = next() % 4 == 0;
		def.iRaiseTime = next() % 1200;
		def.iDropTime = next() % 1200;
		def.hipIdleSpeed = value();
		def.adsIdleSpeed = value();
		def.aimDownSight = next() & 1;
	}

	playerState_s ps = {};
	ps.weapon = weapons[next() % 8];
	ps.offHandWeapon = weapons[next() % 8];
	ps.meleeWeapon = weapons[next() % 8];
	ps.weaponstate = next() % 32;
	ps.weapFlags = next();
	ps.holdBreathScale = value() * 2.0f;
	ps.fWeaponPosFrac = value();
	ps.bRunLeftGun = next() & 1;
	ps.throwBackGrenadeTimeLeft = int(next() % 5) - 2;
	for (int i = 0; i < NUM_HELD_WEAPONS; ++i)
	{
		ps.heldWeapons[i].weapon = weapons[next() % 8];
		ps.heldWeapons[i].quickReload = next() & 1;
		ps.heldWeapons[i].fuelTankTime = next();
		ps.ammoInClip[i].count = next() % 2;
		ps.ammoNotInClip[i].count = next() % 3;
	}
	using Copy = void (MS *)(unsigned char *, const char *);
	using Trace = bool (MS *)(BulletFireParams *, BulletTraceResults *, float);
	using QuickReload = int (MS *)(const playerState_s *, Weapon);
	using Offhand = Weapon (MS *)(const playerState_s *, int);
	using Take = void (MS *)(playerState_s *, Weapon);
	using Zoom = int (MS *)(const playerState_s *);
	using Reload = int (MS *)(playerState_s *);
	using QuickSwitch = bool (MS *)(Weapon, Weapon, int);
	using Speed = float (MS *)(const playerState_s *);
	using Increment = void (MS *)(const playerState_s *, float, int *);

	char source[128];
	for (char &c : source)
		c = (char)next();
	source[seed % sizeof(source)] = 0;
	unsigned char a[144] = {}, b[144] = {};
	reinterpret_cast<Copy>(image + rva[0])(a + 8, source);
	BG_StringCopy(b + 8, source);
	if (memcmp(a, b, sizeof(a)))
		return 1;
	BulletFireParams bp = {};
	BulletTraceResults br = {};
	br.trace.hitType = seed % 6;
	br.trace.hitId = next() & 1 ? 1022 : next() % 1024;
	for (int i = 0; i < 3; ++i)
	{
		bp.dir[i] = value();
		br.trace.normal[i] = value();
		br.hitPos[i] = value();
	}
	if (!(seed % 7))
	{
		bp.dir = {};
		bp.dir.x = 1.0f;
		br.trace.normal[0] = -0.125f;
	}
	float dist = value();
	auto copy = bp;
	bool advanced = reinterpret_cast<Trace>(image + rva[1])(&bp, &br, dist);
	if (advanced != BG_AdvanceTrace(&copy, &br, dist) || memcmp(&bp, &copy, sizeof(bp)))
		return 2;
	const Weapon target = weapons[seed % 8];
	if (reinterpret_cast<QuickReload>(image + rva[2])(&ps, target) != BG_PlayerWeaponQuickReload(&ps, target))
		return 3;
	const int slot = next() % 5;
	if (reinterpret_cast<Offhand>(image + rva[3])(&ps, slot).weaponData != BG_GetFirstAvailableOffhand(&ps, slot).weaponData)
		return 4;
	playerState_s other = ps;
	reinterpret_cast<Take>(image + rva[4])(&ps, target);
	BG_TakeHeldWeapon(&other, target);
	if (memcmp(&ps, &other, sizeof(ps)))
		return 5;
	if (reinterpret_cast<Zoom>(image + rva[5])(&ps) != BG_UsingVariableZoomWeapon(&ps))
		return 6;
	if (reinterpret_cast<Reload>(image + rva[6])(&ps) != PM_GetWeaponOnVehicleReloadTime(&ps))
		return 7;
	int weaponState = next() % 7;
	if (reinterpret_cast<QuickSwitch>(image + rva[7])(ps.weapon, target, weaponState) != BG_IsQuickSwitch(ps.weapon, target, weaponState))
		return 8;
	const float original = reinterpret_cast<Speed>(image + rva[8])(&ps);
	const float rebuilt = BG_GetWeaponIdleSpeed(&ps);
	if (memcmp(&original, &rebuilt, sizeof(float)))
		return 9;
	int first = next(), second = first;
	const float frame = value();
	reinterpret_cast<Increment>(image + rva[9])(&ps, frame, &first);
	BG_IncrementWeaponMovementIdleTime(&ps, frame, &second);
	return first == second ? 0 : 10;
}

pmoveHandler_t pmoveHandlers[2];
const dvar_t *cg_useWeaponBasedVariableZoom;
static Weapon Selected(playerState_s *ps, LocalClientNum_t local)
{
	return local ? ps->offHandWeapon : ps->weapon;
}

extern "C" Weapon MS GetWeapon(playerState_s *ps, LocalClientNum_t local) { return Selected(ps, local); }
extern "C" float MS HostSin(float x) { return sinf(x); }
extern "C" float MS HostPow(float x, float y) { return powf(x, y); }

extern "C" int CheckSight(unsigned char *image, const unsigned *rva, unsigned seed)
{
	unsigned state = seed;
	auto next = [&]() { state = state * 1664525u + 1013904223u; return state >> 8; };
	auto sample = [&]() { return float(int(next() % 501) - 250) * 0.125f; };
	WeaponDef defs[3] = {};
	WeaponVariantDef variants[3] = {};
	WeaponAttachment att = {};
	WeaponAttachment *regular[30] = {};
	WeaponAttachmentUnique *specific[30] = {};
	regular[0] = next() & 1 ? &att : nullptr;
	regular[ATTACHMENT_VZOOM] = &att;
	att.clipSizeScale = 1.0f;
	dvar_t enabled = {}, scale = {};
	enabled.type = DVAR_TYPE_BOOL;
	enabled.current.enabled = next() & 1;
	cg_useWeaponBasedVariableZoom = &enabled;
	*reinterpret_cast<const dvar_t **>(image + rva[8]) = &enabled;
	scale.type = DVAR_TYPE_FLOAT;
	scale.current.value = 1.0f;
	player_clipSizeMultiplier = &scale;
	*reinterpret_cast<const dvar_t **>(image + rva[9]) = &scale;
	bg_weaponAttachmentDefault = &att;
	*reinterpret_cast<WeaponAttachment **>(image + rva[10]) = &att;
	Weapon weapons[3] = {};
	for (int i = 0; i < 3; ++i)
	{
		weapons[i].weaponIdx = i;
		if (next() % 2)
			weapons[i].attachment1 = ATTACHMENT_VZOOM;
		bg_weaponVariantDefs[i] = &variants[i];
		reinterpret_cast<WeaponVariantDef **>(image + rva[6])[i] = &variants[i];
		variants[i].weapDef = &defs[i];
		variants[i].attachments = regular;
		variants[i].attachmentUniques = specific;
		variants[i].iAttachments = next() << 8;
		variants[i].iClipSize = next() % 10 + 1;
		auto &def = defs[i];
		def.aimDownSight = next() % 4;
		def.noAdsWhenMagEmpty = next() & 1;
		def.bAltWeaponAdsOnly = next() & 1;
		def.overlayReticle = next() & 1;
		def.fuelTankWeapon = next() & 1;
		def.bNoPartialReload = next() & 1;
		def.iReloadAmmoAdd = next() % 6;
		def.hasDetonator = next() % 5 == 0;
		def.guidedMissileType = next() % 8;
		def.unlimitedAmmo = next() % 7 == 0;
		def.bDualWield = next() & 1;
		def.dualWieldWeaponIndex = i == 1 ? 2 : 1;
		def.vDuckedOfs = {{sample(), sample(), sample()}};
		def.vProneOfs = {{sample(), sample(), sample()}};
	}

	pmove_t pm = {};
	pml_t pml = {};
	pm.handler = next() & 1;
	pm.localClientNum = next() & 1;
	pmoveHandlers[pm.handler].getPlayerWeapon = Selected;
	*reinterpret_cast<decltype(&GetWeapon) *>(image + rva[7] + pm.handler * 0x48 + 0x30) = GetWeapon;
	pm.cmd.serverTime = next() % 300;
	pm.cmd.button_bits.array[0] = next() << 8 | next();
	pm.oldcmd.button_bits.array[0] = next() << 8;
	pm.cmd.forwardmove = next() % 2;
	pm.cmd.rightmove = next() % 2;
	pml.almostGroundPlane = next() & 1;
	playerState_s ps = {};
	ps.weapon = weapons[next() % 11 ? 1 : 0];
	ps.offHandWeapon = weapons[2];
	ps.pm_type = next() % 12;
	ps.linkFlags = next();
	ps.otherFlags = next();
	ps.eFlags = next();
	ps.eFlags2 = next() << 8;
	ps.pm_flags = next() % 3 ? next() & 1 : next();
	ps.weapFlags = next() % 3 ? 0 : next();
	ps.waterlevel = next() % 6;
	ps.weaponstate = next() % 65;
	ps.fWeaponPosFrac = next() % 2 ? 1.0f : 0.75f;
	ps.adsZoomLatchTime = next() % 200;
	ps.adsZoomLatchState = next() & 1;
	ps.adsZoomSelect = next();
	ps.predictableEventSequence = next();
	ps.bRunLeftGun = next() & 1;
	for (int i = 1; i < 3; ++i)
	{
		const int slot = i * 5 + next() % 5;
		if (next() % 8)
			ps.heldWeapons[slot].weapon = weapons[i];
		ps.heldWeapons[slot].adsZoomSelect = int(next() % 5) - 2;
		ps.heldWeapons[slot].fuelTankTime = int(next() % 3) - 1;
		ps.ammoInClip[slot].count = next() & 1 ? next() % 14 : 0;
		ps.ammoNotInClip[slot].count = next() & 1 ? next() % 14 : 0;
	}
	using Allowed = bool (MS *)(pmove_t *, pml_t *);
	using Update = void (MS *)(pmove_t *, pml_t *);
	using Empty = void (MS *)(playerState_s *);
	using Reload = int (MS *)(playerState_s *);
	using Offset = void (MS *)(float, const WeaponDef *, vec3_t &);
	pm.ps = &ps;
	if (reinterpret_cast<Allowed>(image + rva[0])(&pm, &pml) != PM_IsAdsAllowed(&pm, &pml))
		return 1;
	playerState_s a = ps, b = ps;
	pm.ps = &a;
	reinterpret_cast<Update>(image + rva[1])(&pm, &pml);
	pm.ps = &b;
	PM_UpdateAimDownSightFlag(&pm, &pml);
	if (memcmp(&a, &b, sizeof(a)))
		return 2;
	pm.ps = &a;
	reinterpret_cast<Update>(image + rva[2])(&pm, &pml);
	pm.ps = &b;
	PM_UpdateScopeZoom(&pm, &pml);
	if (memcmp(&a, &b, sizeof(a)))
		return 3;
	reinterpret_cast<Empty>(image + rva[3])(&a);
	BG_SwitchWeaponsIfEmpty(&b);
	if (memcmp(&a, &b, sizeof(a)))
		return 4;
	if (reinterpret_cast<Reload>(image + rva[4])(&a) != PM_Weapon_AllowReload(&b))
		return 5;
	const float frac = float(next() % 125) / 100.0f;
	vec3_t x, y;
	reinterpret_cast<Offset>(image + rva[5])(frac, &defs[1], x);
	BG_CalcVehicleTurretWeaponPosOffset(frac, &defs[1], y);
	return memcmp(&x, &y, sizeof(x)) ? 6 : 0;
}
