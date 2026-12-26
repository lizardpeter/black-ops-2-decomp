// Shellshock parameter loading, sprint duration and shield segment calculation.
#include "bgame/bg_misc_store.h"
#include "bgame/bg_weapons_store.h"
#include <cstdlib>
#include <cstring>

#define MS __attribute__((ms_abi))
extern "C" char *MS Copy(char *dest, const char *src, size_t count) { return strncpy(dest, src, count); }
extern "C" double MS HostAtof(const char *s) { return atof(s); }
extern "C" int MS HostAtoi(const char *s) { return atoi(s); }

WeaponVariantDef *bg_weaponVariantDefs[256];
WeaponAttachment *bg_weaponAttachmentDefault;
const dvar_t *perk_sprintMultiplier;
const dvar_t *bg_shock_screenBlurBlendTime;
const dvar_t *bg_shock_screenBlurBlendFadeTime;
const dvar_t *bg_shock_screenFlashShotFadeTime;
const dvar_t *bg_shock_screenFlashWhiteFadeTime;
const dvar_t *bg_shock_screenType;
const dvar_t *bg_shock_viewKickPeriod;
const dvar_t *bg_shock_viewKickRadius;
const dvar_t *bg_shock_sound;
const dvar_t *bg_shock_soundLoop;
const dvar_t *bg_shock_soundLoopSilent;
const dvar_t *bg_shock_soundEnd;
const dvar_t *bg_shock_soundEndAbort;
const dvar_t *bg_shock_soundFadeInTime;
const dvar_t *bg_shock_soundFadeOutTime;
const dvar_t *bg_shock_soundLoopFadeTime;
const dvar_t *bg_shock_soundLoopEndDelay;
const dvar_t *bg_shock_soundRoomType;
const dvar_t *bg_shock_soundDryLevel;
const dvar_t *bg_shock_soundWetLevel;
const dvar_t *bg_shock_soundModEndDelay;
const dvar_t *bg_shock_lookControl;
const dvar_t *bg_shock_lookControl_fadeTime;
const dvar_t *bg_shock_lookControl_maxpitchspeed;
const dvar_t *bg_shock_lookControl_maxyawspeed;
const dvar_t *bg_shock_lookControl_mousesensitivityscale;
const dvar_t *bg_shock_movement;
const dvar_t *bg_shock_animation;
const dvar_t *bg_shock_visionset_name;
const dvar_t *bg_shock_visionset_inTime;
const dvar_t *bg_shock_visionset_outTime;

