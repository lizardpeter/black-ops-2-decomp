// groupvoice/record.cpp, Store build, enhanced: the microphone's samples, muted by winvoice_mic_mute (P0055).
//
// The server's Record_QueueAudioDataForEncoding (0068BDA0) with, in the Store, a copy of every block fed to a
// running WebM stream's audio first, and Voice_SendVoiceData, IN_IsTalkKeyHeld, CL_VoiceTransmit, Encode_GetFrameSize,
// Encode_Sample and Client_SendVoiceData inlined (without their warnings). Here the samples are 48 kHz and the codec Opus
// (P0102), and a frame is sent as soon as it is encoded (P0103).
#define T6_SOURCE "groupvoice/record.cpp"
#ifdef T6_STORE
#include "client/client.h"
#include "groupvoice/dsound_voice.h"
#include "groupvoice/voice_codec.h"
#include "qcommon/qcommon.h"
#include "t6_static.h"
#include "universal/dvar.h"
#include "win32/win_shared.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

struct ClientVoicePacket_s
{
	unsigned char data[256];
	int dataSize;
};
static_assert(sizeof(ClientVoicePacket_s) == 0x104, "ClientVoicePacket_s");

// The local client's outgoing voice (server voiceCommunication_t, as far as it is used here)
struct voiceCommunication_t
{
	ClientVoicePacket_s voicePackets[10];
	int voicePacketCount;
	int voicePacketLastTransmit;
};
static_assert(offsetof(voiceCommunication_t, voicePacketCount) == 0xA28, "voiceCommunication_t");

// A running WebM stream, as far as the voice reaches it (names made up): readers hold the stream while the writer's
// flag is clear; the microphone's audio goes to the stream's audio track at +0x10F4B0
struct WebMStream
{
	unsigned char unknown0[0x10F4B0];
	unsigned char audio[0x113FC8 - 0x10F4B0];
	volatile int writing;
	volatile long readers;
};
static_assert(offsetof(WebMStream, writing) == 0x113FC8 && offsetof(WebMStream, readers) == 0x113FCC, "WebMStream");

T6_GLOBAL voiceCommunication_t cl_voiceCommunication[1];
T6_GLOBAL const dvar_t *const cl_voice;
T6_GLOBAL const dvar_t *const sv_voiceQuality;
T6_GLOBAL float voice_current_voicelevel;  // the last block's average level, for the voice meter
T6_GLOBAL float voice_current_scaler;      // winvoice_mic_scaler's value, kept by Voice_GetLocalVoiceData
T6_GLOBAL int g_encoder_quality;
T6_GLOBAL int samples_in_partial_audio_buffer;
extern kbutton_t playersKb[1][NUM_BUTTONS] __asm__("t6s@client/cl_input.cpp@@playersKb");
extern WebMStream *store_webmStream;  // 1441FC9E0 (names made up): the running stream, if any
extern int store_webmStreamState;     // 1441FC948: 2 while it streams
extern void *store_webmHeap;          // 1421E1F30: the heap the stream's threads allocate from
T6_GLOBAL T6_THREAD void *webm_threadHeap;  // TLS +0x40 (name made up)

T6_GLOBAL const dvar_t *winvoice_mic_mute;
bool Dvar_GetBool(const dvar_t *dvar);

void CL_VoiceTransmit(LocalClientNum_t localClientNum);
void CL_WriteVoicePacket(LocalClientNum_t localClientNum);
// name made up: queues 16-bit mono samples on the stream's audio track
void WebM_Stream_QueueVoiceAudio(unsigned char *audio, const short *samples, unsigned int count);
// Dvar_GetInt, inlined: an integer, a bool, a float truncated or a string read with atoi
static int Record_DvarInt(const dvar_t *dvar)
{
	if (dvar == nullptr)
		return 0;
	if (dvar->type == 6 || dvar->type == 7)
		return dvar->current.integer;
	if (dvar->type == 1)
		return dvar->current.enabled;
	if (dvar->type == 2)
		return static_cast<int>(dvar->current.value);
	return atoi(dvar->current.string);
}

