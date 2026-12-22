// The enhanced build's voice codec (P0090): Opus, one decoder for each player.
#pragma once

enum
{
	VOICE_SAMPLE_RATE = 48000,  // capture, codec and playback
	VOICE_FRAME_SAMPLES = 960,  // 20 ms
	VOICE_MAX_PACKET = 254,     // a voice packet's size is sent as a byte, and CL_VoicePacket refuses 0 and 255
	VOICE_MAX_CONCEALED = 3,    // lost frames made up for before a packet, at most
};

// One frame of VOICE_FRAME_SAMPLES into a packet of at most size bytes. Returns the packet's size, 0 on failure.
int VoiceCodec_Encode(const short *samples, unsigned char *packet, int size);

// sv_voiceQuality, 0 to 9
void VoiceCodec_SetQuality(int quality);

// One packet from a player, with any frames lost just before it made up for. quietMs is the time since that player's
// last packet. out holds VOICE_FRAME_SAMPLES * (VOICE_MAX_CONCEALED + 1) samples. Returns the samples written, 0 for a
// packet that is late, repeated or damaged.
int VoiceCodec_Decode(int talker, const unsigned char *packet, int size, int quietMs, short *out);
