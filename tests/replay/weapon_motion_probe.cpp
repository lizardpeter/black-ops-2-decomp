// Compare position, angles and each weaponState_t byte with both Store builds.
#include "bgame/bg_weapons_view_store.h"
#include "universal/dvar.h"
#include <cstring>
#include <xmmintrin.h>

#define MS __attribute__((ms_abi))
WeaponVariantDef *bg_weaponVariantDefs[256];
WeaponAttachment *bg_weaponAttachmentDefault;
const dvar_t *perk_sprintRecoveryMultiplier, *player_disableWeaponsOnVehicle, *mantle_enable;

static unsigned char *image;
static const unsigned *rva;
int Mantle_GetDuration(const playerState_s *) { return 700; }
extern "C" int MS Duration(const playerState_s *ps) { return Mantle_GetDuration(ps); }
extern "C" __m128 Store_SinCosPair(float yaw, float pitch)
{
	return reinterpret_cast<__m128 (MS *)(float, float)>(image + rva[8])(yaw, pitch);
}
extern "C" __m128 __libm_sse2_sincosf_(float angle)
{
	return reinterpret_cast<__m128 (MS *)(float)>(image + rva[9])(angle);
}

extern "C" int CheckMotion(unsigned char *base, const unsigned *addresses, unsigned seed)
{
	image = base;
	rva = addresses;
	unsigned state = seed;
	auto next = [&]() { state = state * 1664525u + 1013904223u; return state >> 8; };
	auto value = [&]() { return float(next() % 120) * 0.037f; };
	auto vec = [&]() { return vec3_t{{value(), -value(), value()}}; };
	WeaponDef def = {};
	WeaponVariantDef variant = {};
	WeaponAttachment attachments[4] = {};
	WeaponAttachment *regular[4];
	WeaponAttachmentUnique *specific[4] = {};
	variant.attachments = regular;
	variant.attachmentUniques = specific;
	variant.weapDef = &def;
	bg_weaponVariantDefs[1] = &variant;
	bg_weaponAttachmentDefault = &attachments[0];
	reinterpret_cast<WeaponVariantDef **>(image + rva[4])[1] = &variant;
	*reinterpret_cast<WeaponAttachment **>(image + rva[5]) = bg_weaponAttachmentDefault;
	dvar_t multiplier = {};
	multiplier.type = DVAR_TYPE_FLOAT;
	multiplier.current.value = value();
	perk_sprintRecoveryMultiplier = &multiplier;
	*reinterpret_cast<const dvar_t **>(image + rva[6]) = &multiplier;
	def.aimDownSight = next() & 1;
	def.overlayReticle = next() % 5 == 0;
	def.vDuckedOfs = vec();
	def.vProneOfs = vec();
	def.sprintOutTime = next() % 300;
	def.sprintInTime = next() % 300;
	def.vStandMove = vec();
	def.vStandRot = vec();
	def.vDuckedMove = vec();
	def.vSprintOfs = vec();
	def.vSprintRot = vec();
	def.vRideOfs = vec();
	def.vRideRot = vec();
	def.vDtpOfs = vec();
	def.vDtpRot = vec();
	def.vMantleOfs = vec();
	def.vMantleRot = vec();
	def.vSlideOfs = vec();
	def.vSlideRot = vec();
	def.vDuckedRot = vec();
	def.vProneMove = vec();
	def.vProneRot = vec();
	def.vStrafeMove = vec();
	def.vStrafeRot = vec();
	def.fPosMoveRate = value();
	def.fPosProneMoveRate = value();
	def.fStandMoveMinSpeed = next() % 120;
	def.fDuckedMoveMinSpeed = next() % 120;
	def.fProneMoveMinSpeed = next() % 120;
	def.fPosRotRate = value();
	def.fPosProneRotRate = value();
	def.dtpInTime = next() % 300;
	def.dtpOutTime = next() % 300;
	def.slideInTime = next() % 300;
	def.fAdsAimPitch = value();
	def.swayMaxAngle = value();
	def.swayLerpSpeed = value();
	def.swayPitchScale = value();
	def.swayYawScale = value();
	def.swayHorizScale = value();
	def.swayVertScale = value();
	def.swayShellShockScale = value();
	def.adsSwayMaxAngle = value();
	def.adsSwayLerpSpeed = value();
	def.adsSwayPitchScale = value();
	def.adsSwayYawScale = value();
	variant.fAdsSwayHorizScale = value();
	variant.fAdsSwayVertScale = value();
	for (int i = 0; i < 4; ++i)
	{
		auto &att = attachments[i];
		regular[i] = &att;
		att.strafeRotR = value();
		att.standMoveF = value();
		att.vStandRot = vec();
		att.swayOverride = next() & 1;
		att.swayMaxAngle = value();
		att.swayLerpSpeed = value();
		att.swayPitchScale = value();
		att.swayYawScale = value();
		att.swayHorizScale = value();
		att.swayVertScale = value();
		att.adsSwayOverride = next() & 1;
		att.adsSwayMaxAngle = value();
		att.adsSwayLerpSpeed = value();
		att.adsSwayPitchScale = value();
		att.adsSwayYawScale = value();
		att.fAdsSwayHorizScale = value();
		att.fAdsSwayVertScale = value();
	}
	playerState_s ps = {};
	ps.weapon.weaponIdx = 1;
	ps.weapon.attachment1 = next() % 4;
	ps.weapon.attachment2 = next() % 4;
	ps.weapon.attachment3 = next() % 4;
	ps.meleeWeapon = ps.offHandWeapon = ps.weapon;
	ps.perks[1] = (next() & 1) << 25;
	variant.perks[1] = (next() & 1) << 25;
	ps.eFlags = (next() & 12) | (next() % 8 == 0 ? 0x4000 : 0);
	ps.pm_flags = next() & 0x20000C;
	ps.mantleTimer = next() % 700;
	ps.weaponTime = next() % 400;
	const int states[] = {0, 11, 19, 20, 21, 36, 37, 38, 49, 50, 51, 52};
	ps.weaponstate = states[next() % 12];
	ps.weaponstateLeft = next() % 12;
	ps.fWeaponPosFrac = (next() % 9) * 0.125f;
	ps.speed = next() % 300 + 60;
	ps.velocity = vec();
	ps.viewangles = vec();
	weaponState_t ws = {};
	ws.ps = &ps;
	ws.xyspeed = next() % 400 + 1;
	ws.frametime = (next() % 100) * 0.001f;
	ws.swayViewAngles = vec();
	ws.baseAngles = vec();
	ws.baseOrigin = vec();
	ws.swayAngles = vec();
	ws.swayOrigin = vec();
	ws.time = next() % 1200;
	ws.shellShockDuration = 800;
	ws.shellShockFadeTime = 600;
	const float speed = value();
	for (int i = 0; i < 4; ++i)
	{
		weaponState_t a = ws, b = ws;
		vec3_t pos = vec(), angles = vec(), p = pos, ang = angles;
		if (i == 0)
		{
			BG_CalculateWeaponMovement_Base_Internal_WeaponState(&a, pos, angles);
			reinterpret_cast<void (MS *)(weaponState_t *, vec3_t &, vec3_t &)>(image + rva[i])(&b, p, ang);
		}
		else if (i == 1)
		{
			BG_CalculateWeaponMovement_Base_Internal_Movement(&a, speed, pos, angles);
			reinterpret_cast<void (MS *)(weaponState_t *, float, vec3_t &, vec3_t &)>(image + rva[i])(&b, speed, p, ang);
		}
		else
		{
			(i == 2 ? BG_CalculateWeaponMovement_Base : BG_CalculateWeaponMovement_Sway)(&a);
			reinterpret_cast<void (MS *)(weaponState_t *)>(image + rva[i])(&b);
		}
		if (memcmp(&pos, &p, sizeof(pos)) || memcmp(&angles, &ang, sizeof(ang)))
			return (i + 1) * 1000;
		for (unsigned j = 0; j < sizeof(ws); ++j)
			if (reinterpret_cast<unsigned char *>(&a)[j] != reinterpret_cast<unsigned char *>(&b)[j])
				return (i + 1) * 1000 + j;
	}
	return 0;
}
