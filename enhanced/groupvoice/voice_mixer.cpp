// Voice chat's mixer (P0193): from the players' decoded frames to the sound device, and from the microphone to the
// encoder. No Windows calls, no locks and no allocation: the audio threads must never wait for the game's.
//
// Each queue has one writer and one reader, which only ever move their own count. The counts run on for good (they
// wrap at 2^32); a sample's place is its count modulo the queue's size.
#ifdef T6_STORE
#include "groupvoice/voice_stream.h"

#include <math.h>
#include <string.h>

namespace {

enum
{
	QUEUE = 1 << 16,  // samples: 1.4 s

	// How much of a player's sound waits to be played (P0103)
	START = 80 * VOICE_PER_MS,   // playing starts, and what is aimed for
	LOW = 20 * VOICE_PER_MS,     // play slower below this
	SETTLED = START - VOICE_FRAME_SAMPLES,  // until this: what waits rises and falls by a frame as frames come in
	HIGH = 160 * VOICE_PER_MS,   // and faster above this
	MOST = 400 * VOICE_PER_MS,   // sound that would wait longer is dropped (after a hitch, say)

	TAPS = 64,
	PHASES = 256,
	BLOCK = 256,
};

inline unsigned int Load(const volatile unsigned int &value)
{
	return __atomic_load_n(&value, __ATOMIC_ACQUIRE);
}

inline void Store(volatile unsigned int &value, unsigned int to)
{
	__atomic_store_n(&value, to, __ATOMIC_RELEASE);
}

// A windowed sinc between the samples of a sound, for reading it at any speed
struct Filter
{
	float taps[PHASES + 1][TAPS];
	int rateIn, rateOut;

	void Make(int in, int out)
	{
		if (in == rateIn && out == rateOut)
			return;
		rateIn = in;
		rateOut = out;
		const double pi = 3.14159265358979323846;
		const double cutoff = 0.92 * (out < in ? static_cast<double>(out) / in : 1.0);
		for (int phase = 0; phase <= PHASES; ++phase)
		{
			double sum = 0.0;
			double made[TAPS];
			for (int tap = 0; tap < TAPS; ++tap)
			{
				const double x = tap - (TAPS / 2 - 1) - static_cast<double>(phase) / PHASES;
				const double sinc = x == 0.0 ? cutoff : sin(pi * cutoff * x) / (pi * x);
				const double at = x / (TAPS / 2);
				const double window = at <= -1.0 || at >= 1.0 ? 0.0 : 0.42 + 0.5 * cos(pi * at) + 0.08 * cos(2 * pi * at);
				made[tap] = sinc * window;
				sum += made[tap];
			}
			for (int tap = 0; tap < TAPS; ++tap)
				taps[phase][tap] = static_cast<float>(made[tap] / sum);
		}
	}

