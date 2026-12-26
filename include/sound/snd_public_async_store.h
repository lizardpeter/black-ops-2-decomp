// sound/snd_public_async.cpp, Store build: the commands the game gives the sound thread.
#pragma once
#ifdef T6_STORE
#include "universal/q_shared.h"
#include "qcommon/qcommon.h"
struct SndBank;
struct SndPatch;
struct SndDriverGlobals;

enum SndCommandType : int  // the ones used here so far
{
	SND_COMMAND_NOP = 0,
	SND_COMMAND_PLAY = 2,
	SND_COMMAND_STOP_ALIAS = 3,
	SND_COMMAND_SET_LISTENER = 8,
	SND_COMMAND_SET_PLAYBACK_ATTENUATION = 0xE,
	SND_COMMAND_SET_PLAYBACK_ATTENUATION_RATE = 0xF,
	SND_COMMAND_SET_PLAYBACK_PITCH = 0x10,
	SND_COMMAND_SET_PLAYBACK_PITCH_RATE = 0x11,
	SND_COMMAND_STOP_PLAYBACK = 0x12,
	SND_COMMAND_DUCK = 0x14,
	SND_COMMAND_SET_ENT_STATE = 0x15,
	SND_COMMAND_PLAY_LOOP_AT = 0x17,
	SND_COMMAND_STOP_LOOP_AT = 0x18,
	SND_COMMAND_PLAY_LINE_AT = 0x19,
	SND_COMMAND_STOP_LINE_AT = 0x1A,
	SND_COMMAND_SET_CONTEXT = 0x1C,
	SND_COMMAND_SCRIPT_TIMESCALE = 0x1E,
	SND_COMMAND_LOAD_PATCH = 0x22,
	SND_COMMAND_LOAD_GLOBALS = 0x24,
	SND_COMMAND_RESTART_DRIVER = 0x27,
	SND_COMMAND_SET_MUSIC_STATE = 0x29,
	SND_COMMAND_SET_LOOP_STATE = 0x2E,
	SND_COMMAND_PLAY_LOOPS = 0x2F,
	SND_COMMAND_SHUTDOWN = 0x30,
};
union SndEntHandle  // snd.h
{
	unsigned int handle;
};
struct SndPlayback;
struct SndCommandPlay
{
	unsigned int alias;
	int fadeTimeMs;
	float attenuation;
	SndEntHandle entHandle;
	int notify;
	vec3_t position;
	vec3_t direction;
	SndPlayback *playback;
	int startPaused;
	int setEntState;
	vec3_t origin;
	vec3_t velocity;
	vec3_t orientation[3];
	int setScriptValues;
	float scriptPitch;
	float scriptPitchRate;
	float scriptAttenuation;
	float scriptAttenuationRate;
};
static_assert(sizeof(SndCommandPlay) == 0x90 && __builtin_offsetof(SndCommandPlay, position) == 0x14 &&
              __builtin_offsetof(SndCommandPlay, playback) == 0x30 && __builtin_offsetof(SndCommandPlay, origin) == 0x40 &&
              __builtin_offsetof(SndCommandPlay, orientation) == 0x58 &&
              __builtin_offsetof(SndCommandPlay, setScriptValues) == 0x7C, "SndCommandPlay (Store)");
struct SndEntLoop
{
	unsigned int id;
	SndEntHandle handle;
	vec3_t origin;
	short fade;
};
static_assert(sizeof(SndEntLoop) == 0x18 && __builtin_offsetof(SndEntLoop, fade) == 0x14, "SndEntLoop");
struct SndCommandPlayLoops
{
	SndEntLoop loops[5];
	int count;
};
static_assert(__builtin_offsetof(SndCommandPlayLoops, count) == 0x78, "SndCommandPlayLoops");
struct SndCommandSetEntState
{
	SndEntHandle handle;
	vec3_t origin;
	vec3_t velocity;
	vec3_t orientation[3];
};
static_assert(sizeof(SndCommandSetEntState) == 0x40 && __builtin_offsetof(SndCommandSetEntState, velocity) == 0x10 &&
              __builtin_offsetof(SndCommandSetEntState, orientation) == 0x1C, "SndCommandSetEntState");
enum SndDuckCategoryType : int
{
	SND_DUCK_CATEGORY_ALIAS = 0,
	SND_DUCK_CATEGORY_AMBIENT = 1,
	SND_DUCK_CATEGORY_SCRIPT = 2,
	SND_DUCK_CATEGORY_ADS = 5,
	SND_DUCK_CATEGORY_MENU = 6,
	SND_DUCK_CATEGORY_HEALTH = 8,
	SND_DUCK_CATEGORY_LEVELFADE = 0xA,
};
struct SndCommandSetListener
{
	LocalClientNum_t listener;
	ClientNum_t clientNum;
	int team;  // team_t
	vec3_t origin;
	vec3_t axis[3];
};
static_assert(sizeof(SndCommandSetListener) == 0x3C && __builtin_offsetof(SndCommandSetListener, axis) == 0x18,
              "SndCommandSetListener");
