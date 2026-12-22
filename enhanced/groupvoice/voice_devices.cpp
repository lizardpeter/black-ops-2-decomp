// win32/win_voice.cpp, groupvoice/record_dsound.cpp and play_dsound.cpp, enhanced (P0103, B0195): voice chat records
// and plays at 48 kHz, and starts playing sooner.
//
// The original opens the microphone and every player's playback buffer at 16 kHz, and lets a player's sound build up to
// 187 ms before it starts (B0195). These are the functions that name the format or those amounts: Voice_Init and
// Voice_GetLocalVoiceData, which the Store inlined the capture into, and Sound_SampleFrame. The rest of the back end
// (Sound_UpdateSample, Voice_Shutdown) works in bytes and stays the exe's.
#ifdef T6_STORE
#include "groupvoice/dsound_voice.h"
#include "groupvoice/groupvoice.h"
#include "groupvoice/voice_codec.h"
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
extern "C" int DirectSoundCaptureCreate(const void *guid, CaptureDevice **device, void *outer);
extern "C" int DirectSoundCreate8(const void *guid, SoundDevice **device, void *outer);

namespace {

enum
{
	MAX_CLIENTS = 18,
	PRIVILEGE_COMMUNICATIONS = 252,
	NO_DRIVER = static_cast<int>(0x88780078),  // DSERR_NODRIVER

	SAMPLE_BYTES = 2,
	BYTES_PER_MS = VOICE_SAMPLE_RATE / 1000 * SAMPLE_BYTES,
	BUFFER_BYTES = 1000 * BYTES_PER_MS,

	// How much of a player's sound waits to be played. The original's, in its own 16 kHz: 187, 10 and 312 ms.
	START_BYTES = 80 * BYTES_PER_MS,   // playing starts, and what is aimed for
	LOW_BYTES = 40 * BYTES_PER_MS,     // play slower below this
	HIGH_BYTES = 160 * BYTES_PER_MS,   // and faster above this
	MOST_BYTES = 400 * BYTES_PER_MS,   // sound that would wait longer is dropped (after a hitch, say)
	SILENCE_BYTES = 100 * BYTES_PER_MS,  // kept after the newest sound: more than a game frame
};

enum PlayMode : unsigned char
{
	PLAY_FASTER,
	PLAY_SLOWER,
	PLAY_NORMAL,
};

WaveFormat VoiceFormat()
{
	WaveFormat format = {};
	format.tag = 1;  // PCM
	format.channels = 1;
	format.samplesPerSecond = VOICE_SAMPLE_RATE;
	format.bytesPerSecond = VOICE_SAMPLE_RATE * SAMPLE_BYTES;
	format.blockAlign = SAMPLE_BYTES;
	format.bitsPerSample = 16;
	return format;
}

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
	sample->playMode = PLAY_NORMAL;
	return sample;
}

dsound_sample_t *NewPlaybackSample()
{
	dsound_sample_t *const sample = NewSample();
	if (!sample)
		return nullptr;
	WaveFormat format = VoiceFormat();
	SoundBufferDesc desc = {};
	desc.size = sizeof(desc);
	desc.flags = 0x80E8;  // global focus; volume, pan and frequency control; software
	desc.bufferBytes = BUFFER_BYTES;
	desc.format = &format;
	sample->dwBufferSize = BUFFER_BYTES;
	if (lpds->CreateSoundBuffer(&desc, &sample->DSB, nullptr) < 0)
	{
		sample->DSB = nullptr;
		return nullptr;
	}
	return sample;
}

void StartRecording()
{
	currentRecordingSample = NewSample();
	recording = true;
	if (!g_recording_initialized || !currentRecordingSample)
		return;
	WaveFormat format = VoiceFormat();
	CaptureBufferDesc desc = {};
	desc.size = sizeof(desc);
	desc.bufferBytes = BUFFER_BYTES;
	desc.format = &format;
	dsound_sample_t *const sample = currentRecordingSample;
	if (g_pDSCaptureInstance->CreateCaptureBuffer(&desc, &sample->DSCB, nullptr) < 0)
	{
		sample->DSCB = nullptr;
		return;
	}
	sample->dwBufferSize = BUFFER_BYTES;
	sample->dwCaptureOffset = 0;
	if (sample->DSCB->Start(1) >= 0)  // looping
	{
		g_current_sample = sample;
		g_currently_recording = true;
	}
}

