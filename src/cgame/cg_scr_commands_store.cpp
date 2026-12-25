// cgame/cg_scr_main.cpp, Store build: more of the client scripts' commands, most of them short. Each comment gives the
// server's address and line and the Store MP's address. What follows an error is the original's too (see
// cgame/cg_scr_main_store.cpp).
#define T6_SOURCE "cgame/cg_scr_main.cpp"
#ifdef T6_STORE
#include "cgame/cg_scr_commands_store.h"
#include "EffectsCore/fx_system_store.h"
#include "bgame/bg_pmove_store.h"
#include "demo/demo.h"
#include "qcommon/com_gamemodes_store.h"
#include "ui/ui.h"
#include "ui/ui_shared.h"

#include <string.h>
#include <xmmintrin.h>

extern "C" long long _time64(long long *timer);
extern "C" float sinf(float x);
extern "C" float cosf(float x);
extern "C" float asinf(float x);
extern "C" float acosf(float x);
extern "C" float atanf(float x);
extern "C" float floorf(float x);
extern "C" float ceilf(float x);
extern "C" int store_uiRefresh_primaryClient;
void *DB_FindXAssetHeader(int type, const char *name, bool errorIfMissing, int waitTime);

static const float DEGREES = 57.295776f;     // of a radian
static const float RADIANS = 0.017453292f;   // of a degree

// ---- the game's state ------------------------------------------------------------------------------------------------

// 0048D4A0  cgame/cg_scr_main.cpp:2159 (14012D020)
void CScr_GetMapCenter()
{
	Scr_AddVector(SCRIPTINSTANCE_CLIENT, cls.mapCenter);
}

extern const dvar_t *fx_marks_range;
void Dvar_SetFloatFromSource(const dvar_t *dvar, float value, DvarSetSource source);
// 00493690  cgame/cg_scr_main.cpp:7194 (140137D40)
void CScr_DisableImpactMarks()
{
	Dvar_SetFloatFromSource(fx_marks_range, 0.0f, DVAR_SOURCE_INTERNAL);
}
// 004936B0  cgame/cg_scr_main.cpp:7214 (140137D60)
void CScr_EnableImpactMarks()
{
	Dvar_SetFloatFromSource(fx_marks_range, 1500.0f, DVAR_SOURCE_INTERNAL);
}

extern bool gbFootstepDoFootstepFX;
extern bool gbFootstepDoSound;
// 004955E0  cgame/cg_scr_main.cpp:8766 (14013A6C0)
void CScr_FootstepDoNothing()
{
	gbFootstepDoSound = false;
	gbFootstepDoFootstepFX = false;
}
// 004955F0  cgame/cg_scr_main.cpp:8772 (14013A6D0)
void CScr_FootstepDoEverything()
{
	gbFootstepDoSound = true;
	gbFootstepDoFootstepFX = true;
}
// 00495600  cgame/cg_scr_main.cpp:8778 (14013A6E0)
void CScr_FootstepDoSound()
{
	gbFootstepDoSound = true;
}
// 00495610  cgame/cg_scr_main.cpp:8783 (14013A6F0)
void CScr_FootstepDoFootstepFX()
{
	gbFootstepDoFootstepFX = true;
}

// 004956A0 .. 004956E0  cgame/cg_scr_main.cpp:8821 .. 8880 (14013A7C0 .. 14013A800): the server scripts' own
void Scr_TableLookupFindCoreAsset(scriptInstance_t inst);
void Scr_TableLookupRowNum(scriptInstance_t inst);
void Scr_TableLookupColumnForRow(scriptInstance_t inst);
void Scr_TableLookup(scriptInstance_t inst);
void Scr_TableLookupIString(scriptInstance_t inst);
void CScr_TableLookupFindCoreAsset()
{
	Scr_TableLookupFindCoreAsset(SCRIPTINSTANCE_CLIENT);
}
void CScr_TableLookupRowNum()
{
	Scr_TableLookupRowNum(SCRIPTINSTANCE_CLIENT);
}
void CScr_TableLookupColumnForRow()
{
	Scr_TableLookupColumnForRow(SCRIPTINSTANCE_CLIENT);
}
void CScr_TableLookup()
{
	Scr_TableLookup(SCRIPTINSTANCE_CLIENT);
}
void CScr_TableLookupIString()
{
	Scr_TableLookupIString(SCRIPTINSTANCE_CLIENT);
}

// 00495730  cgame/cg_scr_main.cpp:9446 (14013A830): QR codes are gone from the Store, but for the arguments
void CScr_DeleteQRCode()
{
	Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
}
// 004956F0  cgame/cg_scr_main.cpp:9435 (14013A810)
void CScr_CreateQRCode()
{
	Scr_GetConstString(SCRIPTINSTANCE_CLIENT, 0);
	Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1);
}

// 0048C1A0  cgame/cg_scr_main.cpp:899 (14012B2C0)
void debugBreakCmd()
{
	CSCR_ERROR("Debug Break");
}
// 0048C170  cgame/cg_scr_main.cpp:885 (14012B260)
void assertmsgCmd()
{
	Scr_Error(SCRIPTINSTANCE_CLIENT, va("assert fail: %s", CScr_GetString(0)), true);
}
// 0048C0F0  cgame/cg_scr_main.cpp:851 (14012B1D0)
void assertCmd()
{
	if (Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0))
		return;
	if (Scr_GetNumParam(SCRIPTINSTANCE_CLIENT) >= 2)
		Scr_Error(SCRIPTINSTANCE_CLIENT, va("assert fail: %s", CScr_GetString(1)), true);
	else
		Scr_Error(SCRIPTINSTANCE_CLIENT, "assert fail", true);
}

// 0048AF60  cgame/cg_scr_main.h:339 (140129D60; AllocObject inlined, and RemoveRefToObject folded with Scr_FreeThread)
void Scr_FreeThread(scriptInstance_t inst, unsigned short handle);
void CScr_AddStruct()
{
	unsigned int id;
	ObjectVariableValue *object = AllocVariable(SCRIPTINSTANCE_CLIENT, id);
	object->u.f.prev = 0;
	object->w.typeAndData = VAR_OBJECT;
	Scr_AddObject(SCRIPTINSTANCE_CLIENT, id);
	Scr_FreeThread(SCRIPTINSTANCE_CLIENT, id);
}

// 0048D6E0  cgame/cg_scr_main.cpp:2299 (14012D3D0; folded with the one after it)
void CScr_IsStereoOn()
{
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, false);
}
// 00492A20  cgame/cg_scr_main.cpp:6835 (1401370E0)
void CScr_IsSplitScreen()
{
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, false);
}
// 004929B0  cgame/cg_scr_main.cpp:6793 (140136870)
void CScr_GetMaxLocalClients()
{
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, MAX_LOCAL_CLIENTS);
}
// 004929C0  cgame/cg_scr_main.cpp:6798 (140136F90; CL_LocalClient_GetActiveCount inlined)
void CScr_GetActiveLocalClients()
{
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, LocalClientIsActive(LOCAL_CLIENT_0));
}
// 004929E0  cgame/cg_scr_main.cpp:6803 (140136FF0)
void CScr_LocalClientActive()
{
	const int localClientNum = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, LocalClientIsActive(localClientNum));
}
// 00492A00  cgame/cg_scr_main.cpp:6820 (140137070)
void CScr_IsSplitScreenHost()
{
	const int localClientNum = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, localClientNum != INVALID_LOCAL_CLIENT && localClientNum == store_uiRefresh_primaryClient);
}

// 0048D700  cgame/cg_scr_main.cpp:2304 (14012D430)
extern unsigned char store_matureContent;  // name made up: the global profile's PROFILE_MATURE_CONTENT
void CScr_IsMatureContentEnabled()
{
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, store_matureContent);
}

// 00494E00  cgame/cg_scr_main.cpp:8492 (140139B20)
void CScr_GameModeIsUsingXP()
{
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, Com_GameMode_IsMode(GAMEMODE_PUBLIC_MATCH));
}
// 00494E20  cgame/cg_scr_main.cpp:8506 (140139B80)
void CScr_GameModeIsUsingStats()
{
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, Com_GameMode_IsMode(GAMEMODE_PUBLIC_MATCH) || Com_GameMode_IsMode(GAMEMODE_LEAGUE_MATCH));
}
// 00494CF0  cgame/cg_scr_main.cpp:8394 (140139880)
void CScr_SessionModeIsOnlineGame()
{
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, SessionModeIs(SESSIONMODE_ONLINE));
}
// 00494D10  cgame/cg_scr_main.cpp:8408 (1401398F0)
void CScr_SessionModeIsPrivateOnlineGame()
{
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, SessionModeIs(SESSIONMODE_ONLINE) && SessionModeIs(SESSIONMODE_PRIVATE));
}
// 00494D30  cgame/cg_scr_main.cpp:8422 (140139960)
void CScr_SessionModeIsPrivate()
{
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, SessionModeIs(SESSIONMODE_PRIVATE));
}
// 00494D50  cgame/cg_scr_main.cpp:8436 (1401399D0)
void CScr_SessionModeIsSystemlink()
{
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, SessionModeIs(SESSIONMODE_SYSTEMLINK));
}

// 00495E10  cgame/cg_scr_main.cpp:9887 (14013BC40)
void CScrCmd_GetScreenWidth()
{
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, cls.vidConfig.displayWidth);
}
// 00495E30  cgame/cg_scr_main.cpp:9892 (14013BCA0)
void CScrCmd_GetScreenHeight()
{
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, cls.vidConfig.displayHeight);
}