	// `samples`: TAPS of them, the one at or before the wanted time at TAPS / 2 - 1
	float At(const float *samples, double fraction) const
	{
		const double place = fraction * PHASES;
		const int phase = static_cast<int>(place);
		const float between = static_cast<float>(place - phase);
		const float *const a = taps[phase], *const b = taps[phase + 1];
		float sum = 0.0f;
		for (int tap = 0; tap < TAPS; ++tap)
			sum += samples[tap] * (a[tap] + between * (b[tap] - a[tap]));
		return sum;
	}
};

enum Pace
{
	PACE_NORMAL,
	PACE_SLOWER,
	PACE_FASTER,
};

struct Talker
{
	short queue[QUEUE];
	volatile unsigned int written;  // the game's
	volatile unsigned int dropTo;   // the game's: what came before this isn't played
	volatile unsigned int read;     // the audio thread's, as all below
	volatile unsigned int playing;
	unsigned int start;  // where this stretch of sound began: what the queue holds before it is older
	unsigned int seen;   // `written` when it last changed, and how long ago that was
	int quiet;
	double fraction;
	Pace pace;
	volatile float gain;
};

Talker s_talkers[VOICE_TALKERS];
Filter s_playFilter;

short s_micQueue[QUEUE];
volatile unsigned int s_micWritten, s_micRead;
Filter s_micFilter;
float s_micPast[TAPS + BLOCK];  // what the filter still needs of the blocks before, and the block
int s_micHeld;
double s_micFraction;

float Sample(const Talker &talker, unsigned int at, unsigned int written)
{
	if (static_cast<int>(at - talker.start) < 0 || static_cast<int>(written - at) <= 0)
		return 0.0f;
	return talker.queue[at % QUEUE] * (1.0f / 32768.0f);
}

void RenderTalker(Talker &talker, float *mix, int frames, int rate)
{
	const unsigned int written = Load(talker.written);
	const unsigned int dropTo = Load(talker.dropTo);
	unsigned int read = talker.read;
	if (static_cast<int>(dropTo - read) > 0)
	{
		read = dropTo;
		Store(talker.playing, 0);
	}
	int waiting = static_cast<int>(written - read);
	if (written != talker.seen)
	{
		talker.seen = written;
		talker.quiet = 0;
	}
	else if (talker.quiet < VOICE_SAMPLE_RATE)
		talker.quiet += static_cast<int>(static_cast<long long>(frames) * VOICE_SAMPLE_RATE / rate);
	if (!talker.playing)
	{
		// a word shorter than START plays once no more has come for as long
		if (waiting < START && (waiting <= 0 || talker.quiet < START))
		{
			Store(talker.read, read);
			return;
		}
		Store(talker.playing, 1);
		talker.start = read;
		talker.fraction = 0.0;
		talker.pace = PACE_NORMAL;
	}

	// a little faster or slower until what waits is back at what is aimed for
	if (waiting < LOW)
		talker.pace = PACE_SLOWER;
	else if (waiting > HIGH)
		talker.pace = PACE_FASTER;
	else if ((talker.pace == PACE_FASTER && waiting <= START) || (talker.pace == PACE_SLOWER && waiting >= SETTLED))
		talker.pace = PACE_NORMAL;
	const double pace = talker.pace == PACE_FASTER ? 1.02 : talker.pace == PACE_SLOWER ? 0.99 : 1.0;
	const double step = pace * VOICE_SAMPLE_RATE / rate;
	const float gain = talker.gain;
	for (int i = 0; i < frames; ++i)
	{
		if (static_cast<int>(written - read) <= 0)  // all played: the next sound starts over
		{
			read = written;
			Store(talker.playing, 0);
			break;
		}
		if (step == 1.0 && talker.fraction == 0.0)
			mix[i] += gain * Sample(talker, read, written);
		else
		{
			float around[TAPS];
			for (int tap = 0; tap < TAPS; ++tap)
				around[tap] = Sample(talker, read + tap - (TAPS / 2 - 1), written);
			mix[i] += gain * s_playFilter.At(around, talker.fraction);
		}
		talker.fraction += step;
		const int whole = static_cast<int>(talker.fraction);
		talker.fraction -= whole;
		read += whole;
	}
	Store(talker.read, read);
}

int SampleBytes(VoiceDeviceFormat format)
{
	return format == VOICE_FORMAT_INT16 ? 2 : format == VOICE_FORMAT_INT24 ? 3 : 4;
}

void Put(unsigned char *out, VoiceDeviceFormat format, float value)
{
	if (format == VOICE_FORMAT_FLOAT)
	{
		memcpy(out, &value, sizeof(value));
		return;
	}
	const double scaled = value * 2147483647.0;
	const int whole = static_cast<int>(scaled);
	const int bytes = SampleBytes(format);
	const unsigned int bits = static_cast<unsigned int>(whole);
	for (int i = 0; i < bytes; ++i)
		out[i] = static_cast<unsigned char>(bits >> (8 * (4 - bytes + i)));
}

float Get(const unsigned char *in, VoiceDeviceFormat format)
{
	if (format == VOICE_FORMAT_FLOAT)
	{
		float value;
		memcpy(&value, in, sizeof(value));
		return value;
	}
	const int bytes = SampleBytes(format);
	unsigned int bits = 0;
	for (int i = 0; i < bytes; ++i)
		bits |= static_cast<unsigned int>(in[i]) << (8 * (4 - bytes + i));
	return static_cast<float>(static_cast<int>(bits) * (1.0 / 2147483648.0));
}

void MicStore(float value)
{
	const unsigned int written = s_micWritten;
	if (written - Load(s_micRead) >= QUEUE)
		return;  // the game hasn't looked for over a second
	const float scaled = value * 32768.0f;
	s_micQueue[written % QUEUE] = static_cast<short>(scaled >= 32767.0f  ? 32767
	                                                 : scaled <= -32768.0f ? -32768
	                                                 : static_cast<int>(scaled + (scaled < 0.0f ? -0.5f : 0.5f)));
	Store(s_micWritten, written + 1);
}

}  // namespace