extern "C" int CheckShock(unsigned char *image, const unsigned *rva, unsigned seed)
{
	unsigned state = seed;
	auto next = [&]() { state = state * 1664525u + 1013904223u; return state >> 8; };
	const dvar_t **globals[] = {
		&bg_shock_screenBlurBlendTime,
		&bg_shock_screenBlurBlendFadeTime,
		&bg_shock_screenFlashShotFadeTime,
		&bg_shock_screenFlashWhiteFadeTime,
		&bg_shock_screenType,
		&bg_shock_viewKickPeriod,
		&bg_shock_viewKickRadius,
		&bg_shock_sound,
		&bg_shock_soundLoop,
		&bg_shock_soundLoopSilent,
		&bg_shock_soundEnd,
		&bg_shock_soundEndAbort,
		&bg_shock_soundFadeInTime,
		&bg_shock_soundFadeOutTime,
		&bg_shock_soundLoopFadeTime,
		&bg_shock_soundLoopEndDelay,
		&bg_shock_soundRoomType,
		&bg_shock_soundDryLevel,
		&bg_shock_soundWetLevel,
		&bg_shock_soundModEndDelay,
		&bg_shock_lookControl,
		&bg_shock_lookControl_fadeTime,
		&bg_shock_lookControl_maxpitchspeed,
		&bg_shock_lookControl_maxyawspeed,
		&bg_shock_lookControl_mousesensitivityscale,
		&bg_shock_movement,
		&bg_shock_animation,
		&bg_shock_visionset_name,
		&bg_shock_visionset_inTime,
		&bg_shock_visionset_outTime,
	};
	dvar_t vars[30] = {};
	const char *strings[] = {"", "short", "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef-extra"};
	for (int i = 0; i < 30; ++i)
	{
		auto &v = vars[i];
		if ((i >= 8 && i < 12) || i == 16 || i == 27)
		{
			v.type = next() % 3 ? DVAR_TYPE_STRING : DVAR_TYPE_ENUM;
			v.domain.enumeration.strings = strings;
			v.domain.enumeration.stringCount = next() % 4 ? 3 : 0;
			if (v.type == DVAR_TYPE_STRING)
				v.current.string = strings[next() % 3];
			else
				v.current.integer = next() % 3;
		}
		else if (next() % 7 == 0)
		{
			v.type = DVAR_TYPE_STRING;
			v.current.string = next() & 1 ? "-3.45" : "0.001";
		}
		else if (i == 4)
		{
			v.type = DVAR_TYPE_ENUM;
			v.current.integer = next() % 3;
		}
		else if (i == 7 || i == 20 || i == 26)
		{
			v.type = DVAR_TYPE_BOOL;
			v.current.enabled = next() & 1;
		}
		else if (next() % 6 == 0)
		{
			v.type = DVAR_TYPE_INT;
			v.current.integer = int(next() % 201) - 100;
		}
		else
		{
			v.type = DVAR_TYPE_FLOAT;
			v.current.value = float(int(next() % 100001) - 50000) * 0.0005f;
			if (next() % 37 == 0)
				v.current.value = __builtin_nanf("");
		}
		*globals[i] = next() % 10 ? &v : nullptr;
		*reinterpret_cast<const dvar_t **>(image + rva[9 + i]) = *globals[i];
	}
	shellshock_parms_t a, b;
	memset(&a, 0xA5, sizeof(a));
	memset(&b, 0xA5, sizeof(b));
	using Shock = void (MS *)(shellshock_parms_t *);
	reinterpret_cast<Shock>(image + rva[0])(&a);
	BG_SetShellShockParmsFromDvars(&b);
	for (unsigned i = 0; i < sizeof(a); ++i)
		if (reinterpret_cast<unsigned char *>(&a)[i] != reinterpret_cast<unsigned char *>(&b)[i])
			return i + 1;

	WeaponDef def = {};
	WeaponVariantDef variant = {};
	WeaponAttachment att = {};
	WeaponAttachment *regular[] = {&att};
	variant.attachments = regular;
	bg_weaponAttachmentDefault = &att;
	*reinterpret_cast<WeaponAttachment **>(image + rva[4]) = &att;
	bg_weaponVariantDefs[1] = &variant;
	reinterpret_cast<WeaponVariantDef **>(image + rva[3])[1] = &variant;
	variant.weapDef = &def;
	variant.perks[1] = next();
	def.sprintDurationScale = float(next() % 1000) * 0.0025f;
	playerState_s ps = {};
	ps.weapon.weaponIdx = 1;
	ps.perks[1] = next();
	ps.eFlags = next();
	ps.sprintDuration = int(next() % 20000) - 50;
	perk_sprintMultiplier = bg_shock_soundDryLevel;
	*reinterpret_cast<const dvar_t **>(image + rva[5]) = perk_sprintMultiplier;
	using Sprint = int (MS *)(const playerState_s *);
	if (reinterpret_cast<Sprint>(image + rva[1])(&ps) != BG_GetMaxSprintTime(&ps))
		return 1000;
	using Segment = int (MS *)(float, float, float, int);
	const float lo = -float(next() % 41), hi = float(next() % 41);
	const int count = next() & 1 ? 16 : 8;
	const float pos = seed % 41 ? float(int(next() % 400) - 200) * 0.25f : __builtin_nanf("");
	if (reinterpret_cast<Segment>(image + rva[2])(pos, lo, hi, count) != EncodeShieldPosToSegment(pos, lo, hi, count))
		return 1001;
	return 0;
}
