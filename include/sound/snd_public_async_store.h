// sound/snd_public_async.cpp, Store build: the commands the game hands to the sound thread.
#pragma once
#ifdef T6_STORE
union SndEntHandle  // snd.h
{
	unsigned int handle;
};
struct SndCommand
{
	SndCommand *next;
	int type;  // SndCommandType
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
		unsigned char unknown[0x90];
	} context;
};
static_assert(__builtin_offsetof(SndCommand, type) == 8 && __builtin_offsetof(SndCommand, context) == 0x10,
              "SndCommand (x64)");
enum
{
	SND_COMMAND_STOP_ALIAS = 3,
	SND_COMMAND_SET_PLAYBACK_ATTENUATION = 0xE,
	SND_COMMAND_SET_PLAYBACK_ATTENUATION_RATE = 0xF,
	SND_COMMAND_SET_PLAYBACK_PITCH = 0x10,
	SND_COMMAND_SET_PLAYBACK_PITCH_RATE = 0x11,
	SND_COMMAND_SET_LOOP_STATE = 0x2E,
};
SndCommand *SND_GetNewCommand();
void SND_CommandPush(SndCommand *cmd);
// name made up: g_snd.init, the server's SndLocal field SND_Active returns (g_snd's Store base isn't mapped)
extern "C" int g_snd_init;
#endif