// 0048D240  cgame/cg_scr_main.cpp:2080 (14012CE40; Com_RealTime inlined): hours, minutes and seconds, of UTC for a first
// argument that isn't 0
struct qtime_s
{
	int tm_sec;
	int tm_min;
	int tm_hour;
	int tm_mday;
	int tm_mon;
	int tm_year;
	int tm_wday;
	int tm_yday;
	int tm_isdst;
};
void Com_RealTimeFromTime(int time, qtime_s *qtime, bool useTimeZone);
void CScr_GetSystemTime()
{
	bool useTimeZone = true;
	if (Scr_GetNumParam(SCRIPTINSTANCE_CLIENT) == 1 && Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0))
		useTimeZone = false;
	qtime_s system_time;
	Com_RealTimeFromTime(static_cast<int>(_time64(nullptr)), &system_time, useTimeZone);
	vec3_t time;
	time.x = static_cast<float>(system_time.tm_hour);
	time.y = static_cast<float>(system_time.tm_min);
	time.z = static_cast<float>(system_time.tm_sec);
	Scr_AddVector(SCRIPTINSTANCE_CLIENT, time);
}
int Sys_Milliseconds();
// 0048F050  cgame/cg_scr_main.cpp:4627 (140131D60)
void CScr_GetRealTime()
{
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, Sys_Milliseconds());
}

// ---- arrays ----------------------------------------------------------------------------------------------------------

void Scr_AddArrayKeys(scriptInstance_t inst, unsigned int parentId);
void Scr_AddFirstArrayKey(scriptInstance_t inst, unsigned int parentId);
void Scr_AddLastArrayKey(scriptInstance_t inst, unsigned int parentId);
void Scr_AddNextArrayKey(scriptInstance_t inst, unsigned int parentId, VariableValue *value);
void Scr_AddPrevArrayKey(scriptInstance_t inst, unsigned int parentId, VariableValue *value);
void ArrayInsertVariable(scriptInstance_t inst, unsigned int arrayId, unsigned int index, VariableValue *new_value);
void ArrayRegenerateKeys(scriptInstance_t inst, unsigned int arrayId);
void ArrayCombine(scriptInstance_t inst, unsigned int a, unsigned int b, bool combine_keys, bool preserve_keys);

// 140132760, name made up: argument `index` as an array, which the server has inlined everywhere
unsigned int CScr_GetArray(unsigned int index)
{
	if (Scr_GetPointerType(SCRIPTINSTANCE_CLIENT, index) != VAR_ARRAY)
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, index, va("Parameter (%s) must be an array", Scr_GetTypeName(SCRIPTINSTANCE_CLIENT, index)));
	return Scr_GetObject(SCRIPTINSTANCE_CLIENT, index);
}
// clientscript/cscr_vm.cpp's Scr_GetValue (inlined)
static VariableValue *Scr_GetValue(scriptInstance_t inst, unsigned int index)
{
	if (index < gScrVmPub[inst].outparamcount)
		return gScrVmPub[inst].top - index;
	Scr_Error(inst, va("parameter %d does not exist", index + 1));
	return nullptr;
}

// 0048F550  cgame/cg_scr_main.cpp:4818 (1401327D0)
void CScr_GetArrayKeys()
{
	if (Scr_GetPointerType(SCRIPTINSTANCE_CLIENT, 0) != VAR_ARRAY)
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, 0, va("Parameter (%s) must be an array", Scr_GetTypeName(SCRIPTINSTANCE_CLIENT, 0)));
	Scr_AddArrayKeys(SCRIPTINSTANCE_CLIENT, Scr_GetObject(SCRIPTINSTANCE_CLIENT, 0));
}
// 0048F5A0  cgame/cg_scr_main.cpp:4838 (140132840)
void CScr_GetFirstArrayKey()
{
	Scr_AddFirstArrayKey(SCRIPTINSTANCE_CLIENT, CScr_GetArray(0));
}
// 0048F5F0  cgame/cg_scr_main.cpp:4857 (140132860)
void CScr_GetNextArrayKey()
{
	const unsigned int parentId = CScr_GetArray(0);
	Scr_AddNextArrayKey(SCRIPTINSTANCE_CLIENT, parentId, Scr_GetValue(SCRIPTINSTANCE_CLIENT, 1));
}
// 0048F650  cgame/cg_scr_main.cpp:4877 (1401328E0)
void CScr_GetLastArrayKey()
{
	Scr_AddLastArrayKey(SCRIPTINSTANCE_CLIENT, CScr_GetArray(0));
}
// 0048F6A0  cgame/cg_scr_main.cpp:4896 (140132900)
void CScr_GetPrevArrayKey()
{
	const unsigned int parentId = CScr_GetArray(0);
	Scr_AddPrevArrayKey(SCRIPTINSTANCE_CLIENT, parentId, Scr_GetValue(SCRIPTINSTANCE_CLIENT, 1));
}
// 00494A00  cgame/cg_scr_main.cpp:8289 (140139520; ArrayRemoveVariable inlined)
void CScr_ArrayRemoveIndex()
{
	const unsigned int arrayId = CScr_GetArray(0);
	const int index = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1);
	int preserve_keys = 0;
	if (Scr_GetNumParam(SCRIPTINSTANCE_CLIENT) == 3)
		preserve_keys = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 2);
	RemoveVariableValue(SCRIPTINSTANCE_CLIENT, arrayId, FindVariable(SCRIPTINSTANCE_CLIENT, arrayId, (index - MAX_ARRAYINDEX) & 0xFFFFFF));
	if (!preserve_keys)
		ArrayRegenerateKeys(SCRIPTINSTANCE_CLIENT, arrayId);
}
// 00494A90  cgame/cg_scr_main.cpp:8312 (1401395B0)
void CScr_ArrayInsert()
{
	const unsigned int arrayId = CScr_GetArray(0);
	VariableValue *new_value = Scr_GetValue(SCRIPTINSTANCE_CLIENT, 1);
	const int index = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 2);
	ArrayInsertVariable(SCRIPTINSTANCE_CLIENT, arrayId, index, new_value);
}
// 00494B00  cgame/cg_scr_main.cpp:8333 (140139640)
void CScr_ArrayCombine()
{
	const unsigned int a = CScr_GetArray(0);
	const unsigned int b = CScr_GetArray(1);
	const int combine_keys = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 2);
	const int preserve_keys = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 3);
	ArrayCombine(SCRIPTINSTANCE_CLIENT, a, b, combine_keys != 0, preserve_keys != 0);
}

// ---- numbers ---------------------------------------------------------------------------------------------------------

// 0048F9B0  cgame/cg_scr_main.cpp:5027 (140132C80)
void CScr_sin()
{
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, sinf(Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 0) * RADIANS));
}
// 0048F9E0  cgame/cg_scr_main.cpp:5043 (140132D00)
void CScr_cos()
{
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, cosf(Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 0) * RADIANS));
}
// name made up: from -1 to 1; what isn't a number becomes -1
static float ClampToUnit(float x)
{
	x = x > -1.0f ? x : -1.0f;
	return x < 1.0f ? x : 1.0f;
}
// 0048FA90  cgame/cg_scr_main.cpp:5080 (140132E40)
void CScr_asin()
{
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, asinf(ClampToUnit(Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 0))) * DEGREES);
}
// 0048FAF0  cgame/cg_scr_main.cpp:5101 (140132ED0)
void CScr_acos()
{
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, acosf(ClampToUnit(Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 0))) * DEGREES);
}
// 0048FB50  cgame/cg_scr_main.cpp:5123 (140132F60)
void CScr_atan()
{
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, atanf(Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 0)) * DEGREES);
}
// 0048FCF0  cgame/cg_scr_main.cpp:5158 (140133260)
void CScr_sqrt()
{
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, __builtin_sqrtf(Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 0)));
}
// 0048C920  cgame/cg_scr_main.cpp:1330 (14012BCD0)
void CScr_Length()
{
	vec3_t v;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 0, v);
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, __builtin_sqrtf(v.x * v.x + v.y * v.y + v.z * v.z));
}
// 0048C990  cgame/cg_scr_main.cpp:1353 (14012BD60)
void CScr_LengthSquared()
{
	vec3_t v;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 0, v);
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, v.x * v.x + v.y * v.y + v.z * v.z);
}
void AnglesToAxis(const vec3_t &angles, vec3_t *const axis);
void AxisToAngles(const vec3_t *const axis, vec3_t &angles);
void MatrixMultiply(const vec3_t *const in1, const vec3_t *const in2, vec3_t *const out);
// 0048CE80  cgame/cg_scr_main.cpp:1704 (14012C400)
void CScr_CombineAngles()
{
	vec3_t anglesA, anglesB;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 0, anglesA);
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 1, anglesB);
	vec3_t axisA[3], axisB[3], combinedaxis[3];
	AnglesToAxis(anglesA, axisA);
	AnglesToAxis(anglesB, axisB);
	MatrixMultiply(axisB, axisA, combinedaxis);
	AxisToAngles(combinedaxis, anglesB);
	Scr_AddVector(SCRIPTINSTANCE_CLIENT, anglesB);
}

// ---- drawing for whoever debugs a script: the arguments are read and nothing is drawn --------------------------------

