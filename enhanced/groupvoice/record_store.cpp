// groupvoice/record.cpp, Store build, enhanced: the microphone's samples, muted by winvoice_mic_mute (P0055).
//
// The server's Record_QueueAudioDataForEncoding (0068BDA0) with, in the Store, a copy of every block fed to a
// running WebM stream's audio first, and Voice_SendVoiceData, IN_IsTalkKeyHeld, CL_VoiceTransmit, Encode_GetFrameSize,
// Encode_Sample and Client_SendVoiceData inlined (without their warnings).
#define T6_SOURCE "groupvoice/record.cpp"
#ifdef T6_STORE
#include "client/client.h"
#include "qcommon/qcommon.h"
#include "t6_static.h"
#include "universal/dvar.h"
#include "win32/win_shared.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

// The capture callback's block (server audioSample_t, 0x20 bytes; the buffer pointer widens it here)
struct audioSample_t
{
	unsigned char *buffer;
	int lengthInBytes;
	int lengthInSamples;
	int bytesPerSample;
	int frequency;
	bool stereo;
	int channels;
	int sampleOffset;
};
static_assert(offsetof(audioSample_t, lengthInBytes) == 0x8 && offsetof(audioSample_t, bytesPerSample) == 0x10 &&
              offsetof(audioSample_t, sampleOffset) == 0x20 && sizeof(audioSample_t) == 0x28, "audioSample_t");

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

struct SpeexBits;

T6_GLOBAL voiceCommunication_t cl_voiceCommunication[1];
T6_GLOBAL const dvar_t *const cl_voice;
T6_GLOBAL const dvar_t *const sv_voiceQuality;
T6_GLOBAL float voice_current_voicelevel;  // the last block's average level, for the voice meter
T6_GLOBAL float voice_current_scaler;      // winvoice_mic_scaler's value, kept by Voice_GetLocalVoiceData
extern void *g_encoder __asm__("t6s@groupvoice/encode.cpp@@g_encoder");       // encode.cpp's statics
extern SpeexBits encodeBits __asm__("t6s@groupvoice/encode.cpp@@encodeBits");
T6_GLOBAL int g_encoder_quality;
T6_GLOBAL int g_frame_size;
T6_GLOBAL char enc_buffer[0x1000];
T6_GLOBAL int enc_buffer_pos;
T6_GLOBAL short partial_audio_buffer[0x1000];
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
int speex_encoder_ctl(void *state, int request, void *ptr);
void speex_bits_reset(SpeexBits *bits);
int speex_encode_int(void *state, short *in, SpeexBits *bits);
int speex_bits_write(SpeexBits *bits, char *bytes, int maxLength);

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

