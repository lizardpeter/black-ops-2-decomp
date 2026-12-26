// cgame/cg_scr_main.cpp and cgame_mp/cg_scr_main_mp.cpp, Store build: the client scripts' commands of entities, lights and
// weapons, continued. Each comment gives the server's address and line and the Store MP's address. What follows an error is
// the original's too (see cgame/cg_scr_main_store.cpp).
#define T6_SOURCE "cgame/cg_scr_main.cpp"
#ifdef T6_STORE
#include "cgame/cg_scr_commands_store.h"
#include "cgame_mp/cg_draw_mp_store.h"

#include <string.h>
#include <xmmintrin.h>

extern "C" float acosf(float x);
extern "C" int tolower(int c);

// ---- entities --------------------------------------------------------------------------------------------------------

// 0048DF80  cgame/cg_scr_main.cpp:2680 (14012E4D0)
void CScr_IsPlayingLoopSound(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, CScr_GetEntity(entref)->nextState.loopSoundId != 0);
}
// 004967D0  cgame/cg_scr_main.cpp:10742 (14013CCA0)
void CScrCmd_GetEntityNumber(scr_entref_t entref)
{
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, CScr_GetEntity(entref)->nextState.number);
}
// 0049B580  cgame/cg_scr_main.cpp:13312 (1401424D0)
void CScrCmd_IsPlayer(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, CScr_GetEntity(entref)->nextState.eType == ET_PLAYER);
}
// 0049B660  cgame/cg_scr_main.cpp:13367 (140142690)
void CScrCmd_IsAI(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, CScr_GetEntity(entref)->nextState.eType == ET_ACTOR);
}
Material *Material_RegisterHandle(const char *name, int imageTrack, bool errorIfMissing, int waitTime);
// 0049B780  cgame/cg_scr_main.cpp:13413 (1401428D0)
void CScr_SetCompassIcon(scr_entref_t entref)
{
	enum { HAS_COMPASS_ICON = 0x400000 };  // descriptive
	centity_t *cent = CScr_GetEntity(entref);
	const char *name = CScr_GetString(0);
	cent->packed_bits[0] |= HAS_COMPASS_ICON;
	cent->compassMaterial = Material_RegisterHandle(name, 7, true, -1);
}
static void CScr_AddCEntity(const centity_t *cent, LocalClientNum_t localClientNum)  // name made up: CScr_AddEntity
{
	Scr_AddObject(SCRIPTINSTANCE_CLIENT, Scr_GetEntityId(SCRIPTINSTANCE_CLIENT, cent->nextState.number, 0, localClientNum));
}
// 00493950  cgame/cg_scr_main.cpp:7329 (140138180)
void CScr_GetEntByNum()
{
	const LocalClientNum_t localClientNum = CScr_GetLocalClientNum(0);
	const centity_t *cent = CG_GetEntity(localClientNum, Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1));
	if (cent->packed_bits[0] & NEXT_VALID)
		CScr_AddCEntity(cent, localClientNum);
	else
		Scr_AddUndefined(SCRIPTINSTANCE_CLIENT);
}
// 00493C40  cgame/cg_scr_main.cpp:7514 (140138650)
void CScr_GetNonPredictedLocalPlayer()
{
	const LocalClientNum_t localClientNum = CScr_GetLocalClientNum(0);
	if (LocalClientIsActive(localClientNum))
	{
		const centity_t *cent = CG_GetEntity(localClientNum, cgArray->clientNum);
		if (cent->packed_bits[0] & NEXT_VALID)
		{
			CScr_AddCEntity(cent, localClientNum);
			return;
		}
	}
	Scr_AddUndefined(SCRIPTINSTANCE_CLIENT);
}
// 00491610  cgame/cg_scr_main.cpp:6101 (140135780)
void CScrCmd_IsLocalPlayerViewLinked(scr_entref_t entref)
{
	const centity_t *cent = CScr_GetEntity(entref);
	CScr_GetLocalClientNum(0);
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, cent->nextState.number == cgArray->predictedPlayerState.viewlocked_entNum);
}
// 004A5CA0  cgame_mp/cg_scr_main_mp.cpp:682 (14014A820)
void CScrCmd_IsRemoteControlling(scr_entref_t entref)
{
	enum { EF2_REMOTE_CONTROLLING = 0x10000002 };  // descriptive
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, (CScr_GetEntity(entref)->prevState.eFlags2 & EF2_REMOTE_CONTROLLING) != 0);
}
// 004A5BE0  cgame_mp/cg_scr_main_mp.cpp:663 (14014A700)
void CScrCmd_IsBurning(scr_entref_t entref)
{
	enum { EF2_BURNING = 0x200000, IS_BURNING = 0x100 };  // the first descriptive, the second centity_t.isBurning
	const centity_t *cent = CScr_GetEntity(entref);
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, cent->prevState.eFlags2 & EF2_BURNING || cent->packed_bits[0] & IS_BURNING);
}
// 004A6070  cgame_mp/cg_scr_main_mp.cpp:823 (14014ADF0)
void CScr_GetInKillcam(scr_entref_t entref)
{
	CScr_GetEntity(entref);
	CScr_GetLocalClientNum(0);
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, cgArray->inKillCam);
}