// 0048C240  cgame/cg_scr_main.cpp:976 (14012B390)
void CScr_Print3D()
{
	vec3_t v;
	switch (Scr_GetNumParam(SCRIPTINSTANCE_CLIENT))
	{
	case 6:
		Scr_GetInt(SCRIPTINSTANCE_CLIENT, 5);
		[[fallthrough]];
	case 5:
		Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 4);
		[[fallthrough]];
	case 4:
		Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 3);
		[[fallthrough]];
	case 3:
		Scr_GetVector(SCRIPTINSTANCE_CLIENT, 2, v);
		[[fallthrough]];
	case 2:
		Scr_GetConstString(SCRIPTINSTANCE_CLIENT, 1);
		Scr_GetVector(SCRIPTINSTANCE_CLIENT, 0, v);
		break;
	default:
		break;
	}
}
// 00492620  cgame/cg_scr_main.cpp:6626 (140136DA0)
void CScr_line()
{
	vec3_t v;
	switch (Scr_GetNumParam(SCRIPTINSTANCE_CLIENT))
	{
	case 6:
		Scr_GetInt(SCRIPTINSTANCE_CLIENT, 5);
		[[fallthrough]];
	case 5:
		Scr_GetInt(SCRIPTINSTANCE_CLIENT, 4);
		[[fallthrough]];
	case 4:
		Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 3);
		[[fallthrough]];
	case 3:
		Scr_GetVector(SCRIPTINSTANCE_CLIENT, 2, v);
		[[fallthrough]];
	case 2:
		Scr_GetVector(SCRIPTINSTANCE_CLIENT, 1, v);
		Scr_GetVector(SCRIPTINSTANCE_CLIENT, 0, v);
		break;
	default:
		break;
	}
}
// 004928F0  cgame/cg_scr_main.cpp:6762 (140136F40)
void CScr_debugstar()
{
	vec3_t v;
	switch (Scr_GetNumParam(SCRIPTINSTANCE_CLIENT))
	{
	case 3:
		Scr_GetVector(SCRIPTINSTANCE_CLIENT, 2, v);
		[[fallthrough]];
	case 2:
		Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1);
		[[fallthrough]];
	case 1:
		Scr_GetVector(SCRIPTINSTANCE_CLIENT, 0, v);
		break;
	default:
		break;
	}
}

// ---- entities --------------------------------------------------------------------------------------------------------

void CScrCmd_PlayRumbleOnEntity_Internal(scr_entref_t entref, int event);
void CScrEnt_MoveAxis(scr_entref_t entref, int iAxis);
void CScriptEnt_RotateAxis(scr_entref_t entref, int iAxis);
enum
{
	EV_PLAY_RUMBLE_ON_ENT = 0x70,
	EV_PLAY_RUMBLELOOP_ON_ENT = 0x72,
};
// 00497A50, 00497A70  cgame/cg_scr_main.cpp:11197, 11216 (14013E4E0, 14013E4F0)
void CScrCmd_PlayRumbleOnEntity(scr_entref_t entref)
{
	CScrCmd_PlayRumbleOnEntity_Internal(entref, EV_PLAY_RUMBLE_ON_ENT);
}
void CScrCmd_PlayRumbleLoopOnEntity(scr_entref_t entref)
{
	CScrCmd_PlayRumbleOnEntity_Internal(entref, EV_PLAY_RUMBLELOOP_ON_ENT);
}
// 00498FD0 .. 00499010  cgame/cg_scr_main.cpp:11664 .. 11704 (14013F720 .. 14013F740)
void CScrEntCmd_MoveX(scr_entref_t entref)
{
	CScrEnt_MoveAxis(entref, 0);
}
void CScrEntCmd_MoveY(scr_entref_t entref)
{
	CScrEnt_MoveAxis(entref, 1);
}
void CScrEntCmd_MoveZ(scr_entref_t entref)
{
	CScrEnt_MoveAxis(entref, 2);
}
// 00499200 .. 00499240  cgame/cg_scr_main.cpp:11778 .. 11817 (14013F9C0 .. 14013F9E0)
void CScrCmd_RotatePitch(scr_entref_t entref)
{
	CScriptEnt_RotateAxis(entref, 0);
}
void CScrCmd_RotateYaw(scr_entref_t entref)
{
	CScriptEnt_RotateAxis(entref, 1);
}
void CScrCmd_RotateRoll(scr_entref_t entref)
{
	CScriptEnt_RotateAxis(entref, 2);
}

// 00499620  cgame/cg_scr_main.cpp:11911 (14013FDD0)
void CScr_StartPoisoning(scr_entref_t)
{
	cgArray->poisoned = 1;
}
// 00499680  cgame/cg_scr_main.cpp:11927 (14013FDF0)
void CScr_StopPoisoning(scr_entref_t)
{
	cgArray->poisoned = 0;
}
// 004996E0  cgame/cg_scr_main.cpp:11943 (14013FE10)
void CScr_IsPoisoned(scr_entref_t)
{
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, cgArray->poisoned);
}

// 004967B0  cgame/cg_scr_main.cpp:10727 (14013CC40)
void CScrCmd_GetEntNum(scr_entref_t entref)
{
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, entref.entnum);
}
// 0049CB40  cgame/cg_scr_main.cpp:14266 (140143FB0): the local player's, whoever it is called on
void CScrCmd_GetEyeApprox(scr_entref_t)
{
	const playerState_s *ps = &cgArray->nextSnap->ps;
	vec3_t eye;
	eye.x = ps->origin.x;
	eye.y = ps->origin.y;
	eye.z = ps->origin.z + ps->viewHeightCurrent;
	Scr_AddVector(SCRIPTINSTANCE_CLIENT, eye);
}

enum { EF_NODRAW = 0x20 };
// 0049C9C0  cgame/cg_scr_main.cpp:14201 (140143E10)
void CScr_Show(scr_entref_t entref)
{
	CScr_GetAnyEntity(entref)->nextState.lerp.eFlags &= ~EF_NODRAW;
}
// 0049C9E0  cgame/cg_scr_main.cpp:14217 (140143E60)
void CScr_Hide(scr_entref_t entref)
{
	CScr_GetAnyEntity(entref)->nextState.lerp.eFlags |= EF_NODRAW;
}
// 00495C50  cgame/cg_scr_main.cpp:9845 (14013B8F0)
void CScr_SetForceNotSimple(scr_entref_t entref)
{
	CScr_GetAnyEntity(entref)->packed_bits[1] |= 0x100;
}
// 004A4380  cgame/cg_scr_main.cpp:10309 (14013BE00): without the server's test that it is one of the client's own
void CScrCmd_SetViewModelRenderFlag(scr_entref_t entref)
{
	enum { EF2_VIEWMODEL_RENDER = 0x40000000 };  // descriptive
	centity_t *cent = CScr_GetAnyEntity(entref);
	if (Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0))
		cent->nextState.lerp.eFlags2 |= EF2_VIEWMODEL_RENDER;
	else
		cent->nextState.lerp.eFlags2 &= ~EF2_VIEWMODEL_RENDER;
}
int Com_SurfaceTypeFromName(const char *name);
// 0049ED90  cgame/cg_scr_main.cpp:15163 (1401464F0)
void CScr_SetMaterialOverride(scr_entref_t entref)
{
	centity_t *cent = CScr_GetAnyEntity(entref);
	const int surfaceType = Com_SurfaceTypeFromName(CScr_GetString(0));
	cent->footstepSurfaceOverride = static_cast<unsigned char>(surfaceType == -1 ? 0 : surfaceType);
}
// 0049EDD0  cgame/cg_scr_main.cpp:15180 (140146580)
void CScr_ClearMaterialOverride(scr_entref_t entref)
{
	CScr_GetAnyEntity(entref)->footstepSurfaceOverride = 0;
}
// 0049EDF0  cgame/cg_scr_main.cpp:15189 (1401465D0)
void CScr_SetStepTriggerSound(scr_entref_t entref)
{
	centity_t *cent = CScr_GetAnyEntity(entref);
	cent->stepSound = SND_FindAliasId(CScr_GetString(0));
}
// 0049EE20  cgame/cg_scr_main.cpp:15199 (140146660)
void CScr_ClearStepTriggerSound(scr_entref_t entref)
{
	CScr_GetAnyEntity(entref)->stepSound = 0;
}
// 0049F1E0  cgame/cg_scr_main.cpp:15293 (140146A50)
void CScr_SetAmbientTrigger(scr_entref_t entref)
{
	CScr_GetAnyEntity(entref)->poseTriggerTime |= 0xC0008;
}
// 0049C610  cgame/cg_scr_main.cpp:14095 (140143AE0): nothing is left of it but the entity's test
void CScr_SetSonarEnabled(scr_entref_t entref)
{
	CScr_GetEntity(entref);
}

void CScr_FreeFakeEntity(LocalClientNum_t localClientNum, int entnum);
// 0048BFE0  cgame/cg_scr_main.cpp:736 (14012AEB0)
void CScr_DeleteFakeEnt()
{
	const LocalClientNum_t localClientNum = CScr_GetLocalClientNum(0);
	CScr_FreeFakeEntity(localClientNum, Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1) + MAX_GENTITIES);
}

// ---- animations ------------------------------------------------------------------------------------------------------

enum
{
	ANIM_COMPLETE = 1,  // the other animations go to nothing meanwhile; the bits' names are descriptive
	ANIM_RESTART = 2,
};
void CScr_SetAnimKnobInternal(scr_entref_t entref, unsigned int flags, bool bFlagAnim);
void CScr_SetAnimKnobAllInternal(scr_entref_t entref, unsigned int flags, bool bFlagAnim);
void CScr_SetAnimInternal(scr_entref_t entref, unsigned int flags, bool bFlagAnim, bool bScripted);