void QueueCaptured(void *buffer, unsigned int bytes)
{
	if (!buffer || bytes == 0)
		return;
	audioSample_t block = {};
	block.buffer = static_cast<unsigned char *>(buffer);
	block.lengthInBytes = static_cast<int>(bytes);
	block.lengthInSamples = static_cast<int>(bytes / SAMPLE_BYTES);
	block.bytesPerSample = SAMPLE_BYTES;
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
	void *const window = GetDesktopWindow();
	g_recording_initialized = false;
	s_recordingSamplePtr = s_recordingSamples;
	if (DirectSoundCaptureCreate(nullptr, &g_pDSCaptureInstance, nullptr) >= 0)
	{
		g_recording_initialized = true;
		g_voice_record_initialized = 1;
	}
	Decode_Init(g_current_bandwidth_setting);
	Encode_Init(g_current_bandwidth_setting);
	memset(s_clientTalkTime, 0, sizeof(s_clientTalkTime));
	if (!dsoundplay_initialized)
	{
		if (DirectSoundCreate8(nullptr, &lpds, nullptr) < 0 || lpds->SetCooperativeLevel(window, 2) < 0)
			return true;
		dsoundplay_initialized = true;
	}
	g_voice_initialized = 1;
	for (dsound_sample_t *&sample : s_clientSamples)
	{
		sample = NewPlaybackSample();
		if (sample)  // the original sets the volume of a buffer that couldn't be made too: a null pointer (B0196)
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
	if (!g_voice_record_initialized || !g_voice_initialized || Com_IsDedicatedServer())
		return 0;
	if (!recording)
		StartRecording();

	const float gain = Dvar_GetFloat(voice_mic_scaler);
	voice_current_scaler = gain < 0.5f ? 0.5f : gain > 1.5f ? 1.5f : gain;

	dsound_sample_t *const sample = g_current_sample;
	if (!g_recording_initialized || !g_currently_recording || !sample)
		return 0;
	unsigned int capture = 0, read = 0;
	const int result = sample->DSCB->GetCurrentPosition(&capture, &read);
	if (result == NO_DRIVER)
	{
		if (g_pDSCaptureInstance)
			g_pDSCaptureInstance->Release();
		g_pDSCaptureInstance = nullptr;
		g_recording_initialized = false;
		return 0;
	}
	if (result < 0)  // the original goes on with a position it wasn't given
		return 0;
	unsigned int bytes = read - sample->dwCaptureOffset;
	if (read < sample->dwCaptureOffset)
		bytes += sample->dwBufferSize;
	bytes &= ~3u;
	if (bytes == 0)
		return 0;
	void *first = nullptr, *second = nullptr;
	unsigned int firstBytes = 0, secondBytes = 0;
	if (sample->DSCB->Lock(sample->dwCaptureOffset, bytes, &first, &firstBytes, &second, &secondBytes, 0) < 0)
		return 0;
	QueueCaptured(first, firstBytes);
	QueueCaptured(second, secondBytes);
	sample->dwCaptureOffset = (sample->dwCaptureOffset + firstBytes + secondBytes) % sample->dwBufferSize;
	sample->DSCB->Unlock(first, firstBytes, second, secondBytes);
	return 0;
}

// The buffer loops, and the game looks at it once a frame: a player whose sound runs out was heard repeating what the
// buffer held a second before, until that look (B0197). So silence always follows the newest sound.
void VoicePlayback_Write(dsound_sample_t *sample, short *samples, int count)
{
	const int bytes = count * SAMPLE_BYTES;
	if (!sample->DSB || bytes <= 0 || sample->bytesBuffered + bytes > MOST_BYTES)
		return;
	if (Sound_UpdateSample(sample, reinterpret_cast<char *>(samples), bytes) <= 0)
		return;
	void *first = nullptr, *second = nullptr;
	unsigned int firstBytes = 0, secondBytes = 0;
	if (sample->DSB->Lock(sample->currentOffset, SILENCE_BYTES, &first, &firstBytes, &second, &secondBytes, 0) < 0)
		return;
	if (first)
		memset(first, 0, firstBytes);
	if (second)
		memset(second, 0, secondBytes);
	sample->DSB->Unlock(first, firstBytes, second, secondBytes);
}

// 0068B550  groupvoice/play.cpp:114 (Store MP 14034BF50, ZM 14034C700): one player's playback, every client frame
void Sound_SampleFrame(dsound_sample_t *sample)
{
	if (!sample || !sample->DSB)
		return;
	SoundBuffer *const buffer = sample->DSB;
	const int waiting = sample->bytesBuffered;
	if (!sample->playing)
	{
		if (waiting < START_BYTES)
			return;
		if (buffer->Play(0, 0, 1) < 0)  // looping
			return;
		buffer->SetCurrentPosition(sample->lastPlayPos);
		sample->playing = true;
		sample->playMode = PLAY_NORMAL;
	}
	unsigned int play = 0, write = 0;
	if (buffer->GetCurrentPosition(&play, &write) < 0)
		return;
	const int stop = sample->stopPosition;
	if (stop >= 0)
	{
		const int last = static_cast<int>(sample->lastPlayPos), now = static_cast<int>(play);
		if (now < last ? (last <= stop || stop <= now) : (last < stop && stop <= now))
		{
			// DSound_StopSample
			buffer->Stop();
			sample->stopPosition = -1;
			sample->channel = -1;
			sample->playing = false;
			buffer->SetCurrentPosition(0);
			return;
		}
	}

	// DSound_AdjustSamplePlayback: a little faster or slower until what waits is back at what is aimed for
	if (waiting < LOW_BYTES)
		sample->playMode = PLAY_SLOWER;
	else if (waiting > HIGH_BYTES)
		sample->playMode = PLAY_FASTER;
	else if ((sample->playMode == PLAY_FASTER && waiting <= START_BYTES) ||
	         (sample->playMode == PLAY_SLOWER && waiting >= START_BYTES))
		sample->playMode = PLAY_NORMAL;
	const int percent = sample->playMode == PLAY_FASTER ? 102 : sample->playMode == PLAY_SLOWER ? 99 : 100;
	buffer->SetFrequency(sample->frequency / 100 * percent);

	int played = static_cast<int>(play - sample->lastPlayPos);
	if (played < 0)
		played += sample->dwBufferSize;
	sample->bytesBuffered -= played;
	if (sample->bytesBuffered > 0)
	{
		sample->lastPlayPos = play;
		return;
	}
	// DSound_HandleBufferUnderrun: everything has been played; the next sound starts over
	buffer->Stop();
	buffer->SetCurrentPosition(0);
	sample->currentBufferLength = 0;
	sample->currentOffset = 0;
	sample->lastOffset = 0;
	sample->lastPlayPos = 0;
	sample->playing = false;
	sample->bytesBuffered = 0;
}
#endif
