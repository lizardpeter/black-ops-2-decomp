// What the enhanced build's sound streams share (P0195 voice chat, P0194 the game's sound): the formats Windows' sound
// devices take, and a filter for playing a sound at another rate than its own. No Windows calls: enhanced/wasapi.h has
// those.
#pragma once
#include <math.h>
#include <string.h>

enum AudioFormat
{
	AUDIO_FORMAT_NONE,
	AUDIO_FORMAT_FLOAT,
	AUDIO_FORMAT_INT16,
	AUDIO_FORMAT_INT24,
	AUDIO_FORMAT_INT32,
};

struct AudioDevice
{
	AudioFormat format;
	int channels;
	int rate;
};

enum
{
	SINC_TAPS = 64,
	SINC_PHASES = 256,
};

// A windowed sinc between the samples of a sound, for reading it at any speed
struct SincFilter
{
	float taps[SINC_PHASES + 1][SINC_TAPS];
	int rateIn, rateOut;

	void Make(int in, int out)
	{
		if (in == rateIn && out == rateOut)
			return;
		rateIn = in;
		rateOut = out;
		const double pi = 3.14159265358979323846;
		const double cutoff = 0.92 * (out < in ? static_cast<double>(out) / in : 1.0);
		for (int phase = 0; phase <= SINC_PHASES; ++phase)
		{
			double sum = 0.0;
			double made[SINC_TAPS];
			for (int tap = 0; tap < SINC_TAPS; ++tap)
			{
				const double x = tap - (SINC_TAPS / 2 - 1) - static_cast<double>(phase) / SINC_PHASES;
				const double sinc = x == 0.0 ? cutoff : sin(pi * cutoff * x) / (pi * x);
				const double at = x / (SINC_TAPS / 2);
				const double window = at <= -1.0 || at >= 1.0 ? 0.0 : 0.42 + 0.5 * cos(pi * at) + 0.08 * cos(2 * pi * at);
				made[tap] = sinc * window;
				sum += made[tap];
			}
			for (int tap = 0; tap < SINC_TAPS; ++tap)
				taps[phase][tap] = static_cast<float>(made[tap] / sum);
		}
	}

	// `samples`: SINC_TAPS of them, the one at or before the wanted time at SINC_TAPS / 2 - 1
	float At(const float *samples, double fraction) const
	{
		const double place = fraction * SINC_PHASES;
		const int phase = static_cast<int>(place);
		const float between = static_cast<float>(place - phase);
		const float *const a = taps[phase], *const b = taps[phase + 1];
		float sum = 0.0f;
		for (int tap = 0; tap < SINC_TAPS; ++tap)
			sum += samples[tap] * (a[tap] + between * (b[tap] - a[tap]));
		return sum;
	}
};

inline int AudioSampleBytes(AudioFormat format)
{
	return format == AUDIO_FORMAT_INT16 ? 2 : format == AUDIO_FORMAT_INT24 ? 3 : 4;
}

inline void AudioPut(unsigned char *out, AudioFormat format, float value)
{
	if (format == AUDIO_FORMAT_FLOAT)
	{
		memcpy(out, &value, sizeof(value));
		return;
	}
	const double scaled = value * 2147483647.0;
	const int whole = static_cast<int>(scaled);
	const int bytes = AudioSampleBytes(format);
	const unsigned int bits = static_cast<unsigned int>(whole);
	for (int i = 0; i < bytes; ++i)
		out[i] = static_cast<unsigned char>(bits >> (8 * (4 - bytes + i)));
}

inline float AudioGet(const unsigned char *in, AudioFormat format)
{
	if (format == AUDIO_FORMAT_FLOAT)
	{
		float value;
		memcpy(&value, in, sizeof(value));
		return value;
	}
	const int bytes = AudioSampleBytes(format);
	unsigned int bits = 0;
	for (int i = 0; i < bytes; ++i)
		bits |= static_cast<unsigned int>(in[i]) << (8 * (4 - bytes + i));
	return static_cast<float>(static_cast<int>(bits) * (1.0 / 2147483648.0));
}
