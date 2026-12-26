// Between the game's mixer and the sound device (P0201). No Windows calls, no locks and no allocation: neither thread
// ever waits for the other here.
//
// XAudio2 was given up to six blocks ahead, 32 ms, whatever the device. Here two wait, 10.7 ms: one being played and
// one ready. If the mixer turns out not to keep up with that (a gap in the sound), one more is allowed for as long as
// this device is open, up to the original's six.
#ifdef T6_STORE
#include "sound/sound_output.h"
#ifdef __AVX2__
#include <immintrin.h>
#endif

namespace {

enum
{
	FRAMES = 16 * SOUND_BLOCK,  // room for what waits, what the filter still needs, and to spare
	ROOM = FRAMES - 2 * SOUND_BLOCK,
	RAMP = 128,         // frames over which sound comes back after a gap
	HITCH = 2400,       // frames, 50 ms: a longer gap is the game standing still, which no queue would have helped
	OUT_CHANNELS = 32,
};

float s_frames[FRAMES][SOUND_CHANNELS];
volatile unsigned int s_written;  // frames, counting on for good: the mixer's thread's
volatile unsigned int s_read;     // the device's thread's, as all below but s_wanted
volatile unsigned int s_wanted;
double s_fraction;
double s_step;  // 48 kHz frames to one of the device's
SincFilter s_filter;
int s_blocks = SOUND_BLOCKS_LEAST;  // how many may wait
int s_gap;       // frames since the mixer was late; -1: there was no sound before it
float s_level;   // 0 after a gap, 1 when the sound is all back
float s_last[SOUND_CHANNELS];
float s_gains[OUT_CHANNELS][SOUND_CHANNELS];
#ifdef __AVX2__
alignas(32) float s_mix[SOUND_CHANNELS][8];  // one vector of output gains per source
#endif
bool s_straight;  // the device takes the channels as they are

inline unsigned int Load(const volatile unsigned int &value)
{
	return __atomic_load_n(&value, __ATOMIC_ACQUIRE);
}

inline void Store(volatile unsigned int &value, unsigned int to)
{
	__atomic_store_n(&value, to, __ATOMIC_RELEASE);
}

// XAudio2's own shares for 5.1 sound on fewer or more speakers, by the device's channels (read out of it: FAudio's
// src/matrix_defaults.inl); for eight, the ones the game gave it, which play the back speakers at the sides too.
const float s_shares[8][8][SOUND_CHANNELS] = {
	{{1 / 6.0f, 1 / 6.0f, 1 / 6.0f, 1 / 6.0f, 1 / 6.0f, 1 / 6.0f}},
	{{0.294545442f, 0, 0.208181813f, 0.090909094f, 0.251818180f, 0.154545456f},
     {0, 0.294545442f, 0.208181813f, 0.090909094f, 0.154545456f, 0.251818180f}},
	{{0.324f, 0, 0.229f, 0, 0.277f, 0.170f}, {0, 0.324f, 0.229f, 0, 0.170f, 0.277f}, {0, 0, 0, 1, 0, 0}},
	{{0.558095276f, 0, 0.394285709f, 0.047619049f, 0, 0},
     {0, 0.558095276f, 0.394285709f, 0.047619049f, 0, 0},
     {0, 0, 0, 0.047619049f, 0.558095276f, 0},
     {0, 0, 0, 0.047619049f, 0, 0.558095276f}},
	{{0.586f, 0, 0.414f, 0, 0, 0},
     {0, 0.586f, 0.414f, 0, 0, 0},
     {0, 0, 0, 1, 0, 0},
     {0, 0, 0, 0, 0.586f, 0},
     {0, 0, 0, 0, 0, 0.586f}},
	{{1, 0, 0, 0, 0, 0}, {0, 1, 0, 0, 0, 0}, {0, 0, 1, 0, 0, 0}, {0, 0, 0, 1, 0, 0}, {0, 0, 0, 0, 1, 0}, {0, 0, 0, 0, 0, 1}},
	{{0.94f, 0, 0, 0, 0, 0},
     {0, 0.94f, 0, 0, 0, 0},
     {0, 0, 0.94f, 0, 0, 0},
     {0, 0, 0, 1, 0, 0},
     {0, 0, 0, 0, 0.5f, 0.5f},
     {0, 0, 0, 0, 0.796f, 0},
     {0, 0, 0, 0, 0, 0.796f}},
	{{1, 0, 0, 0, 0, 0},
     {0, 1, 0, 0, 0, 0},
     {0, 0, 1, 0, 0, 0},
     {0, 0, 0, 1, 0, 0},
     {0, 0, 0, 0, 1, 0},
     {0, 0, 0, 0, 0, 1},
     {0, 0, 0, 0, 1, 0},
     {0, 0, 0, 0, 0, 1}},
};

void Advance(unsigned int to)
{
	const unsigned int from = s_read;
	Store(s_read, to);
	const int played = static_cast<int>(to / SOUND_BLOCK - from / SOUND_BLOCK) & (0xFFFFFFFFu / SOUND_BLOCK);
	if (played > 0)
		SoundOutput_GiveBack(played);
}

void Next(float *frame)
{
	const unsigned int read = s_read;
	if (s_step == 1.0)
	{
		__builtin_memcpy(frame, s_frames[read % FRAMES], sizeof(s_frames[0]));
		Advance(read + 1);
		return;
	}
#ifdef __AVX2__
	// Keep tap order identical to SincFilter::At. Each lane accumulates one
	// channel. Masked loads never read the next frame (or past the ring).
	static_assert(SOUND_CHANNELS == 6, "5.1 mixer");
	const __m256i channels = _mm256_setr_epi32(-1, -1, -1, -1, -1, -1, 0, 0);
	const double place = s_fraction * SINC_PHASES;
	const int phase = static_cast<int>(place);
	const float between = static_cast<float>(place - phase);
	const float *a = s_filter.taps[phase], *b = s_filter.taps[phase + 1];
	__m256 sum = _mm256_setzero_ps();
	for (int tap = 0; tap < SINC_TAPS; ++tap)
	{
		const float *from = s_frames[(read + tap - (SINC_TAPS / 2 - 1)) % FRAMES];
		const float gain = a[tap] + between * (b[tap] - a[tap]);
		sum = _mm256_add_ps(sum, _mm256_mul_ps(_mm256_maskload_ps(from, channels), _mm256_set1_ps(gain)));
	}
	__builtin_memcpy(frame, &sum, SOUND_CHANNELS * sizeof(float));
#else
	float around[SOUND_CHANNELS][SINC_TAPS];
	for (int tap = 0; tap < SINC_TAPS; ++tap)
	{
		const float *const from = s_frames[(read + tap - (SINC_TAPS / 2 - 1)) % FRAMES];
		for (int channel = 0; channel < SOUND_CHANNELS; ++channel)
			around[channel][tap] = from[channel];
	}
	for (int channel = 0; channel < SOUND_CHANNELS; ++channel)
		frame[channel] = s_filter.At(around[channel], s_fraction);
#endif
	s_fraction += s_step;
	const int whole = static_cast<int>(s_fraction);
	s_fraction -= whole;
	Advance(read + whole);
}

#ifdef __AVX2__
inline __m256 MixSpeakers(const float *frame)
{
	__m256 mixed = _mm256_setzero_ps();
	for (int from = 0; from < SOUND_CHANNELS; ++from)
		mixed = _mm256_add_ps(mixed, _mm256_mul_ps(_mm256_set1_ps(frame[from]), _mm256_load_ps(s_mix[from])));
	return mixed;
}

// AudioPut truncates a double-precision product, then keeps the high
// bytes. In particular, +1 maps to INT_MAX, which rounds up in float.
template<int bytes>
inline void PutPCM(unsigned char *dst, __m128 samples, int count)
{
	const __m128 clipped = _mm_min_ps(_mm_set1_ps(1.0f), _mm_max_ps(_mm_set1_ps(-1.0f), samples));
	const __m256d scaled = _mm256_mul_pd(_mm256_cvtps_pd(clipped), _mm256_set1_pd(2147483647.0));
	__m128i codes = _mm256_cvttpd_epi32(scaled);
	if constexpr (bytes == 2)
		codes = _mm_packs_epi32(_mm_srai_epi32(codes, 16), _mm_setzero_si128());
	if constexpr (bytes == 3)
		codes = _mm_shuffle_epi8(codes, _mm_setr_epi8(1, 2, 3, 5, 6, 7, 9, 10, 11, 13, 14, 15, -1, -1, -1, -1));
	// No stores outside the device buffer, even for packed 24-bit stereo.
	switch (count)
	{
	case 1: __builtin_memcpy(dst, &codes, bytes); break;
	case 2: __builtin_memcpy(dst, &codes, 2 * bytes); break;
	case 3: __builtin_memcpy(dst, &codes, 3 * bytes); break;
	case 4: __builtin_memcpy(dst, &codes, 4 * bytes); break;
	}
}

template<int bytes>
inline void PutPCMFrame(unsigned char *dst, __m256 mixed, int channels)
{
	PutPCM<bytes>(dst, _mm256_castps256_ps128(mixed), channels < 4 ? channels : 4);
	if (channels > 4)
		PutPCM<bytes>(dst + 4 * bytes, _mm256_extractf128_ps(mixed, 1), channels - 4);
}
#endif

// The mixer is back after a gap
void EndGap()
{
	if (s_gap > 0 && s_gap < HITCH && s_blocks < SOUND_BLOCKS_MOST)
	{
		++s_blocks;
		SoundOutput_GiveBack(1);
	}
	s_gap = 0;
}

}  // namespace