// 0049A2A0 .. 0049A300  cgame/cg_scr_main.cpp:12336 .. 12396 (140140DE0 .. 140140E10)
void CScr_SetAnimKnob(scr_entref_t entref)
{
	CScr_SetAnimKnobInternal(entref, ANIM_COMPLETE, false);
}
void CScr_SetAnimKnobLimited(scr_entref_t entref)
{
	CScr_SetAnimKnobInternal(entref, 0, false);
}
void CScr_SetAnimKnobRestart(scr_entref_t entref)
{
	CScr_SetAnimKnobInternal(entref, ANIM_COMPLETE | ANIM_RESTART, false);
}
void CScr_SetAnimKnobLimitedRestart(scr_entref_t entref)
{
	CScr_SetAnimKnobInternal(entref, ANIM_RESTART, false);
}
// 0049A6F0 .. 0049A750  cgame/cg_scr_main.cpp:12523 .. 12586 (1401414B0 .. 1401414E0)
void CScr_SetAnimKnobAll(scr_entref_t entref)
{
	CScr_SetAnimKnobAllInternal(entref, ANIM_COMPLETE, false);
}
void CScr_SetAnimKnobAllLimited(scr_entref_t entref)
{
	CScr_SetAnimKnobAllInternal(entref, 0, false);
}
void CScr_SetAnimKnobAllRestart(scr_entref_t entref)
{
	CScr_SetAnimKnobAllInternal(entref, ANIM_COMPLETE | ANIM_RESTART, false);
}
void CScr_SetAnimKnobAllLimitedRestart(scr_entref_t entref)
{
	CScr_SetAnimKnobAllInternal(entref, ANIM_RESTART, false);
}
// 0049AAF0 .. 0049AC10  cgame/cg_scr_main.cpp:12716 .. 12905 (140141990 .. 140141A20)
void CScr_SetAnim(scr_entref_t entref)
{
	CScr_SetAnimInternal(entref, ANIM_COMPLETE, false, false);
}
void CScr_SetAnimLimited(scr_entref_t entref)
{
	CScr_SetAnimInternal(entref, 0, false, false);
}
void CScr_SetAnimRestart(scr_entref_t entref)
{
	CScr_SetAnimInternal(entref, ANIM_COMPLETE | ANIM_RESTART, false, false);
}
void CScr_SetAnimLimitedRestart(scr_entref_t entref)
{
	CScr_SetAnimInternal(entref, ANIM_RESTART, false, false);
}
void CScr_SetFlaggedAnim(scr_entref_t entref)
{
	CScr_SetAnimInternal(entref, ANIM_COMPLETE, true, false);
}
void CScr_SetFlaggedAnimLimited(scr_entref_t entref)
{
	CScr_SetAnimInternal(entref, 0, true, false);
}
void CScr_SetFlaggedAnimRestart(scr_entref_t entref)
{
	CScr_SetAnimInternal(entref, ANIM_COMPLETE | ANIM_RESTART, true, false);
}
void CScr_SetFlaggedAnimLimitedRestart(scr_entref_t entref)
{
	CScr_SetAnimInternal(entref, ANIM_RESTART, true, false);
}
void CScr_AnimScripted(scr_entref_t entref)
{
	CScr_SetAnimInternal(entref, ANIM_COMPLETE, false, true);
}
void CScr_AnimFlaggedScripted(scr_entref_t entref)
{
	CScr_SetAnimInternal(entref, ANIM_COMPLETE, true, true);
}
// 0049AC30 .. 0049ACD0  cgame/cg_scr_main.cpp:12926 .. 13033 (140141A40 .. 140141A90)
void CScr_SetFlaggedAnimKnob(scr_entref_t entref)
{
	CScr_SetAnimKnobInternal(entref, ANIM_COMPLETE, true);
}
void CScr_SetFlaggedAnimKnobLimited(scr_entref_t entref)
{
	CScr_SetAnimKnobInternal(entref, 0, true);
}
void CScr_SetFlaggedAnimKnobRestart(scr_entref_t entref)
{
	CScr_SetAnimKnobInternal(entref, ANIM_COMPLETE | ANIM_RESTART, true);
}
void CScr_SetFlaggedAnimKnobLimitedRestart(scr_entref_t entref)
{
	CScr_SetAnimKnobInternal(entref, ANIM_RESTART, true);
}
void CScr_SetFlaggedAnimKnobAll(scr_entref_t entref)
{
	CScr_SetAnimKnobAllInternal(entref, ANIM_COMPLETE, true);
}
void CScr_SetFlaggedAnimKnobAllRestart(scr_entref_t entref)
{
	CScr_SetAnimKnobAllInternal(entref, ANIM_COMPLETE | ANIM_RESTART, true);
}

// ---- sounds ----------------------------------------------------------------------------------------------------------

unsigned int SND_AliasCount();
void SND_SetDuck(SndDuckCategoryType category, const char *name, float length, float amount);
void SND_SetContext(const char *type, const char *value);
void SND_SetGlobalFutz(const char *futzName, SndCallLocation callLocation);

// 0048EDB0  cgame/cg_scr_main.cpp:4539 (1401317B0)
void CScr_GetAliasCount()
{
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, SND_AliasCount());
}
// 0048E020  cgame/cg_scr_main.cpp:2688 (14012E5E0)
void CScr_SetSoundContext()
{
	const char *value = CScr_GetString(1);
	const char *type = CScr_GetString(0);
	SND_SetContext(type, value);
}
// 0048EC00  cgame/cg_scr_main.cpp:4479 (1401313C0; SND_SetMusicState inlined)
void CScr_SoundSetMusicState()
{
	const char *name = CScr_GetString(0);
	if (!g_snd_init)
		return;
	const unsigned int id = SND_FindAliasId(name);
	if (SndCommand *cmd = SND_GetNewCommand())
	{
		cmd->type = SND_COMMAND_SET_MUSIC_STATE;
		cmd->context.id = id;
		SND_CommandPush(cmd);
	}
}
// 0048EE90  cgame/cg_scr_main.cpp:4559 (1401319B0; SND_SetScriptTimescale inlined)
void CScr_SoundTimescale()
{
	const float timescale = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 0);
	if (!g_snd_init)
		return;
	if (SndCommand *cmd = SND_GetNewCommand())
	{
		cmd->context.timescale = timescale;
		cmd->type = SND_COMMAND_SCRIPT_TIMESCALE;
		SND_CommandPush(cmd);
	}
}
// 0048F290  cgame/cg_scr_main.cpp:4685 (140132180; SND_StopPlayback inlined)
void CScr_StopSound()
{
	const unsigned int id = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	if (!g_snd_init)
		return;
	if (SndCommand *cmd = SND_GetNewCommand())
	{
		cmd->type = SND_COMMAND_STOP_PLAYBACK;
		cmd->context.id = id;
		SND_CommandPush(cmd);
	}
}
// 0048F0D0  cgame/cg_scr_main.cpp:4652 (140131F10)
void CScr_SetGroupSnapshot()
{
	SND_SetDuck(SND_DUCK_CATEGORY_SCRIPT, CScr_GetString(0), 0.0f, 1.0f);
}
// 0048F110  cgame/cg_scr_main.cpp:4657 (140131F50)
void CScr_SetAmbientSnapshot()
{
	SND_SetDuck(SND_DUCK_CATEGORY_AMBIENT, CScr_GetString(0), 0.0f, 1.0f);
}
// name made up: the snapshot's weight, from 0 to 1; what isn't a number becomes 0
static float CScr_GetSnapshotAmount()
{
	const float amount = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
	if (amount >= 1.0f)
		return 1.0f;
	return amount > -0.0f ? amount : 0.0f;
}
// 0048F190  cgame/cg_scr_main.cpp:4673 (1401320A0)
void CScr_SetHealthSnapshot()
{
	const float amount = CScr_GetSnapshotAmount();
	SND_SetDuck(SND_DUCK_CATEGORY_HEALTH, CScr_GetString(0), 0.0f, amount);
}
// 0048F210  cgame/cg_scr_main.cpp:4679 (140132110)
void CScr_SetLevelFadeSnapshot()
{
	const float amount = CScr_GetSnapshotAmount();
	SND_SetDuck(SND_DUCK_CATEGORY_LEVELFADE, CScr_GetString(0), 0.0f, amount);
}
// 0048F170  cgame/cg_scr_main.cpp:4667 (140132060)
void CScr_SetGlobalFutz()
{
	SND_SetGlobalFutz(CScr_GetString(0), SND_CALL_LOCATION_SCRIPT);
}
// sound/snd.cpp's search of the playbacks (inlined)
static const SndPlayback *SND_FindPlayback(int id)  // name made up
{
	for (const SndPlayback &playback : g_snd_playbacks)
	{
		if (playback.id == id)
			return &playback;
	}
	return nullptr;
}
// 0048F070  cgame/cg_scr_main.cpp:4638 (140131DF0)
void CScr_GetPlaybackTime()
{
	const SndPlayback *playback = SND_FindPlayback(Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0));
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, playback ? playback->playedMs : 0);
}
// 0048F090  cgame/cg_scr_main.cpp:4644 (140131E80)
void CScr_GetKnownLength()
{
	const SndPlayback *playback = SND_FindPlayback(Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0));
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, playback ? playback->lengthMs : 0);
}

// ---- the view --------------------------------------------------------------------------------------------------------

