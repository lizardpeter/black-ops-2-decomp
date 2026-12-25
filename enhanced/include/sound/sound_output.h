// The game's sound on its way out (P0194). The game mixes everything itself, on a thread of its own, into blocks of 256
// frames of 5.1 sound at 48 kHz. sound_queue.cpp takes them and turns them into what the device plays;
// sound_wasapi.cpp has the device and its thread; sd_output.cpp is what the game sees of it.
#pragma once
#include "enhanced/audio_format.h"

enum
{
	SOUND_RATE = 48000,
	SOUND_CHANNELS = 6,  // front left, front right, center, bass, back left, back right
	SOUND_BLOCK = 256,   // frames
	SOUND_BLOCKS_LEAST = 2,
	SOUND_BLOCKS_MOST = 6,  // the original's
	SOUND_DEVICE_ID = 256,  // characters
};

// The mixer's thread
void SoundQueue_Submit(const float *block);
// With the device's thread stopped
void SoundQueue_Reset();

// The device's thread
void SoundQueue_Open(const AudioDevice *device);
int SoundQueue_Ready();  // how many of the device's frames can be played
// `frames` of the mixer's sound, which must be ready, then `missing` that it was too late for
void SoundQueue_Render(void *out, int frames, int missing, const AudioDevice *device);
void SoundQueue_Skip(int frames);  // no device: 48 kHz frames nobody hears
void SoundQueue_WantMore();        // SoundOutput_Submitted is wanted once

// sd_output.cpp: the mixer may make so many more blocks
void SoundOutput_GiveBack(int blocks);

// sound_wasapi.cpp
void SoundOutput_Submitted();  // the mixer's thread
// null: the default device, whichever that is at the time
bool SoundOutput_Start(const wchar_t *deviceId);
bool SoundOutput_Stop();  // false: a driver hangs, and the thread goes on with the device it had