void SoundQueue_Submit(const float *block)
{
	const unsigned int written = s_written;
	if (static_cast<int>(written - Load(s_read)) > ROOM - SOUND_BLOCK)
	{
		SoundOutput_GiveBack(1);  // can't be: the mixer counts what waits. It must not lose count either
		return;
	}
	memcpy(s_frames[written % FRAMES], block, SOUND_BLOCK * sizeof(s_frames[0]));  // whole blocks: it never wraps
	Store(s_written, written + SOUND_BLOCK);
	if (__atomic_exchange_n(&s_wanted, 0u, __ATOMIC_ACQ_REL))
		SoundOutput_Submitted();
}

void SoundQueue_Reset()
{
	memset(s_frames, 0, sizeof(s_frames));
	s_written = s_read = s_wanted = 0;
	s_blocks = SOUND_BLOCKS_LEAST;
}

void SoundQueue_Open(const AudioDevice *device)
{
	s_filter.Make(SOUND_RATE, device->rate);
	s_step = static_cast<double>(SOUND_RATE) / device->rate;
	s_fraction = 0.0;
	s_gap = -1;
	s_level = 0.0f;
	if (s_blocks != SOUND_BLOCKS_LEAST)  // another device, another try
		SoundOutput_GiveBack(SOUND_BLOCKS_LEAST - s_blocks);
	s_blocks = SOUND_BLOCKS_LEAST;
	memset(s_last, 0, sizeof(s_last));
	memset(s_gains, 0, sizeof(s_gains));
	const int channels = device->channels < 8 ? device->channels : 8;
	memcpy(s_gains, s_shares[channels - 1], channels * sizeof(s_gains[0]));
	s_straight = device->channels == SOUND_CHANNELS;
#ifdef __AVX2__
	for (int from = 0; from < SOUND_CHANNELS; ++from)
		for (int to = 0; to < 8; ++to)
			s_mix[from][to] = s_gains[to][from];
#endif
}