// 0048F700  cgame/cg_scr_main.cpp:4914 (140132980)
void CScr_GetLocalClientPos()
{
	CScr_GetLocalClientNum(0);
	Scr_AddVector(SCRIPTINSTANCE_CLIENT, cgArray->predictedPlayerState.origin);
}
// 0048FFD0  cgame/cg_scr_main.cpp:5268 (140133830)
void CScr_GetLocalClientAngles()
{
	CScr_GetLocalClientNum(0);
	Scr_AddVector(SCRIPTINSTANCE_CLIENT, cgArray->predictedPlayerState.viewangles);
}
// 00495C70  cgame/cg_scr_main.cpp:9851 (14013B950)
void CScrCmd_GetCamPosByLocalClientNum()
{
	CScr_GetLocalClientNum(0);
	Scr_AddVector(SCRIPTINSTANCE_CLIENT, cgArray->refdef.vieworg);
}
// 00495D00  cgame/cg_scr_main.cpp:9859 (14013B9B0)
void CScrCmd_GetCamAnglesByLocalClientNum()
{
	CScr_GetLocalClientNum(0);
	Scr_AddVector(SCRIPTINSTANCE_CLIENT, cgArray->refdefViewAngles);
}
void CG_SetThirdPerson(LocalClientNum_t localClientNum, bool thirdPerson);
// 0048F910  cgame/cg_scr_main.cpp:5004 (140132C00): one argument for both the client and the setting (B0423)
void CScr_SetThirdPerson()
{
	if (!Scr_GetNumParam(SCRIPTINSTANCE_CLIENT))
		return;
	const int thirdPerson = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	const LocalClientNum_t localClientNum = CScr_GetLocalClientNum(0);
	CG_SetThirdPerson(localClientNum, thirdPerson != 0);
}
// 00496600  cgame/cg_scr_main.cpp:10674 (14013CB00)
void CScrCmd_GetStance(scr_entref_t)
{
	CScr_GetLocalClientNum(0);
	const int pm_flags = cgArray->predictedPlayerState.pm_flags;
	if (pm_flags & 1)
		Scr_AddConstString(SCRIPTINSTANCE_CLIENT, scr_const.prone);
	else if (pm_flags & 2)
		Scr_AddConstString(SCRIPTINSTANCE_CLIENT, scr_const.crouch);
	else
		Scr_AddConstString(SCRIPTINSTANCE_CLIENT, scr_const.stand);
}
// 00493B40  cgame/cg_scr_main.cpp:7466 (140138510; CScr_AddEntity inlined)
void CScr_GetLocalPlayers()
{
	Scr_MakeArray(SCRIPTINSTANCE_CLIENT);
	if (!LocalClientIsActive(LOCAL_CLIENT_0) || !cgArray->nextSnap || !(cgArray->predictedPlayerEntity.packed_bits[0] & NEXT_VALID))
		return;
	Scr_AddObject(SCRIPTINSTANCE_CLIENT, Scr_GetEntityId(SCRIPTINSTANCE_CLIENT, cgArray->predictedPlayerEntity.nextState.number, 0, LOCAL_CLIENT_0));
	Scr_AddArray(SCRIPTINSTANCE_CLIENT);
}
// 00495170  cgame/cg_scr_main.cpp:8621 (14013A090)
void CScr_GetVisionSetNaked()
{
	Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	Scr_AddString(SCRIPTINSTANCE_CLIENT, cgArray->visionNameNaked);
}
void R_UI3D_SetupTextureWindow(int windowIndex, float normX, float normY, float normWidth, float normHeight);
// 00494700  cgame/cg_scr_main.cpp:8154 (1401390D0)
void CScr_SetUI3DTextureWindow()
{
	const int windowIndex = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	const float normX = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
	const float normY = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 2);
	const float normWidth = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 3);
	const float normHeight = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 4);
	R_UI3D_SetupTextureWindow(windowIndex, normX, normY, normWidth, normHeight);
}

// demo/demo_camera.cpp's modes of the free camera, demoFreeCameraMode (inlined)
enum
{
	DEMO_FREECAM_MODE_FREEROAM = 0,
	DEMO_FREECAM_MODE_EDIT = 1,
	DEMO_FREECAM_MODE_DOLLY = 2,
};
static bool DemoCameraIsFree()  // name made up: Demo_IsAnyFreeMoveCamera
{
	return demo.state == DEMO_STATE_PLAYING && (demo.playbackInited ? demo.playback->cameraMode : DEMO_CAMERA_MODE_NONE) == DEMO_CAMERA_MODE_FREECAM;
}
static bool DemoCameraIs(int mode)  // name made up
{
	return DemoCameraIsFree() && (demo.playbackInited ? demo.playback->dollyCameraMode : DEMO_FREECAM_MODE_FREEROAM) == mode;
}
// 00495D90 .. 00495DF0  cgame/cg_scr_main.cpp:9867 .. 9882 (14013BA10, 14013BA90, 14013BB20, 14013BBB0)
void CScrCmd_DemoIsAnyFreeMoveCamera()
{
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, DemoCameraIsFree());
}
void CScrCmd_DemoIsMovieCamera()
{
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, DemoCameraIs(DEMO_FREECAM_MODE_FREEROAM));
}
void CScrCmd_DemoIsEditCamera()
{
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, DemoCameraIs(DEMO_FREECAM_MODE_EDIT));
}
void CScrCmd_DemoIsDollyCamera()
{
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, DemoCameraIs(DEMO_FREECAM_MODE_DOLLY));
}

// ---- the rest --------------------------------------------------------------------------------------------------------

// name made up: the script of the type of AI the first argument names, null for none
static AITypeScript *CScr_GetAIType(int aiType)
{
	const unsigned char index = static_cast<unsigned char>(aiType);
	return index ? cg_level.aiTypes[index] : nullptr;
}
// 00495510  cgame/cg_scr_main.cpp:8728 (14013A590)
void CScr_ScriptCallbackOnFootstepEvent()
{
	if (AITypeScript *aiType = CScr_GetAIType(Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0)))
		aiType->bAITypeGeneratesFootstepCallback = true;
}
enum
{
	ASSET_TYPE_FOOTSTEP_TABLE = 0x39,
	ASSET_TYPE_FOOTSTEPFX_TABLE = 0x3A,
};
// 00495540  cgame/cg_scr_main.cpp:8739 (14013A5C0)
void CScr_UseFootstepTable()
{
	const int index = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	const char *name = CScr_GetString(1);
	if (AITypeScript *aiType = CScr_GetAIType(index))
		aiType->footstepTable = DB_FindXAssetHeader(ASSET_TYPE_FOOTSTEP_TABLE, name, true, -1);
}
// 00495590  cgame/cg_scr_main.cpp:8751 (14013A640)
void CScr_UseFootstepFXTable()
{
	const int index = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	const char *name = CScr_GetString(1);
	if (AITypeScript *aiType = CScr_GetAIType(index))
		aiType->footstepFXTable = DB_FindXAssetHeader(ASSET_TYPE_FOOTSTEPFX_TABLE, name, true, -1);
}

bool store_LUI_Require(const char *name);  // name made up: the interface's Lua runs require(name)
// 14013AC00: the server's is empty (CScr_LuiLoad)
void CScr_LuiLoad()
{
	store_LUI_Require(CScr_GetString(0));
}

void Tracer_Spawn(LocalClientNum_t localClientNum, const vec3_t &pstart, const vec3_t &pend, const centity_t *instigator, Weapon weapon);
// 0048D0A0  cgame/cg_scr_main.cpp:1931 (14012CB20)
void CScr_BulletTracer()
{
	vec3_t start, end;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 0, start);
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 1, end);
	Weapon weapon;
	weapon.weaponData = 0;
	Tracer_Spawn(static_cast<LocalClientNum_t>(store_uiRefresh_primaryClient), start, end, nullptr, weapon);
}
void Rope_ExplosionEvent(const vec3_t &org, float innerRadius, float outerRadius, int innerDamage, int outerDamage);
// 00495BC0  cgame/cg_scr_main.cpp:9785 (14013B860)
void CScr_RopePulse()
{
	vec3_t org;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 0, org);
	const float innerRadius = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
	const float outerRadius = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 2);
	const int innerDamage = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 3);
	const int outerDamage = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 4);
	Rope_ExplosionEvent(org, innerRadius, outerRadius, innerDamage, outerDamage);
}

// 004923B0  cgame/cg_scr_main.cpp:6486 (1401368D0; Com_SurfaceTypeToName inlined)
void CScr_GetSurfaceStrings()
{
	Scr_MakeArray(SCRIPTINSTANCE_CLIENT);
	for (int i = 0; i < SURFACE_TYPE_COUNT; ++i)
	{
		Scr_AddString(SCRIPTINSTANCE_CLIENT, i >= 1 && i < SURFACE_TYPE_COUNT ? store_surfaceNames[i - 1].name : "default");
		Scr_AddArray(SCRIPTINSTANCE_CLIENT);
	}
}

extern const unsigned short *const cg_hardcodedLightBehaviorNames[12];
// 0048E440  cgame/cg_scr_main.cpp:3784 (1401303D0)
void CScr_IsMixerLightBehaviorHardCoded()
{
	const unsigned int name = Scr_GetConstString(SCRIPTINSTANCE_CLIENT, 0);
	bool isHardCoded = false;
	for (const unsigned short *behavior : cg_hardcodedLightBehaviorNames)
	{
		if (name == *behavior)
			isHardCoded = true;
	}
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, isHardCoded);
}
// 0048E490  cgame/cg_scr_main.cpp:3801 (140130460)
void CScr_IsMixerBehaviorHardCoded()
{
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, Scr_GetConstString(SCRIPTINSTANCE_CLIENT, 0) == scr_const.mixerbehavior_robot);
}