// 0068BDA0  groupvoice/record.cpp:52 (Store MP 14034C1B0, ZM 14034C960, the capture callback)
// Scales the block by voice_current_scaler and takes its average level; hands it to a running WebM stream; then, with
// cl_voice on and the talk key held, Speex-encodes it a frame at a time (a frame's worth of samples left over waits in
// partial_audio_buffer for the next block) and queues each frame as a voice packet, sent every 200 ms or 10 packets.
// Not held, the packets already queued are sent. Returns the bytes encoded.
// src: Store MP 14034C1B0, ZM 14034C960. Enhanced: P0055 (B0029), winvoice_mic_mute mutes the microphone here, in the
// game's own capture. The original mute set the Windows recording devices' mute state, which P0001 (no device changes)
// leaves alone, so nothing muted the Store build. Muted, a block is treated as silence the player isn't sending: its
// level reads 0, it isn't fed to a WebM stream, and it is encoded and queued as if the talk key were up (the packets
// already queued, from before the mute, are still sent). P0056 (B0012): a scaled sample is clipped to the 16-bit range
// instead of wrapping, so a gain above 1 (winvoice_mic_scaler allows up to 1.5 here) no longer turns loud samples into
// their opposite sign. Unmuted, and with no sample out of range, this is the original.
int Record_QueueAudioDataForEncoding(audioSample_t *sample)
{
	const bool muted = winvoice_mic_mute != nullptr && Dvar_GetBool(winvoice_mic_mute);
	short audio_buffer[4096];
	voice_current_voicelevel = 0.0f;
	if (sample->bytesPerSample == 2 && sample->lengthInSamples > 0)
	{
		float level;
		int i = 0;
		do
		{
			short *samples = reinterpret_cast<short *>(sample->buffer);
			int scaled = static_cast<int>(static_cast<float>(samples[i]) * voice_current_scaler);
			if (scaled > 32767)
				scaled = 32767;
			else if (scaled < -32768)
				scaled = -32768;
			samples[i] = static_cast<short>(scaled);
			const int value = reinterpret_cast<short *>(sample->buffer)[i];
			level = static_cast<float>(value < 0 ? -value : value) + voice_current_voicelevel;
			voice_current_voicelevel = level;
			++i;
		} while (i < sample->lengthInSamples);
		voice_current_voicelevel = level / static_cast<float>(sample->lengthInSamples);
	}
	if (muted)
		voice_current_voicelevel = 0.0f;

	// the block, to a running WebM stream's audio
	const unsigned int bytes = static_cast<unsigned int>(sample->lengthInBytes);
	unsigned char *const buffer = sample->buffer;
	if (bytes <= 0x1000)
	{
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
			WebM_Stream_QueueVoiceAudio(store_webmStream->audio, reinterpret_cast<const short *>(buffer), bytes >> 1);
			InterlockedDecrement(&store_webmStream->readers);
		}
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
		if (cl_voiceCommunication[0].voicePacketCount != 0)
			CL_VoiceTransmit(LOCAL_CLIENT_0);
		return 0;
	}

	const int frameSize = g_frame_size;  // Encode_GetFrameSize
	int total = 0;
	sample->sampleOffset = 0;
	if (frameSize <= 0 || sample->lengthInBytes <= 0)
		return 0;
	int offset = 0;
	int length = sample->lengthInSamples;
	int partial = samples_in_partial_audio_buffer;
	if (frameSize <= length + partial)
	{
		do
		{
			const int bytesPerSample = sample->bytesPerSample;
			int copied = 0;
			if (partial != 0)
			{
				// the samples left from the last block start the frame (at most a frame less 4)
				copied = partial >= frameSize - 4 ? frameSize - 4 : partial;
				memcpy(audio_buffer, partial_audio_buffer, bytesPerSample * copied);
				samples_in_partial_audio_buffer = 0;
			}
			memcpy(audio_buffer + copied, sample->buffer + bytesPerSample * offset,
			       (frameSize - copied) * bytesPerSample);
			sample->sampleOffset = offset - copied + frameSize;

			// Encode_Sample
			const int pos = enc_buffer_pos;
			const int quality = Record_DvarInt(sv_voiceQuality);
			if (quality != g_encoder_quality)
			{
				g_encoder_quality = quality;
				speex_encoder_ctl(g_encoder, 4, &g_encoder_quality);  // SPEEX_SET_QUALITY
			}
			speex_bits_reset(&encodeBits);
			speex_encode_int(g_encoder, audio_buffer, &encodeBits);
			const int encoded = speex_bits_write(&encodeBits, enc_buffer + pos, 0x1000 - pos);
			total += encoded;

			// Client_SendVoiceData
			if (static_cast<unsigned int>(encoded - 1) <= 0xFE)
			{
				voiceCommunication_t &voiceOut = cl_voiceCommunication[0];
				memcpy(voiceOut.voicePackets[voiceOut.voicePacketCount].data, enc_buffer + enc_buffer_pos, encoded);
				voiceOut.voicePackets[voiceOut.voicePacketCount].dataSize = encoded;
				++voiceOut.voicePacketCount;
				if (Sys_Milliseconds() - voiceOut.voicePacketLastTransmit >= 200 || voiceOut.voicePacketCount >= 10)
				{
					if (voiceOut.voicePacketCount > 0)
					{
						CL_WriteVoicePacket(LOCAL_CLIENT_0);
						voiceOut.voicePacketCount = 0;
					}
					voiceOut.voicePacketLastTransmit = Sys_Milliseconds();
				}
			}
			length = sample->lengthInSamples;
			offset = sample->sampleOffset;
			partial = samples_in_partial_audio_buffer;
		} while (frameSize <= length - offset + partial);
	}
	// what is left of the block waits for the next one
	if (offset < length)
	{
		memcpy(partial_audio_buffer + partial, sample->buffer + sample->bytesPerSample * offset,
		       (length - offset) * sample->bytesPerSample);
		samples_in_partial_audio_buffer = partial + sample->lengthInSamples - sample->sampleOffset;
	}
	return total;
}
#endif
