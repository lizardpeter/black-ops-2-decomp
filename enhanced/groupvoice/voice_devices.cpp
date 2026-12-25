// win32/win_voice.cpp, groupvoice/record_dsound.cpp and play_dsound.cpp, enhanced (P0103, B0195; P0193): voice chat
// records and plays at 48 kHz, starts playing sooner, and goes through WASAPI instead of DirectSound.
//
// The original opens the microphone and every player's playback buffer at 16 kHz, and lets a player's sound build up to
// 187 ms before it starts (B0195). These are the functions that name the format or those amounts, or call DirectSound:
// Voice_Init and Voice_GetLocalVoiceData, which the Store inlined the capture into, and Sound_SampleFrame. The sound
// itself is voice_mixer.cpp's and voice_wasapi.cpp's.
//
// What stays the exe's only ever stops or releases DirectSound's objects: Voice_Shutdown, and the sound command that
// stops everything (Store MP 14056E5E1). It finds objects of ours there, which do that to our own streams.
#ifdef T6_STORE
#include "groupvoice/dsound_voice.h"
#include "groupvoice/groupvoice.h"
#include "groupvoice/voice_codec.h"
#include "groupvoice/voice_stream.h"
#include "t6_static.h"
#include "universal/dvar.h"
#include "win32/win_shared.h"
#include "win32/win_voice.h"

#include <string.h>
#include <windows.h>

#define VOICE_STATIC(file, name) __asm__("t6s@" file "@@" #name)

extern int wavein_current_reclevel VOICE_STATIC("win32/win_voice.cpp", wavein_current_reclevel);
extern bool recording VOICE_STATIC("win32/win_voice.cpp", recording);
extern dsound_sample_t *currentRecordingSample VOICE_STATIC("win32/win_voice.cpp", currentRecordingSample);
extern dsound_sample_t *s_clientSamples[18] VOICE_STATIC("win32/win_voice.cpp", s_clientSamples);
extern int s_clientTalkTime[18] VOICE_STATIC("win32/win_voice.cpp", s_clientTalkTime);
extern bool g_recording_initialized VOICE_STATIC("groupvoice/record_dsound.cpp", g_recording_initialized);
extern bool g_currently_recording VOICE_STATIC("groupvoice/record_dsound.cpp", g_currently_recording);
extern dsound_sample_t *g_current_sample VOICE_STATIC("groupvoice/record_dsound.cpp", g_current_sample);
extern CaptureDevice *g_pDSCaptureInstance VOICE_STATIC("groupvoice/record_dsound.cpp", g_pDSCaptureInstance);
extern dsound_sample_t s_recordingSamples[20] VOICE_STATIC("groupvoice/record_dsound.cpp", s_recordingSamples);
extern dsound_sample_t *s_recordingSamplePtr VOICE_STATIC("groupvoice/record_dsound.cpp", s_recordingSamplePtr);
extern SoundDevice *lpds VOICE_STATIC("groupvoice/play_dsound.cpp", lpds);
extern bool dsoundplay_initialized VOICE_STATIC("groupvoice/play_dsound.cpp", dsoundplay_initialized);
extern const dvar_t *voice_mic_reclevel VOICE_STATIC("win32/win_voice.cpp", winvoice_mic_reclevel);
extern const dvar_t *voice_mic_scaler VOICE_STATIC("win32/win_voice.cpp", winvoice_mic_scaler);
extern const dvar_t *voice_loopback VOICE_STATIC("win32/win_voice.cpp", winvoice_loopback);
extern const dvar_t *voice_level VOICE_STATIC("win32/win_voice.cpp", winvoice_voice_level);
extern float voice_current_scaler;

bool Com_IsDedicatedServer();
// 14034D670 (name made up): whether the signed-in user has an Xbox privilege; *denied is 0 when so
bool Live_CheckPrivilege(void *, int privilege, int *denied);

namespace {

enum
{
	PRIVILEGE_COMMUNICATIONS = 252,
	NOT_IMPLEMENTED = static_cast<int>(0x80004001),  // E_NOTIMPL
};

// A player's playback, as the exe's own code sees it: every call but Release, Stop and SetCurrentPosition is unused
struct TalkerBuffer final : SoundBuffer
{
	int talker = 0;  // set, so that the object needs no constructor run: nothing runs one in this DLL