bool VoiceMixer_Write(int index, const short *samples, int count)
{
	Talker &talker = s_talkers[index];
	const unsigned int written = talker.written;
	unsigned int from = Load(talker.read);
	if (static_cast<int>(talker.dropTo - from) > 0)
		from = talker.dropTo;
	if (count <= 0 || static_cast<int>(written - from) + count > MOST)
		return false;
	for (int i = 0; i < count; ++i)
		talker.queue[(written + i) % QUEUE] = samples[i];
	Store(talker.written, written + count);
	return true;
}

void VoiceMixer_SetVolume(int index, int hundredthsOfDecibel)
{
	s_talkers[index].gain = hundredthsOfDecibel <= -10000 ? 0.0f
	                                                     : static_cast<float>(pow(10.0, hundredthsOfDecibel / 2000.0));
}

void VoiceMixer_StopTalker(int index)
{
	Talker &talker = s_talkers[index];
	Store(talker.dropTo, talker.written);
}

bool VoiceMixer_IsPlaying(int index)
{
	return Load(s_talkers[index].playing) != 0;
}

void VoiceMixer_Open(int rate)
{
	s_playFilter.Make(VOICE_SAMPLE_RATE, rate);
	for (Talker &talker : s_talkers)  // what came while there was no device is old by now
	{
		Store(talker.read, Load(talker.written));
		Store(talker.playing, 0);
	}
}

void VoiceMixer_Render(void *out, int frames, const VoiceDevice *device)
{
	unsigned char *at = static_cast<unsigned char *>(out);
	const int bytes = SampleBytes(device->format);
	while (frames > 0)
	{
		const int count = frames < BLOCK ? frames : BLOCK;
		float mix[BLOCK] = {};
		for (Talker &talker : s_talkers)
			RenderTalker(talker, mix, count, device->rate);
		for (int i = 0; i < count; ++i)
		{
			const float value = mix[i] > 1.0f ? 1.0f : mix[i] < -1.0f ? -1.0f : mix[i];
			// the front two speakers
			for (int channel = 0; channel < device->channels; ++channel, at += bytes)
				Put(at, device->format, channel < 2 ? value : 0.0f);
		}
		frames -= count;
	}
}

void VoiceMic_Open(int rate)
{
	s_micFilter.Make(rate, VOICE_SAMPLE_RATE);
	memset(s_micPast, 0, sizeof(s_micPast));
	s_micHeld = TAPS / 2 - 1;
	s_micFraction = 0.0;
}

void VoiceMic_Capture(const void *in, int frames, const VoiceDevice *device)
{
	const unsigned char *at = static_cast<const unsigned char *>(in);
	const int bytes = SampleBytes(device->format);
	const double step = static_cast<double>(device->rate) / VOICE_SAMPLE_RATE;
	while (frames > 0)
	{
		const int count = frames < BLOCK ? frames : BLOCK;
		frames -= count;
		float block[BLOCK] = {};
		for (int i = 0; at && i < count; ++i)
		{
			float sum = 0.0f;
			for (int channel = 0; channel < device->channels; ++channel, at += bytes)
				sum += Get(at, device->format);
			block[i] = sum / device->channels;
		}
		if (device->rate == VOICE_SAMPLE_RATE)
		{
			for (int i = 0; i < count; ++i)
				MicStore(block[i]);
			continue;
		}
		memcpy(s_micPast + s_micHeld, block, count * sizeof(float));
		s_micHeld += count;
		int from = 0;
		while (from + TAPS <= s_micHeld)
		{
			MicStore(s_micFilter.At(s_micPast + from, s_micFraction));
			s_micFraction += step;
			const int whole = static_cast<int>(s_micFraction);
			s_micFraction -= whole;
			from += whole;
		}
		s_micHeld -= from;
		memmove(s_micPast, s_micPast + from, s_micHeld * sizeof(float));
	}
}

int VoiceMic_Read(short *samples, int most)
{
	const unsigned int read = s_micRead;
	int count = static_cast<int>(Load(s_micWritten) - read);
	if (count > most)
		count = most;
	for (int i = 0; i < count; ++i)
		samples[i] = s_micQueue[(read + i) % QUEUE];
	Store(s_micRead, read + count);
	return count;
}

void VoiceMic_Clear()
{
	Store(s_micRead, Load(s_micWritten));
}
#endif