namespace {

// The samples of an unfinished frame. Not in the exe's partial_audio_buffer: that has room for the original's frames,
// not Opus's 960 samples. In Zombies the exe's next variables begin 704 samples in, a dvar pointer among them, and
// talking there could crash the game (P0102, until December 2026).
short s_partialFrame[VOICE_FRAME_SAMPLES];

enum
{
	// CL_WriteVoicePacket builds its message in 0x4EC bytes and cuts off what doesn't fit; its header takes 8, and
	// each packet a byte more than its size
	MESSAGE_BYTES = 1200,
	MESSAGE_PACKETS = 10,

	WEBM_RATIO = 3,  // the stream's audio track is 16 kHz
	WEBM_BLOCK = 0x800,
	FILTER_TAPS = 60,
};

// Low-pass at 7 kHz for the 3:1 step down to 16 kHz: 48 dB or more down from 9 kHz (a Kaiser-windowed sinc, summing to
// 32768)
const short s_filter[FILTER_TAPS] = {
	12, 16, 2, -28, -49, -28, 36, 99, 93, -10, -149, -202, -81, 165, 347,
	268, -92, -493, -572, -145, 571, 1014, 667, -462, -1660, -1829, -189, 3086, 6779, 9218,
	9218, 6779, 3086, -189, -1829, -1660, -462, 667, 1014, 571, -145, -572, -493, -92, 268,
	347, 165, -81, -202, -149, -10, 93, 99, 36, -28, -49, -28, 2, 16, 12,
};

short s_filterPast[FILTER_TAPS - 1];  // the last samples of the block before
int s_filterPhase;                    // how many samples of the next block come before the next one kept

void WebM_FeedVoice(const short *samples, int count)
{
	short out[WEBM_BLOCK];
	int made = 0;
	int at = s_filterPhase;
	for (; at < count; at += WEBM_RATIO)
	{
		int sum = 1 << 14;
		for (int tap = 0; tap < FILTER_TAPS; ++tap)
		{
			const int from = at - tap;
			sum += s_filter[tap] * (from >= 0 ? samples[from] : s_filterPast[FILTER_TAPS - 1 + from]);
		}
		sum >>= 15;
		out[made++] = static_cast<short>(sum > 32767 ? 32767 : sum < -32768 ? -32768 : sum);
		if (made == WEBM_BLOCK)
		{
			WebM_Stream_QueueVoiceAudio(store_webmStream->audio, out, made);
			made = 0;
		}
	}
	s_filterPhase = at - count;
	if (made)
		WebM_Stream_QueueVoiceAudio(store_webmStream->audio, out, made);
	short past[FILTER_TAPS - 1];
	for (int i = 0; i < FILTER_TAPS - 1; ++i)
	{
		const int from = count - (FILTER_TAPS - 1) + i;
		past[i] = from >= 0 ? samples[from] : s_filterPast[FILTER_TAPS - 1 + from];
	}
	memcpy(s_filterPast, past, sizeof(past));
}

void SendQueued()
{
	voiceCommunication_t &voiceOut = cl_voiceCommunication[0];
	if (voiceOut.voicePacketCount <= 0)
		return;
	CL_WriteVoicePacket(LOCAL_CLIENT_0);
	voiceOut.voicePacketCount = 0;
	voiceOut.voicePacketLastTransmit = Sys_Milliseconds();
}

}  // namespace