// The tag a script asked about last, as CScr_UpdateTagInternal leaves it
extern cached_tag_mat_t store_cachedTagMat;  // name made up
int CScr_UpdateTagInternal(centity_t *ent, unsigned int tagName, cached_tag_mat_t *cachedTag);
void AxisToAngles(const vec3_t *const axis, vec3_t &angles);
// 004A9CC0  cgame_mp/cg_scr_main_mp.cpp:3373 (1401501F0)
void CScr_GetTagOrigin(scr_entref_t entref)
{
	centity_t *cent = CScr_GetEntity(entref);
	if (CScr_UpdateTagInternal(cent, Scr_GetConstLowercaseString(SCRIPTINSTANCE_CLIENT, 0), &store_cachedTagMat))
		Scr_AddVector(SCRIPTINSTANCE_CLIENT, store_cachedTagMat.tagMat[3]);
}
// 004A9D80  cgame_mp/cg_scr_main_mp.cpp:3395 (1401502D0)
void CScr_GetTagAngles(scr_entref_t entref)
{
	centity_t *cent = CScr_GetEntity(entref);
	if (!CScr_UpdateTagInternal(cent, Scr_GetConstLowercaseString(SCRIPTINSTANCE_CLIENT, 0), &store_cachedTagMat))
		return;
	vec3_t angles;
	AxisToAngles(store_cachedTagMat.tagMat, angles);
	Scr_AddVector(SCRIPTINSTANCE_CLIENT, angles);
}

// ---- lights

static centity_t *CScr_GetLight(scr_entref_t entref)  // name made up
{
	centity_t *cent = CScr_GetEntity(entref);
	if (cent->nextState.eType != ET_LIGHT)
		CSCR_ERROR("Function can only be called on a 'light' entity");
	return cent;
}
void Byte4PackRgba(const vec4_t &from, unsigned char *const to);
// 00496C90  cgame/cg_scr_main.cpp:10854 (14013D330)
void CScr_SetLightColor(scr_entref_t entref)
{
	centity_t *cent = CScr_GetLight(entref);
	vec4_t color;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 0, reinterpret_cast<vec3_t &>(color));
	unsigned char *packed = cent->nextState.lerp.u.primaryLight.colorAndExp;
	const unsigned char exponent = packed[3];
	color.v[3] = 0.0f;
	Byte4PackRgba(color, packed);
	packed[3] = exponent;
}
// 00496D80  cgame/cg_scr_main.cpp:10880 (14013D440)
void CScr_GetLightIntensity(scr_entref_t entref)
{
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, CScr_GetLight(entref)->nextState.lerp.u.primaryLight.intensity);
}
// 00496F30  cgame/cg_scr_main.cpp:10926 (14013D6B0)
void CScr_GetLightRadius(scr_entref_t entref)
{
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, CScr_GetLight(entref)->nextState.lerp.u.primaryLight.radius);
}
static const float DEGREES_TWICE = 114.59155f;  // of a radian: the whole field of view from the half's cosine
// 00497180  cgame/cg_scr_main.cpp:10979 (14013D990)
void CScr_GetLightFovInner(scr_entref_t entref)
{
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, acosf(CScr_GetLight(entref)->nextState.lerp.u.primaryLight.cosHalfFovInner) * DEGREES_TWICE);
}
// 00497260  cgame/cg_scr_main.cpp:11002 (14013DAE0)
void CScr_GetLightFovOuter(scr_entref_t entref)
{
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, acosf(CScr_GetLight(entref)->nextState.lerp.u.primaryLight.cosHalfFovOuter) * DEGREES_TWICE);
}
// 00497630  cgame/cg_scr_main.cpp:11078 (14013DF20)
void CScr_GetLightExponent(scr_entref_t entref)
{
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, CScr_GetLight(entref)->nextState.lerp.u.primaryLight.colorAndExp[3]);
}

// ---- numbers, texts and dvars