	int QueryInterface(const void *, void **) override { return NOT_IMPLEMENTED; }
	unsigned int AddRef() override { return 1; }
	unsigned int Release() override
	{
		VoiceMixer_StopTalker(talker);
		return 0;
	}
	int GetCaps(void *) override { return NOT_IMPLEMENTED; }
	int GetCurrentPosition(unsigned int *, unsigned int *) override { return NOT_IMPLEMENTED; }
	int GetFormat(void *, unsigned int, unsigned int *) override { return NOT_IMPLEMENTED; }
	int GetVolume(int *) override { return NOT_IMPLEMENTED; }
	int GetPan(int *) override { return NOT_IMPLEMENTED; }
	int GetFrequency(unsigned int *) override { return NOT_IMPLEMENTED; }
	int GetStatus(unsigned int *) override { return NOT_IMPLEMENTED; }
	int Initialize(void *, const void *) override { return NOT_IMPLEMENTED; }
	int Lock(unsigned int, unsigned int, void **, unsigned int *, void **, unsigned int *, unsigned int) override
	{
		return NOT_IMPLEMENTED;
	}
	int Play(unsigned int, unsigned int, unsigned int) override { return NOT_IMPLEMENTED; }
	int SetCurrentPosition(unsigned int) override { return 0; }
	int SetFormat(const void *) override { return NOT_IMPLEMENTED; }
	int SetVolume(int hundredthsOfDecibel) override
	{
		VoiceMixer_SetVolume(talker, hundredthsOfDecibel);
		return 0;
	}
	int SetPan(int) override { return NOT_IMPLEMENTED; }
	int SetFrequency(unsigned int) override { return NOT_IMPLEMENTED; }
	int Stop() override
	{
		VoiceMixer_StopTalker(talker);
		return 0;
	}
	int Unlock(void *, unsigned int, void *, unsigned int) override { return NOT_IMPLEMENTED; }
};

struct Playback final : SoundDevice
{
	int QueryInterface(const void *, void **) override { return NOT_IMPLEMENTED; }
	unsigned int AddRef() override { return 1; }
	unsigned int Release() override
	{
		VoicePlayback_Stop();
		return 0;
	}
	int CreateSoundBuffer(const SoundBufferDesc *, SoundBuffer **, void *) override { return NOT_IMPLEMENTED; }
	int GetCaps(void *) override { return NOT_IMPLEMENTED; }
	int DuplicateSoundBuffer(SoundBuffer *, SoundBuffer **) override { return NOT_IMPLEMENTED; }
	int SetCooperativeLevel(void *, unsigned int) override { return NOT_IMPLEMENTED; }
};

struct Microphone final : CaptureDevice
{
	int QueryInterface(const void *, void **) override { return NOT_IMPLEMENTED; }
	unsigned int AddRef() override { return 1; }
	unsigned int Release() override
	{
		VoiceCapture_Stop();
		return 0;
	}
	int CreateCaptureBuffer(const CaptureBufferDesc *, CaptureBuffer **, void *) override { return NOT_IMPLEMENTED; }
};

TalkerBuffer s_talkerBuffers[VOICE_TALKERS];
Playback s_playbackDevice;
Microphone s_microphone;

// DSOUNDRecord_NewSample: the next of the 20, for a player's playback or the microphone
dsound_sample_t *NewSample()
{
	if (s_recordingSamplePtr >= s_recordingSamples + 20)
		return nullptr;
	dsound_sample_t *const sample = s_recordingSamplePtr++;
	memset(sample, 0, sizeof(*sample));
	sample->frequency = VOICE_SAMPLE_RATE;
	sample->volume = 255;
	sample->pan = 128;
	sample->channels = 1;
	sample->stopPosition = -1;
	return sample;
}

// The microphone is opened the first time the game asks for its sound, as in the original
void StartRecording()
{
	VoiceMic_Clear();
	if (!VoiceCapture_Start())
		return;
	currentRecordingSample = NewSample();  // Voice_Shutdown looks into it: it has no capture buffer to release
	g_current_sample = currentRecordingSample;
	recording = currentRecordingSample != nullptr;
	g_currently_recording = recording;
}

void QueueCaptured(short *samples, int count)
{
	audioSample_t block = {};
	block.buffer = reinterpret_cast<unsigned char *>(samples);
	block.lengthInBytes = count * static_cast<int>(sizeof(short));
	block.lengthInSamples = count;
	block.bytesPerSample = sizeof(short);
	block.frequency = VOICE_SAMPLE_RATE;
	block.channels = 1;
	Record_QueueAudioDataForEncoding(&block);
}

}  // namespace

