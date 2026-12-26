// Compare the packaged WASAPI queue with its baseline implementation.
// The driver stays baseline so a machine without AVX2 can skip the test.
#include <cassert>
#include <cstdio>
#include <random>
#include <vector>
#include "sound/sound_output.h"
#include "enhanced/simd_cpu.h"

static int blocks, submitted;
void SoundOutput_GiveBack(int n) { blocks += n; }
void SoundOutput_Submitted() { ++submitted; }

namespace reference {
int blocks, submitted;
void SoundOutput_GiveBack(int n) { blocks += n; }
void SoundOutput_Submitted() { ++submitted; }
#include "enhanced/sound/sound_queue.cpp"
}

static void Compare(AudioDevice device, unsigned seed)
{
	std::mt19937 rng(seed);
	SoundQueue_Reset();
	reference::SoundQueue_Reset();
	SoundQueue_Open(&device);
	reference::SoundQueue_Open(&device);
	float block[SOUND_BLOCK * SOUND_CHANNELS];
	for (int turn = 0; turn < 22; ++turn)
	{
		if (turn != 5)
		{
			for (float &v : block)
				v = static_cast<int>(rng()) / 1073741824.0f;
			block[0] = -0.0f;
			block[1] = 1e-8f;
			if (turn == 1)
			{
				// At 48 kHz the startup ramp has finished. Exercise clipping
				// and quantization on both sides of each full-scale endpoint.
				const float edge[] = {-1.00000012f, -1.0f, -0.99999994f, 0.99999994f, 1.0f, 1.00000012f,
				                      -0.0f, 0.0f, -1.0f / 32768, 1.0f / 32768, -0.5f, 0.5f};
				memcpy(block, edge, sizeof(edge));
			}
			SoundQueue_WantMore();
			reference::SoundQueue_WantMore();
			SoundQueue_Submit(block);
			reference::SoundQueue_Submit(block);
		}
		const int ready = SoundQueue_Ready();
		assert(ready == reference::SoundQueue_Ready());
		const int missing = turn == 5 ? 153 : turn == 16 ? 19 : 0;
		const unsigned offset = turn % 8;
		const size_t bytes = (ready + missing) * device.channels * AudioSampleBytes(device.format);
		std::vector<unsigned char> actual(bytes + 32, 0xa5), expected(actual);
		SoundQueue_Render(actual.data() + offset, ready, missing, &device);
		reference::SoundQueue_Render(expected.data() + offset, ready, missing, &device);
		assert(actual == expected);
		assert(SoundQueue_Ready() == reference::SoundQueue_Ready());
		assert(blocks == reference::blocks && submitted == reference::submitted);
	}
}

int main()
{
	if (!HasAVX2())
		return 77;
	unsigned count = 0;
	for (int rate : {32000, 44100, 48000, 88200, 96000, 192000})
		for (int channels : {1, 2, 3, 4, 5, 6, 7, 8, 10})
			for (auto format : {AUDIO_FORMAT_FLOAT, AUDIO_FORMAT_INT16, AUDIO_FORMAT_INT24, AUDIO_FORMAT_INT32})
				Compare({format, channels, rate}, 201 + count++);
	printf("%u device formats matched the baseline queue\n", count);
}
