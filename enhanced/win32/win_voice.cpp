// win32/win_voice.cpp, enhanced (P0001, B0002): voice chat leaves the Windows recording devices alone.
//
// The original sets every recording device's level to winvoice_mic_reclevel (100% by default) and its mute state to
// winvoice_mic_mute when voice starts, re-applies the level whenever the dvar changes, and restores both only on a
// clean Voice_Shutdown: after a crash the microphone stays at 100%. Here nothing touches the devices:
// - winvoice_mic_mute mutes the game's own capture: the local player doesn't count as talking while it's set.
// - winvoice_mic_reclevel no longer reaches the device; the game's capture gain is winvoice_mic_scaler. Mapping the
//   level onto that gain waits for the capture path (groupvoice/record.cpp) to be reconstructed.
// Everything else is the faithful code.
// The Store build inlines the mixer calls into Voice_Init, Voice_Shutdown and the level re-apply (1401C2950), all of
// which only touch the lines Mixer_InitWaveInLineInfo saved; there the patch is that function finding no line, so no
// device is ever changed (below). The servers' version replaces the callers instead (it was written first).
#ifdef T6_STORE
#define T6_ASSERT_DIR "c:\\t6\\code\\src\\win32\\"
#define T6_ASSERT_FILE T6_ASSERT_DIR "win_voice.cpp"
#define T6_SOURCE "win32/win_voice.cpp"

#include "win32/win_voice.h"

#include <stdio.h>
#include <string.h>

#include "groupvoice/dsound_voice.h"
#include "groupvoice/groupvoice.h"
#include "groupvoice/voice_codec.h"
#include "t6_static.h"
#include "universal/dvar.h"
#include "win32/win_shared.h"

enum
{
	MAX_CLIENTS = 18,
};

T6_STATIC WaveInLineInfo s_waveInLineInfo[8] T6_AT("", "s_waveInLineInfo");
T6_STATIC dsound_sample_t *s_clientSamples[MAX_CLIENTS] T6_AT("", "s_clientSamples");
T6_STATIC int s_clientTalkTime[MAX_CLIENTS] T6_AT("", "s_clientTalkTime");
T6_STATIC bool playing T6_AT("", "playing");

// 14049F270: the original also finds every mixer's wave-in line and saves its level and mute, so that Voice_Init can
// set them (winvoice_mic_reclevel, 100% by default; winvoice_mic_mute) and Voice_Shutdown restore them. Here the
// table stays empty: the set and restore loops have nothing to do, whatever the dvars say.
void Mixer_InitWaveInLineInfo()
{
	memset(s_waveInLineInfo, 0, sizeof(s_waveInLineInfo));
}

// B0010 / P0065: the original indexes s_clientSamples and s_clientTalkTime before its (assert-only) talker range
// check, so an out-of-range talker reads and writes past the 18-entry arrays. The bounds check runs before the
// arrays are touched.
// P0090: a packet is one Opus frame, decoded by the talker's own decoder with any frame lost before it made up for.
int Voice_IncomingVoiceData_Platform(SessionData *, ClientNum_t talker, unsigned char *data, int packetDataSize)
{
	short decodedData[VOICE_FRAME_SAMPLES * (VOICE_MAX_CONCEALED + 1)];
	if (!g_voice_initialized || talker < 0 || talker >= MAX_CLIENTS || !s_clientSamples[talker])
		return 0;
	playing = true;
	const int now = Sys_Milliseconds();
	const int samples = VoiceCodec_Decode(talker, data, packetDataSize, now - s_clientTalkTime[talker], decodedData);
	s_clientTalkTime[talker] = now;
	if (samples > 0)
		VoicePlayback_Write(s_clientSamples[talker], decodedData, samples);
	if (samples > 0 && Dvar_GetBool(winvoice_save_voice))
	{
		FILE *file = fopen("voice.wav", "ab");
		if (file)
		{
			fwrite(decodedData, samples * sizeof(short), 1, file);
			fclose(file);
		}
	}
	return packetDataSize;
}
#else
#define T6_ASSERT_DIR "c:\\t6\\code\\src\\win32\\"
#define T6_ASSERT_FILE T6_ASSERT_DIR "win_voice.cpp"
#define T6_SOURCE "win32/win_voice.cpp"

#include "win32/win_voice.h"

#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "client/client.h"
#include "groupvoice/groupvoice.h"
#include "t6_static.h"
#include "universal/dvar.h"
#include "win32/win_shared.h"

enum
{
	MAX_CLIENTS = 18,
};

