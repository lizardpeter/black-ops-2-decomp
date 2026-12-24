// cgame_mp/cg_draw_mp.cpp, Store build: the effects over a local client's whole screen.
#pragma once
#ifdef T6_STORE
enum BlurTime
{
	BLUR_TIME_RELATIVE = 0,
	BLUR_TIME_ABSOLUTE = 1,
};
enum BlurPriority
{
	BLUR_PRIORITY_NONE = 0,
	BLUR_PRIORITY_SCRIPT = 1,
};
struct ScreenBlur
{
	BlurPriority priority;
	BlurTime time;
	int timeStart;
	int timeEnd;
	float start;
	float end;
	float radius;
};
static_assert(sizeof(ScreenBlur) == 0x1C, "ScreenBlur");
struct ScreenBurn  // also each client's electrified state
{
	int startTime;
	int endTime;
	LocalClientNum_t localClientNum;
};
static_assert(sizeof(ScreenBurn) == 0xC, "ScreenBurn");
// recorded under the file that first used them
extern ScreenBurn s_screenBurn[1] __asm__("t6s@cgame_mp/cg_servercmds_mp.cpp@@s_screenBurn");
extern ScreenBurn s_screenElectrified[1] __asm__("t6s@cgame_mp/cg_servercmds_mp.cpp@@s_screenElectrified");
extern ScreenBlur s_screenBlur[1] __asm__("t6s@cgame_mp/cg_servercmds_mp.cpp@@s_screenBlur");
void CG_Blur(LocalClientNum_t localClientNum, int time, float endBlur, BlurTime timeType, BlurPriority priority);
void CG_ClearBurn(LocalClientNum_t localClientNum);
void CG_ClearElectrified(LocalClientNum_t localClientNum);
void CG_SetupFlameFX(LocalClientNum_t localClientNum, int enable);
void CG_SetupElectrifiedFX(LocalClientNum_t localClientNum, int enable);
#endif