// name made up: Trajectory_SetTrajectoryTypeStationary and the rest of it cleared
static void SetStationary(trajectory_t *tr, const vec3_t &value)
{
	tr->trBase = value;
	tr->trType = 0;  // TR_STATIONARY
	tr->trTime = 0;
	tr->trDuration = 0;
	tr->trDelta.x = 0.0f;
	tr->trDelta.y = 0.0f;
	tr->trDelta.z = 0.0f;
}
// 0048B460  cgame/cg_scr_main.cpp:324 (14012A360)
void CScr_SetOrigin(centity_t *cent, const cent_field_s *)
{
	vec3_t origin;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 0, origin);
	SetStationary(&cent->nextState.lerp.pos, origin);
	cent->poseOrigin = origin;
}
// 0048B4F0  cgame/cg_scr_main.cpp:337 (14012A3E0)
void CScr_SetAngles(centity_t *cent, const cent_field_s *)
{
	vec3_t angles;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 0, angles);
	SetStationary(&cent->nextState.lerp.apos, angles);
	cent->poseAngles = angles;
}

// ---- more of the above ------------------------------------------------------------------------------------------------

float CM_GetWaterHeight(const vec3_t &position, float maxStep, float maxDrop);
void AddLeanToPosition(vec3_t &position, float fViewYaw, float fLeanFrac, float fViewRoll, float fLeanDist);
void CG_StartShakeCamera(LocalClientNum_t localClientNum, float p, int duration, const vec3_t &src, float radius);
void ArrayRemoveVariable(scriptInstance_t inst, unsigned int arrayId, VariableValue *value, bool preserve_keys);
const char *Dvar_ValueToString(const dvar_t *dvar, DvarValue value);
dvar_t *Dvar_FindMalleableVar(const char *dvarName);
extern unsigned int com_math_holdrand __asm__("t6s@universal/com_math.cpp@@holdrand");
SndEntHandle CG_SndEntHandle(LocalClientNum_t localClientNum, int entityNum);
void Dvar_SetIntFromSource(const dvar_t *dvar, int value, DvarSetSource source);
const dvar_t *_Dvar_RegisterInt(const char *dvarName, int value, int min, int max, unsigned int flags, const char *description);
const dvar_t *_Dvar_RegisterFloat(const char *dvarName, float value, float min, float max, unsigned int flags, const char *description);
menuDef_t *Menus_FindByName(const UiContext *dc, const char *name);
extern UiContext cgDC[1];

// name made up: a command's answer of a few letters, Scr_AddString as the Store inlines it for one it knows
static void CScr_AddKnownString(const char *text, unsigned int length)
{
	VariableValue *value = IncInParam(SCRIPTINSTANCE_CLIENT);
	value->type = VAR_STRING;
	gScrVmPub[SCRIPTINSTANCE_CLIENT].top->u.stringValue = SL_GetStringOfSize(text, 0, length + 1);
}

// 0048C350  cgame/cg_scr_main.cpp:1033 (14012B410; irand inlined)
void CScr_RandomInt()
{
	const int max = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	if (max < 1)
	{
		CSCR_ERROR("RandomInt parm must be positive integer.\n");
		return;
	}
	com_math_holdrand = com_math_holdrand * 214013 + 2531011;
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, static_cast<int>(static_cast<long long>(com_math_holdrand >> 17) * max >> 15));
}
// 0048C3A0  cgame/cg_scr_main.cpp:1062 (14012B4D0; flrand inlined)
void CScr_RandomFloat()
{
	const float max = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 0);
	com_math_holdrand = com_math_holdrand * 214013 + 2531011;
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, static_cast<float>(static_cast<int>(com_math_holdrand >> 17)) * max * (1.0f / 32768.0f));
}
// 0048C790  cgame/cg_scr_main.cpp:1254 (14012BA60)
static float DistanceSquared(const vec3_t &a, const vec3_t &b)  // name made up: Vec3DistanceSq
{
	const float x = b.x - a.x, y = b.y - a.y, z = b.z - a.z;
	return y * y + x * x + z * z;
}
void CScr_Distance()
{
	vec3_t a, b;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 0, a);
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 1, b);
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, __builtin_sqrtf(DistanceSquared(a, b)));
}
// 0048C830  cgame/cg_scr_main.cpp:1279 (14012BB40)
void CScr_Distance2D()
{
	vec3_t a, b;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 0, a);
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 1, b);
	const float x = b.x - a.x, y = b.y - a.y;
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, __builtin_sqrtf(y * y + x * x));
}
// 0048C8A0  cgame/cg_scr_main.cpp:1305 (14012BC00)
void CScr_DistanceSquared()
{
	vec3_t a, b;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 0, a);
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 1, b);
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, DistanceSquared(a, b));
}
// 0048CAC0  cgame/cg_scr_main.cpp:1413 (14012BF40)
void CScr_VectorDot()
{
	vec3_t a, b;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 0, a);
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 1, b);
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, b.x * a.x + b.y * a.y + b.z * a.z);
}
// 0048CB30  cgame/cg_scr_main.cpp:1434 (14012BFE0)
void CScr_VectorCross()
{
	vec3_t a, b, cross;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 0, a);
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 1, b);
	cross.x = b.z * a.y - b.y * a.z;
	cross.y = b.x * a.z - a.x * b.z;
	cross.z = a.x * b.y - b.x * a.y;
	Scr_AddVector(SCRIPTINSTANCE_CLIENT, cross);
}
// 0048CB90  cgame/cg_scr_main.cpp:1462 (14012C080): a vector of no length stays one
void CScr_VectorNormalize()
{
	vec3_t v;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 0, v);
	const float length = __builtin_sqrtf(v.y * v.y + v.x * v.x + v.z * v.z);
	const float scale = 1.0f / (length > 0.0f ? length : 1.0f);
	v.x *= scale;
	v.y *= scale;
	v.z *= scale;
	Scr_AddVector(SCRIPTINSTANCE_CLIENT, v);
}
static vec3_t LerpVector(const vec3_t &from, const vec3_t &to, float frac)  // name made up: Vec3Lerp
{
	vec3_t v;
	v.x = (to.x - from.x) * frac + from.x;
	v.y = (to.y - from.y) * frac + from.y;
	v.z = (to.z - from.z) * frac + from.z;
	return v;
}
// name made up: from 0 to 1; what isn't a number becomes 0
static float ClampFraction(float frac)
{
	if (frac >= 1.0f)
		return 1.0f;
	return frac > -0.0f ? frac : 0.0f;
}
// 0048CC40  cgame/cg_scr_main.cpp:1516 (14012C120)
void CScr_VectorLerp()
{
	vec3_t from, to;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 0, from);
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 1, to);
	const float frac = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 2);
	Scr_AddVector(SCRIPTINSTANCE_CLIENT, LerpVector(from, to, frac));
}
// 0048CD60  cgame/cg_scr_main.cpp:1566 (14012C290): the same, not past either end
void CScr_LerpVector()
{
	vec3_t from, to;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 0, from);
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 1, to);
	const float frac = ClampFraction(Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 2));
	Scr_AddVector(SCRIPTINSTANCE_CLIENT, LerpVector(from, to, frac));
}
// 0048CCD0  cgame/cg_scr_main.cpp:1553 (14012C1C0)
void CScr_LerpFloat()
{
	const float from = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 0);
	const float to = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
	const float frac = ClampFraction(Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 2));
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, (to - from) * frac + from);
}
// 0048CE40  cgame/cg_scr_main.cpp:1598 (14012C350; GetMinBitCountForNum inlined)
void CScr_GetMinBitCountForNum()
{
	const int num = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	if (num < 1)
	{
		CSCR_ERROR("GScr_GetMinBitCountForNum: parm must be positive integer.\n");
		return;
	}
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, 32 - __builtin_clz(num));
}
// 0048FB80  cgame/cg_scr_main.cpp:5134 (140132FE0)
void CScr_min()
{
	const float b = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
	const float a = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 0);
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, b - a >= 0.0f ? a : b);
}
// 0048FBE0  cgame/cg_scr_main.cpp:5140 (140133080)
void CScr_max()
{
	const float b = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
	const float a = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 0);
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, a - b >= 0.0f ? a : b);
}
// 0048FC40  cgame/cg_scr_main.cpp:5146 (140133120)
void CScr_floor()
{
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, RoundToWhole(Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 0), true));
}
// 0048FCC0  cgame/cg_scr_main.cpp:5152 (1401331C0)
void CScr_ceil()
{
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, RoundToWhole(Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 0), false));
}

// 0048C030  cgame/cg_scr_main.cpp:793 (14012B020)
void CScr_IsString()
{
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, Scr_GetType(SCRIPTINSTANCE_CLIENT, 0) == VAR_STRING);
}
// 004906A0  cgame/cg_scr_main.cpp:5580 (140134260)
void CScr_IsSubStr()
{
	const char *sub = CScr_GetString(1);
	const char *str = CScr_GetString(0);
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, strstr(str, sub) != nullptr);
}
// 00494970  cgame/cg_scr_main.cpp:8266 (140139470)
void CScr_ArrayRemoveValue()
{
	const unsigned int arrayId = CScr_GetArray(0);
	VariableValue *value = Scr_GetValue(SCRIPTINSTANCE_CLIENT, 1);
	int preserve_keys = 0;
	if (Scr_GetNumParam(SCRIPTINSTANCE_CLIENT) == 3)
		preserve_keys = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 2);
	ArrayRemoveVariable(SCRIPTINSTANCE_CLIENT, arrayId, value, preserve_keys != 0);
}
// 00494BC0  cgame/cg_scr_main.cpp:8352 (1401396B0; Scr_AllocArray and Scr_AddValue inlined)
void CScr_ArrayCopy()
{
	const unsigned int arrayId = CScr_GetArray(0);
	unsigned int newId;
	ObjectVariableValue *object = AllocVariable(SCRIPTINSTANCE_CLIENT, newId);
	object->u.f.prev = 0;
	object->u.f.next = 0;
	object->w.typeAndData = VAR_ARRAY;
	CopyArray(SCRIPTINSTANCE_CLIENT, arrayId, newId);
	VariableValue *value = IncInParam(SCRIPTINSTANCE_CLIENT);
	AddRefToValue(SCRIPTINSTANCE_CLIENT, VAR_POINTER, newId);
	value->type = VAR_POINTER;
	value->u.pointerValue = newId;
	RemoveRefToValue(SCRIPTINSTANCE_CLIENT, VAR_POINTER, newId);
}

