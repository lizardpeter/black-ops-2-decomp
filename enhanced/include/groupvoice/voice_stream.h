// Voice chat's own sound path (P0193): voice_mixer.cpp mixes what the players say and takes what the microphone hears,
// both at the device's rate on an audio thread; voice_wasapi.cpp has the threads and the devices.
#pragma once
#include "groupvoice/voice_codec.h"

enum
{
	VOICE_TALKERS = 18,
	VOICE_PER_MS = VOICE_SAMPLE_RATE / 1000,
};

enum VoiceDeviceFormat
{
	VOICE_FORMAT_NONE,
	VOICE_FORMAT_FLOAT,
	VOICE_FORMAT_INT16,
	VOICE_FORMAT_INT24,
	VOICE_FORMAT_INT32,
};

struct VoiceDevice
{
	VoiceDeviceFormat format;
	int channels;
	int rate;
};

// The game's thread
bool VoiceMixer_Write(int talker, const short *samples, int count);  // false: too much waits already
void VoiceMixer_SetVolume(int talker, int hundredthsOfDecibel);
void VoiceMixer_StopTalker(int talker);  // drops what waits
bool VoiceMixer_IsPlaying(int talker);
int VoiceMic_Read(short *samples, int most);  // 48 kHz mono, oldest first
void VoiceMic_Clear();

// The audio threads
void VoiceMixer_Open(int rate);  // before the first Render at another rate
void VoiceMixer_Render(void *out, int frames, const VoiceDevice *device);
void VoiceMic_Open(int rate);
void VoiceMic_Capture(const void *in, int frames, const VoiceDevice *device);  // null: silence

// The devices (voice_wasapi.cpp). Each opens on a thread of its own, and opens again when the device goes away or
// another becomes the default one.
bool VoicePlayback_Start();
void VoicePlayback_Stop();
bool VoiceCapture_Start();
void VoiceCapture_Stop();
bool VoiceCapture_IsOpen();
