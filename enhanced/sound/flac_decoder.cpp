// The streamed sound's FLAC decoder, enhanced (P0092): FLAC 1.5.0 instead of the exe's 1.2.1.
//
// The exe calls five of libFLAC's functions, from the code that keeps the 100 sound streams' buffers full (Store MP
// 1403E48B0 and 1403E4E80; names unknown). Four are replaced here. The fifth, FLAC__stream_decoder_get_state (1407C9660),
// reads the first field of the decoder's first structure, which is still the state, with the same values (checked in stream_decoder_t6.c).
//
// A stream's buffer holds 0x800 samples and is filled a frame at a time, so a call must never write more than one frame:
// see flac150_forget_last_frame.
#ifdef T6_STORE
#include <stddef.h>

#define FLAC__NO_DLL
#include "../../external/flac-1.5.0/include/FLAC/stream_decoder.h"

// what the exe's write callback reads: the frame's block size, sample rate and channels
static_assert(offsetof(FLAC__Frame, header) == 0 && offsetof(FLAC__FrameHeader, blocksize) == 0 &&
              offsetof(FLAC__FrameHeader, sample_rate) == 4 && offsetof(FLAC__FrameHeader, channels) == 8, "FLAC__Frame");

extern "C" {

FLAC__StreamDecoder *flac150_new();
FLAC__StreamDecoderInitStatus flac150_init_stream(
	FLAC__StreamDecoder *decoder, FLAC__StreamDecoderReadCallback read, FLAC__StreamDecoderSeekCallback seek,
	FLAC__StreamDecoderTellCallback tell, FLAC__StreamDecoderLengthCallback length, FLAC__StreamDecoderEofCallback eof,
	FLAC__StreamDecoderWriteCallback write, FLAC__StreamDecoderMetadataCallback metadata,
	FLAC__StreamDecoderErrorCallback error, void *client);
FLAC__bool flac150_process_single(FLAC__StreamDecoder *decoder);
FLAC__bool flac150_reset(FLAC__StreamDecoder *decoder);
void flac150_forget_last_frame(FLAC__StreamDecoder *decoder);

// Store MP 1407C99C0, ZM 1407C7500
FLAC__StreamDecoder *FLAC__stream_decoder_new()
{
	return flac150_new();
}

// Store MP 1407C9670, ZM 1407C71B0
FLAC__StreamDecoderInitStatus FLAC__stream_decoder_init_stream(
	FLAC__StreamDecoder *decoder, FLAC__StreamDecoderReadCallback read, FLAC__StreamDecoderSeekCallback seek,
	FLAC__StreamDecoderTellCallback tell, FLAC__StreamDecoderLengthCallback length, FLAC__StreamDecoderEofCallback eof,
	FLAC__StreamDecoderWriteCallback write, FLAC__StreamDecoderMetadataCallback metadata,
	FLAC__StreamDecoderErrorCallback error, void *client)
{
	return flac150_init_stream(decoder, read, seek, tell, length, eof, write, metadata, error, client);
}

// Store MP 1407C9C90, ZM 1407C77D0
FLAC__bool FLAC__stream_decoder_process_single(FLAC__StreamDecoder *decoder)
{
	const FLAC__bool result = flac150_process_single(decoder);
	flac150_forget_last_frame(decoder);
	return result;
}

// Store MP 1407C9D60, ZM 1407C78A0
FLAC__bool FLAC__stream_decoder_reset(FLAC__StreamDecoder *decoder)
{
	return flac150_reset(decoder);
}

}
#endif