// 0048D3E0  cgame/cg_scr_main.cpp:2134 (14012CF80)
void CScr_ClientHasSnapShot()
{
	CScr_GetLocalClientNum(0);
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, cgArray->nextSnap != nullptr);
}
// 0048D2E0  cgame/cg_scr_main.cpp:2116 (14012CEC0)
void CScr_GetServerTime()
{
	CScr_GetLocalClientNum(0);
	const cg_t *cgameGlob = cgArray;
	const int deltaTime = cgameGlob->nextSnap ? cgameGlob->nextSnap->ps.deltaTime : 0;
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, cgameGlob->time - deltaTime);
}
// 0048D1F0  cgame/cg_scr_main.cpp:2011 (14012CD90; Menus_ShowByName and Menus_HideByName inlined)
void CScr_ShowUI()
{
	enum { WINDOW_VISIBLE = 4, WINDOW_HAS_FOCUS = 2 };
	const int localClientNum = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	const char *name = CScr_GetString(1);
	const UiContext *dc = &cgDC[localClientNum];
	const int show = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 2);
	menuDef_t *menu = Menus_FindByName(dc, name);
	if (!menu)
		return;
	if (show)
		menu->window.dynamicFlags[dc->contextIndex] |= WINDOW_VISIBLE;
	else
		menu->window.dynamicFlags[dc->contextIndex] &= ~(WINDOW_VISIBLE | WINDOW_HAS_FOCUS);
}

// ---- debug dvars

static const char *CScr_GetDebugDvarString()  // name made up: the first argument's value, null for none
{
	const char *name = CScr_GetString(0);
	if (!name || !*name)
		return nullptr;
	const dvar_t *dvar = Dvar_FindMalleableVar(name);
	return dvar ? Dvar_ValueToString(dvar, dvar->current) : nullptr;
}
// 0048D720  cgame/cg_scr_main.cpp:2320 (14012D490)
void CScr_GetDebugDvar()
{
	if (const char *value = CScr_GetDebugDvarString())
		Scr_AddString(SCRIPTINSTANCE_CLIENT, value);
	else
		CScr_AddKnownString("", 0);
}
extern "C" int atoi(const char *str);
extern "C" double atof(const char *str);
// 0048D760  cgame/cg_scr_main.cpp:2343 (14012D550)
void CScr_GetDebugDvarInt()
{
	const char *value = CScr_GetDebugDvarString();
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, atoi(value ? value : ""));
}
// 0048D790  cgame/cg_scr_main.cpp:2359 (14012D610)
void CScr_GetDebugDvarFloat()
{
	const char *value = CScr_GetDebugDvarString();
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, static_cast<float>(atof(value ? value : "")));
}
enum { INT_LOWEST = static_cast<int>(0x80000000), INT_HIGHEST = 0x7FFFFFFF };  // names made up
// 0048D8B0  cgame/cg_scr_main.cpp:2420 (14012D8A0; Dvar_SetIntByName inlined)
void CScr_SetDvarInt()
{
	const char *name = CScr_GetString(0);
	const int value = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1);
	const dvar_t *dvar = name && *name ? Dvar_FindMalleableVar(name) : nullptr;
	if (dvar)
		Dvar_SetIntFromSource(dvar, value, DVAR_SOURCE_INTERNAL);
	else
		_Dvar_RegisterInt(name, value, INT_LOWEST, INT_HIGHEST, DVAR_EXTERNAL, "");
}
// 0048D820  cgame/cg_scr_main.cpp:2397 (14012D7D0; Dvar_SetFloatByName inlined): for a new dvar the least value is
// FLT_MIN, the smallest positive one, where the most negative was meant (B0422)
void CScr_SetDvarFloat()
{
	const char *name = CScr_GetString(0);
	const float value = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
	const dvar_t *dvar = name && *name ? Dvar_FindMalleableVar(name) : nullptr;
	if (dvar)
		Dvar_SetFloatFromSource(dvar, value, DVAR_SOURCE_INTERNAL);
	else
		_Dvar_RegisterFloat(name, value, 1.17549435e-38f, 3.40282347e+38f, DVAR_EXTERNAL, "");
}

// ---- entities and the local player

// 0049B4E0  cgame/cg_scr_main.cpp:13282 (140142410): always 1
void CScr_GetEntityAnimRate(scr_entref_t entref)
{
	CScr_GetEntity(entref);
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, 1.0f);
}
// 0049B3F0  cgame/cg_scr_main.cpp:13251 (140142340): only the argument's test is left
void CScr_SetEntityAnimRate(scr_entref_t entref)
{
	CScr_GetEntity(entref);
	const float rate = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 0);
	if (!(rate >= 0.0f))
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, 0, "must be > 0");
	else if (!(rate <= 1.0f))
		Scr_ParamError(SCRIPTINSTANCE_CLIENT, 0, "must be < 1");
}
// 0049B630  cgame/cg_scr_main.cpp:13341 (1401425E0)
void CScrCmd_IsLocalPlayer(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, CG_GetLocalClientFromEntity(entref.entnum) != -1);
}
// 0049C6A0  cgame/cg_scr_main.cpp:14116 (140143B60)
void CScr_ForceInfraredMaterialsStreaming(scr_entref_t entref)
{
	CScr_GetEntity(entref);
	cg_t *cgameGlob = cgArray;
	cgameGlob->forceInfraredMaterialsStreaming = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0) != 0;
}
// 004968A0  cgame/cg_scr_main.cpp:10757 (14013CDA0): the time in seconds, to the nearest millisecond
void CScrCmd_Earthquake(scr_entref_t entref)
{
	const float scale = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 0);
	const float duration = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
	vec3_t source;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 2, source);
	const float radius = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 3);
	const int msec = _mm_cvttss_si32(_mm_set_ss(RoundToWhole(duration * 1000.0f + 0.5f, true)));
	CG_StartShakeCamera(static_cast<LocalClientNum_t>(entref.client), scale, msec, source, radius);
}
// 0049B900  cgame/cg_scr_main.cpp:13595 (140142E80): whether the camera is, whoever it is called on
void CScrCmd_UnderWater(scr_entref_t)
{
	const cg_t *cgameGlob = cgArray;
	const float waterHeight = CM_GetWaterHeight(cgameGlob->refdef.vieworg, 200.0f, -200.0f);
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, waterHeight > cgameGlob->refdef.vieworg.z ? 1 : 0);
}
// 004966F0  cgame/cg_scr_main.cpp:10704 (14013CB90)
void CScrCmd_GetWeaponPosFrac(scr_entref_t)
{
	CScr_GetLocalClientNum(0);
	Scr_AddFloat(SCRIPTINSTANCE_CLIENT, cgArray->predictedPlayerState.fWeaponPosFrac);
}
// 0048F7B0  cgame/cg_scr_main.cpp:4935 (1401329E0): 8, not 1, when he is
void CScr_AimingAtFriendly()
{
	CScr_GetLocalClientNum(0);
	Scr_AddInt(SCRIPTINSTANCE_CLIENT, static_cast<int>(cgArray->predictedPlayerState.weapFlags) & 8);
}
// 0048FE90  cgame/cg_scr_main.cpp:5250 (140133780)
void CScr_GetLocalClientEyePos()
{
	CScr_GetLocalClientNum(0);
	const playerState_s *ps = &cgArray->predictedPlayerState;
	vec3_t origin;
	origin.x = ps->origin.x;
	origin.y = ps->origin.y;
	origin.z = ps->viewHeightCurrent + ps->origin.z;
	AddLeanToPosition(origin, ps->viewangles.y, ps->leanf, 16.0f, 20.0f);
	Scr_AddVector(SCRIPTINSTANCE_CLIENT, origin);
}
static bool WeaponStateBetween(int first, int last)  // name made up
{
	const int weaponstate = cgArray->predictedPlayerState.weaponstate;
	return weaponstate >= first && weaponstate <= last;
}
// 00490340  cgame/cg_scr_main.cpp:5482 (140133FB0)
void CScr_IsThrowingGrenade()
{
	CScr_GetLocalClientNum(0);
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, WeaponStateBetween(WEAPONSTATE_OFFHAND_FIRST, WEAPONSTATE_OFFHAND_LAST));
}
// 00490420  cgame/cg_scr_main.cpp:5507 (140134060)
void CScr_IsMeleeing()
{
	CScr_GetLocalClientNum(0);
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, WeaponStateBetween(WEAPONSTATE_MELEE_INIT, WEAPONSTATE_MELEE_END));
}
// 00490500  cgame/cg_scr_main.cpp:5531 (140134110)
void CScr_IsSwitchingWeapons()
{
	CScr_GetLocalClientNum(0);
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, WeaponStateBetween(WEAPONSTATE_RAISING, WEAPONSTATE_DROPPING_ALT));
}
// 004905E0  cgame/cg_scr_main.cpp:5556 (1401341B0)
void CScr_IsOnTurret()
{
	CScr_GetLocalClientNum(0);
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, (cgArray->predictedPlayerState.eFlags & 0x300) != 0);
}
static void CScr_AddPlayer(int localClientNum, int entnum)  // name made up: CScr_AddEntity
{
	Scr_AddObject(SCRIPTINSTANCE_CLIENT, Scr_GetEntityId(SCRIPTINSTANCE_CLIENT, entnum, 0, static_cast<LocalClientNum_t>(localClientNum)));
}
// 00493B90  cgame/cg_scr_main.cpp:7496 (140138580)
void CScr_GetLocalPlayer()
{
	const LocalClientNum_t localClientNum = CScr_GetLocalClientNum(0);
	if (LocalClientIsActive(localClientNum))
		CScr_AddPlayer(localClientNum, cgArray->predictedPlayerEntity.nextState.number);
	else
		Scr_AddUndefined(SCRIPTINSTANCE_CLIENT);
}