// 0068BDA0  groupvoice/record.cpp:52 (Store MP 14034C1B0, ZM 14034C960, the capture callback)
// Scales the block by voice_current_scaler and takes its average level; hands it to a running WebM stream; then, with
// cl_voice on and the talk key held, encodes it a frame at a time (a frame's worth of samples left over waits in
// s_partialFrame for the next block) and sends the packets. Not held, any packets still queued are sent. Returns
// the bytes encoded.
// Enhanced: P0055 (B0029), winvoice_mic_mute mutes the microphone here, in the game's own capture. The original mute
// set the Windows recording devices' mute state, which P0001 (no device changes) leaves alone, so nothing muted the
// Store build. Muted, a block is treated as silence the player isn't sending: its level reads 0, it isn't fed to a
// WebM stream, and it is as if the talk key were up. P0056 (B0012): a scaled sample is clipped to the 16-bit range
// instead of wrapping, so a gain above 1 (winvoice_mic_scaler allows up to 1.5 here) no longer turns loud samples into
// their opposite sign. P0102: Opus. P0103 (B0195): the original held packets back for 200 ms or 10 of them; here they
// go out with the block they were in. What was left over when the key came up isn't put before the next words.
int Record_QueueAudioDataForEncoding(audioSample_t *sample)
{
	const bool muted = winvoice_mic_mute != nullptr && Dvar_GetBool(winvoice_mic_mute);
	const int length = sample->lengthInSamples;
	short *const samples = reinterpret_cast<short *>(sample->buffer);
	voice_current_voicelevel = 0.0f;
	if (sample->bytesPerSample != 2 || length <= 0)
		return 0;
	float level = 0.0f;
	for (int i = 0; i < length; ++i)
	{
		int scaled = static_cast<int>(static_cast<float>(samples[i]) * voice_current_scaler);
		if (scaled > 32767)
			scaled = 32767;
		else if (scaled < -32768)
			scaled = -32768;
		samples[i] = static_cast<short>(scaled);
		level += static_cast<float>(scaled < 0 ? -scaled : scaled);
	}
	if (!muted)
		voice_current_voicelevel = level / static_cast<float>(length);

	// the block, to a running WebM stream's audio
	WebMStream *const stream = store_webmStream;
	webm_threadHeap = store_webmHeap;
	if (stream != nullptr && store_webmStreamState == 2 && !muted)
	{
		for (;;)
		{
			if (stream->writing == 0)
			{
				if (InterlockedIncrement(&stream->readers) == 1 && stream->writing == 0)
					break;
				InterlockedDecrement(&stream->readers);
			}
			Sleep(0);
		}
		WebM_FeedVoice(samples, length);
		InterlockedDecrement(&store_webmStream->readers);
	}

	// Voice_SendVoiceData
	const dvar_t *voice = cl_voice;
	if (voice == nullptr)
		return 0;
	if (voice->type == 1 ? !voice->current.enabled : atoi(voice->current.string) == 0)
		return 0;
	// IN_IsTalkKeyHeld
	if (!playersKb[0][KB_TALK].active || muted)
	{
		samples_in_partial_audio_buffer = 0;
		if (cl_voiceCommunication[0].voicePacketCount != 0)
			CL_VoiceTransmit(LOCAL_CLIENT_0);
		return 0;
	}

	const int quality = Record_DvarInt(sv_voiceQuality);
	if (quality != g_encoder_quality)
	{
		g_encoder_quality = quality;
		VoiceCodec_SetQuality(quality);
	}

	voiceCommunication_t &voiceOut = cl_voiceCommunication[0];
	int total = 0;
	int queued = 0;  // bytes of the message so far
	int partial = samples_in_partial_audio_buffer;
	for (int offset = 0; offset < length;)
	{
		int copied = VOICE_FRAME_SAMPLES - partial;
		if (copied > length - offset)
			copied = length - offset;
		memcpy(s_partialFrame + partial, samples + offset, copied * sizeof(short));
		offset += copied;
		partial += copied;
		if (partial < VOICE_FRAME_SAMPLES)
			break;
		partial = 0;
		unsigned char packet[VOICE_MAX_PACKET];
		const int encoded = VoiceCodec_Encode(s_partialFrame, packet, sizeof(packet));
		if (encoded <= 0)
			continue;
		if (queued + encoded + 1 > MESSAGE_BYTES || voiceOut.voicePacketCount >= MESSAGE_PACKETS)
		{
			SendQueued();
			queued = 0;
		}
		ClientVoicePacket_s &next = voiceOut.voicePackets[voiceOut.voicePacketCount++];
		memcpy(next.data, packet, encoded);
		next.dataSize = encoded;
		queued += encoded + 1;
		total += encoded;
	}
	samples_in_partial_audio_buffer = partial;
	SendQueued();
	return total;
}
#endif