struct SndCommand
{
	SndCommand *next;
	SndCommandType type;
	union alignas(8)  // SndCommandContext (holds pointers)
	{
		struct
		{
			SndEntHandle ent;
			unsigned int alias_name;
		} stop_alias;
		struct
		{
			int playback_id;
			float value;  // its attenuation, pitch or rate of either
		} playback;       // name made up: four commands of the server's with one layout
		struct
		{
			SndEntHandle ent;
			unsigned int alias_name;
			float attenuation;
			float attenuation_rate;
			float pitch;
			float pitch_rate;
		} loop_state;
		struct
		{
			unsigned int id;
			vec3_t origin[2];  // a loop has only the first
		} emitter;         // name made up: loop_at and line_at
		unsigned int id;   // name made up: a playback's, a music state's
		float timescale;  // script_timescale
		SndPatch *patch;
		SndDriverGlobals *globals;
		struct
		{
			unsigned int type;
			unsigned int value;
		} set_context;
		SndCommandSetListener set_listener;
		struct
		{
			SndDuckCategoryType type;
			unsigned int id;
			float amount;
		} duck;
		SndCommandPlay play;
		SndCommandSetEntState set_ent_state;
		SndCommandPlayLoops playLoops;
	} context;
};
static_assert(sizeof(SndCommand) == 0xA0 && __builtin_offsetof(SndCommand, context) == 0x10, "SndCommand (x64)");

SndCommand *SND_GetNewCommand();
SndCommand *SND_CommandPeek();
void SND_CommandPush(SndCommand *cmd);
void SND_PossiblyUpdate(int minUpdateMs);
void SND_SetContext(const char *type, const char *value);
void SND_UpdateWait();
void SND_Shutdown();
void SND_NotifyPump();
// name made up: g_snd.init, the server's SndLocal field SND_Active returns (g_snd's Store base isn't mapped)
extern "C" int g_snd_init;
void SNDL_AddBank(SndBank *bank);

// What the sound thread tells the game back
enum SndNotifyType : int
{
	SND_NOTIFY_NOP = 0,
	SND_NOTIFY_ENT_UPDATE = 1,
	SND_NOTIFY_SUBTITLE = 2,
	SND_NOTIFY_LENGTH = 3,
	SND_NOTIFY_PLAYBACK_UPDATE = 4,
	SND_NOTIFY_PLAYBACK_FREE = 5,
	SND_NOTIFY_BANK_FREE = 6,
};
struct SndPlayback
{
	int id;  // -1 while it's free
	float attenuation;
	int lengthMs;
	int playedMs;
	unsigned int aliasId;
	SndEntHandle entHandle;
	SndPlayback *next;
};
static_assert(sizeof(SndPlayback) == 0x20, "SndPlayback (x64)");
struct SndNotify
{
	SndNotify *next;
	SndNotifyType type;
	union alignas(8)  // SndNotifyContext
	{
		struct
		{
			SndEntHandle handle;
		} ent_update;
		struct
		{
			unsigned int lengthMs;
			const char *subtitle;
		} subtitle;
		struct
		{
			unsigned int lengthMs;
			unsigned int ent;
		} length;
		struct
		{
			SndPlayback *playback;
		} playback_free;
		struct
		{
			SndPlayback *playback;
			float attenuation;
			unsigned int lengthMs;
			unsigned int playedMs;
		} playback_update;
	} context;
};
static_assert(sizeof(SndNotify) == 0x28 && __builtin_offsetof(SndNotify, context) == 0x10, "SndNotify (x64)");
extern SndPlayback g_snd_playbacks[272];  // g_snd.playbacks
SndNotify *SND_GetNewNotify();
void SND_NotifyPush(SndNotify *cmd);
bool Com_IsDedicatedServer();
extern bool win_noSound;          // name made up: no sound device, or "nosnd" on the command line (WinMain 14049BFC0)
extern int g_snd_banksLoading;    // name made up: g_snd.banksLoading (g_snd's Store base isn't mapped)

// name made up: what the server's three below test (the linker gave it another function's name there)
inline bool SND_IsAvailable()
{
	return !Com_IsDedicatedServer() && !win_noSound;
}
// 008C2110  sound/snd_public_async.cpp:1403 (inlined)
inline void SND_AddBank(SndBank *bank)
{
	if (!SND_IsAvailable())
		return;
	++g_snd_banksLoading;
	SNDL_AddBank(bank);
}
// 008C2160  sound/snd_public_async.cpp:1440 (inlined)
inline void SND_AddPatch(SndPatch *patch)
{
	if (!SND_IsAvailable())
		return;
	if (SndCommand *cmd = SND_GetNewCommand())
	{
		cmd->type = SND_COMMAND_LOAD_PATCH;
		cmd->context.patch = patch;
		SND_CommandPush(cmd);
	}
}
// 008C21B0  sound/snd_public_async.cpp:1483 (inlined)
inline void SND_AddGlobals(SndDriverGlobals *globals)
{
	if (!SND_IsAvailable())
		return;
	if (SndCommand *cmd = SND_GetNewCommand())
	{
		cmd->type = SND_COMMAND_LOAD_GLOBALS;
		cmd->context.globals = globals;
		SND_CommandPush(cmd);
	}
}
#endif