// 0079EBD0  win32/win_voice.cpp:108 (Store MP 14049E3B0, ZM 14049F040)
// The mixer calls after Mixer_InitWaveInLineInfo are left out: P0001 leaves them no line to change.
bool Voice_Init()
{
	winvoice_mic_mute = _Dvar_RegisterBool("winvoice_mic_mute", false, 0, "");
	voice_mic_reclevel = _Dvar_RegisterInt("winvoice_mic_reclevel", 0xFFFF, 0, 0xFFFF, 0, "");
	winvoice_save_voice = _Dvar_RegisterBool("winvoice_save_voice", false, 0, "");
	voice_mic_scaler = _Dvar_RegisterFloat("winvoice_mic_scaler", 1.0f, 0.25f, 2.0f, 0, "");
	voice_loopback = _Dvar_RegisterBool("winvoice_loopback", false, 0, "");
	voice_level = _Dvar_RegisterInt("winvoice_voice_level", 0xFF, 0, 0xFF, 0, "");
	wavein_current_reclevel = Dvar_GetInt(voice_mic_reclevel);

	int denied = -1;
	Live_CheckPrivilege(nullptr, PRIVILEGE_COMMUNICATIONS, &denied);
	if (denied != 0)
	{
		g_voice_initialized = 0;
		g_voice_record_initialized = 0;
		return true;
	}

	Mixer_InitWaveInLineInfo();
	g_current_bandwidth_setting = 0;
	s_recordingSamplePtr = s_recordingSamples;
	g_pDSCaptureInstance = &s_microphone;
	g_recording_initialized = true;
	g_voice_record_initialized = 0;  // once the microphone is open: Voice_GetLocalVoiceData
	Decode_Init(g_current_bandwidth_setting);
	Encode_Init(g_current_bandwidth_setting);
	memset(s_clientTalkTime, 0, sizeof(s_clientTalkTime));
	if (!dsoundplay_initialized)
	{
		if (!VoicePlayback_Start())
			return true;
		lpds = &s_playbackDevice;
		dsoundplay_initialized = true;
	}
	g_voice_initialized = 1;
	for (int i = 0; i < VOICE_TALKERS; ++i)
	{
		dsound_sample_t *const sample = s_clientSamples[i] = NewSample();
		if (!sample)  // the original sets the volume of a buffer that couldn't be made too: a null pointer (B0196)
			continue;
		s_talkerBuffers[i].talker = i;
		sample->DSB = &s_talkerBuffers[i];
		VoiceMixer_StopTalker(i);
		Sound_SetVolume(sample, Dvar_GetInt(voice_level));
	}
	return true;
}

// server play_dsound.cpp DSound_SetVolume: 0 to 255 as hundredths of a decibel, inlined in the Store's Voice_Init
void Sound_SetVolume(dsound_sample_t *sample, int volume)
{
	int level = (volume - 250) * 40;
	if (level > 0)
		level = 0;
	if (level < -10000)
		level = -10000;
	sample->DSB->SetVolume(level);
}

// Store MP 14049EC20, ZM 14049F8B0: called every client frame. Starts the microphone the first time, keeps the gain,
// and hands what was recorded since the last call to Record_QueueAudioDataForEncoding. Always returns 0: the packets
// go out from there.
int Voice_GetLocalVoiceData(SessionData *, LocalClientNum_t, ClientVoicePacket_s *)
{
	if (!g_voice_initialized || Com_IsDedicatedServer())
		return 0;
	if (!recording)
		StartRecording();
	// Without a microphone the player can't be shown as talking. One plugged in later works from then on, where the
	// original only looked when the sound started.
	g_voice_record_initialized = VoiceCapture_IsOpen();

	const float gain = Dvar_GetFloat(voice_mic_scaler);
	voice_current_scaler = gain < 0.5f ? 0.5f : gain > 1.5f ? 1.5f : gain;

	static short samples[VOICE_SAMPLE_RATE];  // all at once: a block's packets share as few messages as they fit in
	while (const int count = VoiceMic_Read(samples, sizeof(samples) / sizeof(samples[0])))
		QueueCaptured(samples, count);
	return 0;
}

void VoicePlayback_Write(dsound_sample_t *sample, short *samples, int count)
{
	if (sample->DSB)
		VoiceMixer_Write(static_cast<TalkerBuffer *>(sample->DSB)->talker, samples, count);
}

// 0068B550  groupvoice/play.cpp:114 (Store MP 14034BF50, ZM 14034C700): one player's playback, every client frame. The
// sound plays by itself, however long the frame takes; the game only keeps whether it does, which the sound command
// that stops everything asks.
void Sound_SampleFrame(dsound_sample_t *sample)
{
	if (sample && sample->DSB)
		sample->playing = VoiceMixer_IsPlaying(static_cast<TalkerBuffer *>(sample->DSB)->talker);
}
#endif