// 0048CF10  cgame/cg_scr_main.cpp:1768 (14012C490; AngleNormalize360 inlined)
void CScr_AbsAngleClamp180()
{
	const float turns = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 0) * 0.0027777778f;
	const float angle = (turns - RoundToWhole(turns, true)) * 360.0f;
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, angle > 180.0f ? 360.0f - angle : angle);
}
// 0048F2B0  cgame/cg_scr_main.cpp:4690 (1401321D0; name of the command: scalespeed): from one range to another, not past
// either end of the first
void CScr_ScaleSpeed()
{
	const float fromLow = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 0);
	const float fromHigh = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
	const float toLow = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 2);
	const float toHigh = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 3);
	float value = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 4);
	value = value > fromLow ? value : fromLow;
	value = value < fromHigh ? value : fromHigh;
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, (value - fromLow) / (fromHigh - fromLow) * (toHigh - toLow) + toLow);
}
// 0048B120  cgame/cg_scr_main.cpp:223 (140129F00)
void CScr_ToLower()
{
	const char *str = CScr_GetString(0);
	char tempString[1024];
	for (int i = 0; i < static_cast<int>(sizeof(tempString)); ++i)
	{
		const char c = static_cast<char>(tolower(str[i]));
		tempString[i] = c;
		if (!c)
		{
			// Scr_AddString, inlined
			IncInParam(SCRIPTINSTANCE_CLIENT)->type = VAR_STRING;
			gScrVmPub[SCRIPTINSTANCE_CLIENT].top->u.stringValue =
			    SL_GetStringOfSize(tempString, 0, static_cast<unsigned int>(strlen(tempString)) + 1);
			return;
		}
	}
	CSCR_ERROR("string too long");
}
// 0048C050  cgame/cg_scr_main.cpp:815 (14012B0D0)
void CScr_IsArray()
{
	if (Scr_GetType(SCRIPTINSTANCE_CLIENT, 0) == VAR_POINTER)
		Scr_AddBool(SCRIPTINSTANCE_CLIENT, Scr_GetPointerType(SCRIPTINSTANCE_CLIENT, 0) == VAR_ARRAY);
	else
		Scr_AddBool(SCRIPTINSTANCE_CLIENT, false);
}

// ---- the screen on fire

static void SetScreenBurn(ScreenBurn *burn, LocalClientNum_t localClientNum)  // name made up
{
	const float time = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
	if (!(time >= 0.0f))
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, 1, "Time must be positive");
	const cg_t *cgameGlob = cgArray;
	burn->startTime = cgameGlob->time;
	burn->endTime = cgameGlob->time + _mm_cvttss_si32(_mm_set_ss(time * 1000.0f));
	burn->localClientNum = localClientNum;
}
void CG_SetupFlameFX(LocalClientNum_t localClientNum, int enable);
void CG_SetupElectrifiedFX(LocalClientNum_t localClientNum, int enable);
// 004A9870  cgame_mp/cg_scr_main_mp.cpp:3075 (14014F410)
void CScrCmd_SetBurn()
{
	const LocalClientNum_t localClientNum = CScr_GetLocalClientNum(0);
	SetScreenBurn(&s_screenBurn[localClientNum], localClientNum);
	CG_SetupFlameFX(localClientNum, 1);
}
// 004A9920  cgame_mp/cg_scr_main_mp.cpp:3092 (14014F4F0)
void CScrCmd_SetElectrified()
{
	const LocalClientNum_t localClientNum = CScr_GetLocalClientNum(0);
	SetScreenBurn(&s_screenElectrified[localClientNum], localClientNum);
	CG_SetupElectrifiedFX(localClientNum, 1);
}

// ---- weapons and visions

Weapon CG_GetWeaponForName_Internal(const char *name);
const Weapon BG_GetWeaponForAmmoClip(Weapon weapon);
// name made up: what is in the clip of the player's weapon of that name
static int CScr_GetClipAmmo(const playerState_s *ps, Weapon weapon)
{
	const Weapon clipWeapon = BG_GetWeaponForAmmoClip(weapon);
	for (int i = 0; i < 15; ++i)
	{
		if (ps->heldWeapons[i].weapon.weaponData == clipWeapon.weaponData)
			return ps->ammoInClip[i].count;
	}
	return 0;
}
// 00490270  cgame/cg_scr_main.cpp:5454 (140133EA0)
void CScr_GetWeaponAmmoClip()
{
	CScr_GetLocalClientNum(0);
	const Weapon weapon = BG_GetWeaponForFullName(CScr_GetString(1), CG_GetWeaponForName_Internal);
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, CScr_GetClipAmmo(&cgArray->predictedPlayerState, weapon));
}
bool CG_VisionSetStartLerp_To(LocalClientNum_t localClientNum, int mode, int style, const char *nameTo, int duration);
// 0049C510  cgame/cg_scr_main.cpp:14075 (140143A00): copied without a bound over the 64 bytes there are for it
// (B0878)
void CScr_SetInfraredVisionset(scr_entref_t entref)
{
	enum { VISIONSETMODE_INFRARED = 4, VISIONSETLERP_TO_SMOOTH = 6 };  // descriptive
	CScr_GetEntity(entref);
	cg_t *cgameGlob = cgArray;
	strcpy(cgameGlob->visionNameInfrared, CScr_GetString(0));
	CG_VisionSetStartLerp_To(static_cast<LocalClientNum_t>(entref.client), VISIONSETMODE_INFRARED, VISIONSETLERP_TO_SMOOTH,
	                         cgameGlob->visionNameInfrared, 0);
}
#endif
