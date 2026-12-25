// cgame_mp/cg_scr_main_mp.cpp, cgame/cg_scr_main.cpp: the client scripts' callbacks (8 bytes each in the Store)
#pragma once
#ifdef T6_STORE
struct cscr_mp_data_t
{
	unsigned __int64 airsupport;
	unsigned __int64 demo_jump;
	unsigned __int64 playerSwitch;
	unsigned __int64 killcam_begin;
	unsigned __int64 killcam_end;
	unsigned __int64 activateexploder;
	unsigned __int64 deactivateexploder;
};
struct cscr_data_t
{
	unsigned __int64 delete_;
	unsigned __int64 initstructs;
	unsigned __int64 createstruct;
	unsigned __int64 findstruct;
	unsigned __int64 levelscript;
	unsigned __int64 clientsysstatechange;
	unsigned __int64 maprestart;
	unsigned __int64 localclientconnect;
	unsigned __int64 localclientdisconnect;
	unsigned __int64 entityspawned;
	unsigned __int64 scriptmodelspawned;
	unsigned __int64 dogSoundNotify;
	unsigned __int64 clientFlagCB;
	unsigned __int64 clientFlagAsValCB;
	unsigned __int64 corpse_callback;
	unsigned __int64 playerJump;
	unsigned __int64 playerLand;
	unsigned __int64 playerFoliage;
	unsigned __int64 playerspawned;
	unsigned __int64 airsupport;
	unsigned __int64 entityshutdownCB;
	unsigned __int64 localClientChangedCB;
	unsigned __int64 argusnotify;
	unsigned __int64 suimessage;
	unsigned __int64 glassSmash;
	unsigned __int64 zombieEyes;
	unsigned __int64 gibEvent;
	unsigned __int64 playAiFootstep;
	unsigned __int64 soundsetambientstate;
	unsigned __int64 soundsetaiambientstate;
	unsigned __int64 soundplayuidecodeloop;
	struct
	{
		unsigned __int64 main;
		unsigned __int64 startupgametype;
		unsigned __int64 precachegametype;
	} gametype;
	unsigned __int64 finalizeInitialization;
};
static_assert(sizeof(cscr_data_t) == 0x118 && __builtin_offsetof(cscr_data_t, gametype) == 0xF8, "cscr_data_t (Store: CScr_LoadGameTypeScript 140105D90)");
extern cscr_mp_data_t cg_scr_mp_data;
extern cscr_data_t cg_scr_data;

unsigned __int64 CScr_LoadScriptAndLabel(const char *filename, const char *label);  // cg_main.cpp; 0 without one
#endif