int SoundQueue_Ready()
{
	const int waiting = static_cast<int>(Load(s_written) - s_read);
	if (s_step == 1.0)
		return waiting;
	const double usable = waiting - SINC_TAPS / 2 - s_fraction;  // the filter looks ahead
	return usable <= 0.0 ? 0 : static_cast<int>(usable / s_step);
}

void SoundQueue_Render(void *out, int frames, int missing, const AudioDevice *device)
{
	unsigned char *at = static_cast<unsigned char *>(out);
	const int bytes = AudioSampleBytes(device->format);
	if (frames > 0)
		EndGap();
	for (int i = 0; i < frames + missing; ++i)
	{
		float frame[SOUND_CHANNELS];
		if (i < frames)
		{
			Next(frame);
			if (s_level < 1.0f)
			{
				s_level = s_level + 1.0f / RAMP > 1.0f ? 1.0f : s_level + 1.0f / RAMP;
				for (float &value : frame)
					value *= s_level;
			}
			__builtin_memcpy(s_last, frame, sizeof(s_last));
		}
		else  // the last sound dies away rather than breaking off
		{
			for (int channel = 0; channel < SOUND_CHANNELS; ++channel)
				frame[channel] = s_last[channel] = fabsf(s_last[channel]) < 1e-5f ? 0.0f : s_last[channel] * 0.96f;
			s_level = 0.0f;
			if (s_gap >= 0 && s_gap < HITCH)
				++s_gap;
		}
#ifdef __AVX2__
		// Float devices take the unclipped mix. Keep the six source adds in
		// order, including zero weights, and write only the active channels.
		if (device->format == AUDIO_FORMAT_FLOAT && device->channels <= 8)
		{
			if (s_straight)
				__builtin_memcpy(at, frame, sizeof(frame));
			else
			{
				const __m256 mixed = MixSpeakers(frame);
				if (device->channels == 2)
					__builtin_memcpy(at, &mixed, 8);
				else if (device->channels == 8)
					__builtin_memcpy(at, &mixed, 32);
				else
					__builtin_memcpy(at, &mixed, device->channels * sizeof(float));
			}
			at += device->channels * sizeof(float);
			continue;
		}
		if (device->channels <= 8)
		{
			const __m256 mixed = s_straight
				? _mm256_maskload_ps(frame, _mm256_setr_epi32(-1, -1, -1, -1, -1, -1, 0, 0))
				: MixSpeakers(frame);
			if (bytes == 2)
				PutPCMFrame<2>(at, mixed, device->channels);
			else if (bytes == 3)
				PutPCMFrame<3>(at, mixed, device->channels);
			else
				PutPCMFrame<4>(at, mixed, device->channels);
			at += device->channels * bytes;
			continue;
		}
#endif
		for (int channel = 0; channel < device->channels; ++channel, at += bytes)
		{
			float value = 0.0f;
			if (s_straight)
				value = frame[channel];
			else if (channel < OUT_CHANNELS)
				for (int from = 0; from < SOUND_CHANNELS; ++from)
					value += frame[from] * s_gains[channel][from];
			if (device->format != AUDIO_FORMAT_FLOAT)  // Windows' own limiter sees to what is louder than full scale
				value = value > 1.0f ? 1.0f : value < -1.0f ? -1.0f : value;
			AudioPut(at, device->format, value);
		}
	}
}

void SoundQueue_Skip(int frames)
{
	const int waiting = static_cast<int>(Load(s_written) - s_read);
	Advance(s_read + (frames < waiting ? frames : waiting));
}

void SoundQueue_WantMore()
{
	__atomic_store_n(&s_wanted, 1u, __ATOMIC_SEQ_CST);
}
#endif