// ---- sounds and effects

// name made up: a command of an alias and a place, or two
static void SND_PushEmitter(SndCommandType type, unsigned int id, const vec3_t &a, const vec3_t *b)
{
	if (!g_snd_init)
		return;
	SndCommand *cmd = SND_GetNewCommand();
	if (!cmd)
		return;
	cmd->type = type;
	cmd->context.emitter.id = id;
	cmd->context.emitter.origin[0] = a;
	if (b)
		cmd->context.emitter.origin[1] = *b;
	SND_CommandPush(cmd);
}
static void LoopEmitter(SndCommandType type)  // name made up
{
	vec3_t origin;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 1, origin);
	const unsigned int id = SND_FindAliasId(CScr_GetString(0));
	SND_PushEmitter(type, id, origin, nullptr);
}
static void LineEmitter(SndCommandType type)  // name made up
{
	vec3_t start, end;
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 1, start);
	Scr_GetVector(SCRIPTINSTANCE_CLIENT, 2, end);
	const unsigned int id = SND_FindAliasId(CScr_GetString(0));
	SND_PushEmitter(type, id, start, &end);
}
// 0048EC20  cgame/cg_scr_main.cpp:4485 (140131430)
void CScr_SoundLoopEmitter()
{
	LoopEmitter(SND_COMMAND_PLAY_LOOP_AT);
}
// 0048EC70  cgame/cg_scr_main.cpp:4499 (1401314D0)
void CScr_SoundStopLoopEmitter()
{
	LoopEmitter(SND_COMMAND_STOP_LOOP_AT);
}
// 0048ECC0  cgame/cg_scr_main.cpp:4509 (140131570)
void CScr_SoundLineEmitter()
{
	LineEmitter(SND_COMMAND_PLAY_LINE_AT);
}
// 0048ED20  cgame/cg_scr_main.cpp:4521 (140131640)
void CScr_SoundStopLineEmitter()
{
	LineEmitter(SND_COMMAND_STOP_LINE_AT);
}
// 0048EDF0  cgame/cg_scr_main.cpp:4549 (1401318E0; SND_StopSoundAliasOnEnt inlined)
void CScr_StopLocalSound()
{
	const LocalClientNum_t localClientNum = CScr_GetLocalClientNum(0);
	const unsigned int id = SND_FindAliasId(CScr_GetString(1));
	if (!id)
		return;
	const SndEntHandle ent = CG_SndEntHandle(localClientNum, cgArray->nextSnap->ps.clientNum);
	if (!g_snd_init)
		return;
	if (SndCommand *cmd = SND_GetNewCommand())
	{
		cmd->type = SND_COMMAND_STOP_ALIAS;
		cmd->context.stop_alias.ent = ent;
		cmd->context.stop_alias.alias_name = id;
		SND_CommandPush(cmd);
	}
}
// 0048EEB0  cgame/cg_scr_main.cpp:4565 (140131A00)
void CScr_SoundPlaying()
{
	Scr_AddBool(SCRIPTINSTANCE_CLIENT, SND_FindPlayback(Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0)) != nullptr);
}
// name made up: the ambient room or package a script puts the player in, or, without a name, out of
static void CScr_ForceAmbient(unsigned int cg_t::*override_)
{
	const int numParams = Scr_GetNumParam(SCRIPTINSTANCE_CLIENT);
	if (numParams <= 1)
		return;
	const int force = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0);
	Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1);
	if (numParams <= 2)
	{
		if (cgArray)
			cgArray->*override_ = 0;
		return;
	}
	const unsigned int hash = SND_FindAliasId(CScr_GetString(2));
	if (cgArray)
		cgArray->*override_ = force == 1 ? hash : 0;
}
// 00495750  cgame/cg_scr_main.cpp:9580 (14013B0C0; CG_SoundForceAmbientRoomChange inlined)
void CScr_ForceAmbientRoom()
{
	CScr_ForceAmbient(&cg_t::ambientRoomOverride);
}
// 004957D0  cgame/cg_scr_main.cpp:9603 (14013B170; CG_SoundForceAmbientPackageChange inlined)
void CScr_ForceAmbientPackage()
{
	CScr_ForceAmbient(&cg_t::ambientPackageOverride);
}
// 00493580  cgame/cg_scr_main.cpp:7141 (140137B80)
void CScr_StopFX()
{
	CScr_GetLocalClientNum(0);
	const unsigned int handle = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 1);
	FX_ThroughWithEffectHandle(fx_systemPool, handle, false);
}

// 00495620  cgame/cg_scr_main.cpp:8789 (14013A700)
void CScr_SetDemoLockOnValues()
{
	AITypeScript *aiType = CScr_GetAIType(Scr_GetInt(SCRIPTINSTANCE_CLIENT, 0));
	if (!aiType)
		return;
	aiType->demoLockOn.highlightDistance = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 1);
	aiType->demoLockOn.views[0].heightOffset = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 2);
	aiType->demoLockOn.views[0].pitchMin = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 3);
	aiType->demoLockOn.views[0].pitchMax = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 4);
	aiType->demoLockOn.views[1].heightOffset = Scr_GetInt(SCRIPTINSTANCE_CLIENT, 5);
	aiType->demoLockOn.views[1].pitchMin = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 6);
	aiType->demoLockOn.views[1].pitchMax = Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 7);
}
// 00492720  cgame/cg_scr_main.cpp:6684 (140136E20): of the debug drawing's commands
void CScr_box()
{
	vec3_t v;
	switch (Scr_GetNumParam(SCRIPTINSTANCE_CLIENT))
	{
	case 8:
		Scr_GetInt(SCRIPTINSTANCE_CLIENT, 7);
		[[fallthrough]];
	case 7:
		Scr_GetInt(SCRIPTINSTANCE_CLIENT, 6);
		[[fallthrough]];
	case 6:
		Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 5);
		[[fallthrough]];
	case 5:
		Scr_GetVector(SCRIPTINSTANCE_CLIENT, 4, v);
		[[fallthrough]];
	case 4:
		Scr_GetFloat(SCRIPTINSTANCE_CLIENT, 3);
		[[fallthrough]];
	case 3:
		Scr_GetVector(SCRIPTINSTANCE_CLIENT, 2, v);
		[[fallthrough]];
	case 2:
		Scr_GetVector(SCRIPTINSTANCE_CLIENT, 1, v);
		[[fallthrough]];
	case 1:
		Scr_GetVector(SCRIPTINSTANCE_CLIENT, 0, v);
		break;
	default:
		break;
	}
}

enum { ASSET_TYPE_COUNT = 60 };
extern const char *g_assetNames[];
bool DB_DoesXAssetExist(int type, const char *name);
// 0054FF90  database/db_registry.cpp:4553 (its first part, inlined)
static bool AssetOfTypeExists(const char *typeName, const char *name)  // name made up
{
	int type = 0;
	while (type < ASSET_TYPE_COUNT && I_stricmp(typeName, g_assetNames[type]))
		++type;
	if (type == ASSET_TYPE_COUNT)
	{
		Com_Error(ERR_SCRIPT, "type %s is not a valid asset type: see g_assetNames in db_assetnames.h\n", typeName);
		return false;
	}
	return DB_DoesXAssetExist(type, name);
}
// 0049FAB0  cgame/cg_scr_main.cpp:15917 (140147270): without the server's choice for Zombies
void CScr_GetPlayerFootstepTables()
{
	const auto footsteps = [](const char *name) {
		return static_cast<FootstepTableDef *>(DB_FindXAssetHeader(ASSET_TYPE_FOOTSTEP_TABLE, name, true, -1));
	};
	cg_level.player1stPerson = footsteps("default_1st_person");
	cg_level.player3rdPerson = footsteps("default_3rd_person");
	cg_level.player1stPersonQuiet = footsteps("default_1st_person_quiet");
	cg_level.player3rdPersonQuiet = footsteps("default_3rd_person_quiet");
	cg_level.player3rdPersonLoud = footsteps("default_3rd_person_loud");
	cg_level.defaultAi = footsteps("default_ai");
	cg_level.defaultFootstepFX =
	    static_cast<FootstepFXTableDef *>(DB_FindXAssetHeader(ASSET_TYPE_FOOTSTEPFX_TABLE, "mp_default_footstepfxtable", true, -1));
	if (AssetOfTypeExists("footsteptable", "fly_step_dog"))
		cg_level.dogSteps = footsteps("fly_step_dog");
}
#endif