T6_STATIC dsound_sample_t *s_clientSamples[MAX_CLIENTS] T6_AT("", "s_clientSamples");
T6_STATIC int s_clientTalkTime[MAX_CLIENTS] T6_AT("", "s_clientTalkTime");
T6_STATIC bool recording T6_AT("", "recording");
T6_STATIC bool playing T6_AT("", "playing");
T6_STATIC dsound_sample_t *currentRecordingSample T6_AT("", "currentRecordingSample");

bool Voice_Init()
{
	winvoice_mic_mute = _Dvar_RegisterBool("winvoice_mic_mute", false, 0, "Mute the microphone");
	winvoice_mic_reclevel = _Dvar_RegisterInt("winvoice_mic_reclevel", 0xFFFF, 0, 0xFFFF, 0, "Microphone recording level");
	winvoice_save_voice = _Dvar_RegisterBool("winvoice_save_voice", false, 0, "Write voice data to a file");
	winvoice_mic_scaler = _Dvar_RegisterFloat("winvoice_mic_scaler", 1.0f, 0.25f, 2.0f, 0, "Microphone scaler value");
	winvoice_loopback = _Dvar_RegisterBool("winvoice_loopback", false, 0, "Echo microphone input locally");
	winvoice_voice_level = _Dvar_RegisterInt("winvoice_voice_level", 0xFF, 0, 0xFF, 0, "Voice scaler value");

	g_current_bandwidth_setting = 0;
	HWND handle = GetDesktopWindow();
	if (Record_Init(false, handle))
		g_voice_record_initialized = 1;
	Decode_Init(g_current_bandwidth_setting);
	Encode_Init(g_current_bandwidth_setting);
	memset(s_clientTalkTime, 0, sizeof(s_clientTalkTime));
	if (Sound_Init(handle))
	{
		g_voice_initialized = 1;
		for (int i = 0; i < MAX_CLIENTS; ++i)
		{
			s_clientSamples[i] = Sound_NewSample();
			Sound_SetVolume(s_clientSamples[i], Dvar_GetInt(winvoice_voice_level));
		}
	}
	return true;
}

void Voice_Shutdown()
{
	if (!g_voice_initialized)
		return;
	for (int i = 0; i < MAX_CLIENTS; ++i)
	{
		if (s_clientSamples[i])
			Sound_DestroySample(s_clientSamples[i]);
	}
	if (recording)
	{
		Record_Stop(currentRecordingSample);
		Record_DestroySample(currentRecordingSample);
		recording = false;
	}
	Record_Shutdown();
	Encode_Shutdown();
	Decode_Shutdown();
	Sound_Shutdown();
	g_voice_initialized = 0;
	g_voice_record_initialized = 0;
}

bool Voice_IsLocalClientTalking(SessionData *session, LocalClientNum_t localClientNum)
{
	return g_voice_record_initialized && g_voice_initialized && !Dvar_GetBool(winvoice_mic_mute) && IN_IsTalkKeyHeld();
}

void Voice_Playback()
{
	if (!g_voice_initialized)
		return;
	for (int i = 0; i < MAX_CLIENTS; ++i)
		Sound_SampleFrame(s_clientSamples[i]);
	Sound_Frame();
}

// B0010 / P0065: bounds-check the talker before indexing s_clientSamples / s_clientTalkTime.
int Voice_IncomingVoiceData_Platform(SessionData *session, ClientNum_t talker, unsigned char *data, int packetDataSize)
{
	short decodedData[4096];
	if (!g_voice_initialized || talker < 0 || talker >= MAX_CLIENTS || !s_clientSamples[talker])
		return 0;
	if (!playing)
		playing = true;
	int size = 0;
	int offset = 0;
	s_clientTalkTime[talker] = Sys_Milliseconds();
	while (offset < packetDataSize)
	{
		int frameSize = g_decode_frame_size;
		if (packetDataSize - offset < g_decode_frame_size)
			frameSize = packetDataSize - offset;
		size = Decode_Sample((char *)&data[offset], frameSize, decodedData, g_decode_frame_size);
		if (size > 0)
			Sound_UpdateSample(s_clientSamples[talker], (char *)decodedData, size);
		offset += frameSize;
	}
	if (Dvar_GetBool(winvoice_save_voice))
	{
		FILE *file = fopen("voice.wav", "ab");
		if (file)
		{
			fwrite(decodedData, size, 1, file);
			fclose(file);
		}
	}
	return packetDataSize;
}
#endif
