// ui/ui_png_reader.cpp, enhanced (P0089, B0179 to B0181): the PNG reader behind the menus' downloaded thumbnails, on
// libpng 1.6.59. The file and the names are made up: no build has symbols for it.
//
// The Store's thumbnail viewer (UI_ScreenshotThumbnailViewerUpdate's counterpart, 1404141E0) downloads a picture, fills
// s_pngReader, and calls three functions with libpng 1.5.12's structures in between:
//   PngReader_Open   creates them
//   (inline)         sets the read function and a flag in png_struct
//   png_read_png     decodes; then, if s_pngReader.png is still set, (inline) the size, channels, row size and rows are
//                    read from png_info and handed to s_pngReader.done, and
//   PngReader_Close  frees everything
// The viewer itself stays the exe's, so the two structures stay too, as the few fields it touches; the decoding is done
// here in one call, by the current libpng. Failure, at any point, does what the original means to: the viewer's failed
// callback, then PngReader_Close, whose cleared png tells the viewer there is no picture.
//
// What changes besides the version:
// - B0179: the original's error handler longjmps to a setjmp in PngReader_Open, which has returned by the time
//   png_read_png runs: any damaged picture jumped into a dead stack frame.
// - B0180: its read function copied from the download without looking at its size.
// - B0181: the done callback handles 8-bit RGB and RGBA only, and steps through its RGBA output by the source's row size,
//   so RGB rows overlapped and other formats were left unwritten. Every picture is given to it as 8-bit RGBA.
#ifdef T6_STORE
#include "t6_static.h"

#include <setjmp.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

extern "C" {
#include "../../external/config/libpng-1.6.59/pnglibconf.h"
#define PNGLCONF_H
#include "../../external/libpng-1.6.59/png.h"
}

// The fields of libpng 1.5.12's png_struct the viewer writes (the rest is its own business)
struct PngReaderStruct
{
	unsigned char _pad0[0x120];
	void *write_data_fn;             // cleared with a warning when set
	void *read_data_fn;
	void *io_ptr;
	unsigned char _pad138[0x20];
	unsigned int flags;
	unsigned char _pad15C[0x13C];
	void *output_flush_fn;
};
static_assert(offsetof(PngReaderStruct, write_data_fn) == 0x120 && offsetof(PngReaderStruct, io_ptr) == 0x130 &&
              offsetof(PngReaderStruct, flags) == 0x158 && offsetof(PngReaderStruct, output_flush_fn) == 0x298,
              "png_struct 1.5.12");

// The fields of its png_info the viewer reads
struct PngReaderInfo
{
	unsigned int width;
	unsigned int height;
	unsigned int valid;
	unsigned int _padC;
	size_t rowbytes;
	unsigned char _pad18[0x11];
	unsigned char channels;
	unsigned char _pad2A[0x106];
	unsigned char **row_pointers;
};
static_assert(offsetof(PngReaderInfo, rowbytes) == 0x10 && offsetof(PngReaderInfo, channels) == 0x29 &&
              offsetof(PngReaderInfo, row_pointers) == 0x130 && sizeof(PngReaderInfo) == 0x138, "png_info 1.5.12");

// The reader's state, filled in by the viewer before PngReader_Open
struct PngReader
{
	const unsigned char *data;       // the download
	int size;
	void *user;
	void (*done)(int width, int height, unsigned char channels, int rowbytes, unsigned char **rows, void *user);
	void (*failed)(void *user);
	PngReaderInfo *info;
	PngReaderStruct *png;
	int *heap;                       // the original's own heap for libpng; not used here
	int offset;                      // read so far
};
static_assert(offsetof(PngReader, user) == 0x10 && offsetof(PngReader, failed) == 0x20 &&
              offsetof(PngReader, png) == 0x30 && offsetof(PngReader, offset) == 0x40, "PngReader");
extern PngReader s_pngReader;

namespace {

// Far above any thumbnail, and the done callback's width * height * 4 stays a positive int
const unsigned int MAX_SIDE = 4096;

extern "C" __declspec(noreturn) void __cdecl longjmp(jmp_buf env, int value);

// One decode. libpng reports an error by calling Fail, which may not return: it jumps back into Decode, whose frame is
// live for as long as libpng runs.
struct Decoder
{
	jmp_buf resume;
	png_structp png;
	png_infop info;
};

void PNGCBAPI Fail(png_structp png, png_const_charp)
{
	longjmp(static_cast<Decoder *>(png_get_error_ptr(png))->resume, 1);
}

void PNGCBAPI Warn(png_structp, png_const_charp)
{
}

void PNGCBAPI Read(png_structp png, png_bytep out, size_t count)
{
	PngReader *const reader = static_cast<PngReader *>(png_get_io_ptr(png));
	const int left = reader->size - reader->offset;
	if (left < 0 || count > static_cast<size_t>(left))
		png_error(png, "read past the end of the picture");
	memcpy(out, reader->data + reader->offset, count);
	reader->offset += static_cast<int>(count);
}

// Decode the whole picture as 8-bit RGBA into info->row_pointers. False on any error; what was allocated is in info and
// in decoder either way.
bool Decode(Decoder *decoder, PngReader *reader, PngReaderInfo *info)
{
	// No frame: longjmp then restores the registers and goes on, without unwinding. Only libpng's C is in between.
	if (_setjmp(decoder->resume, nullptr))
		return false;
	decoder->png = png_create_read_struct(PNG_LIBPNG_VER_STRING, decoder, Fail, Warn);
	if (!decoder->png)
		return false;
	decoder->info = png_create_info_struct(decoder->png);
	if (!decoder->info)
		return false;
	png_structp const png = decoder->png;
	png_set_read_fn(png, reader, Read);
	png_set_benign_errors(png, 1);   // as the viewer asks of 1.5.12 (PNG_FLAG_BENIGN_ERRORS_WARN)
	png_set_user_limits(png, MAX_SIDE, MAX_SIDE);
	png_read_info(png, decoder->info);

	png_set_expand(png);             // palettes, grey under 8 bits and tRNS to 8-bit channels
	png_set_strip_16(png);
	png_set_gray_to_rgb(png);
	png_set_add_alpha(png, 0xFF, PNG_FILLER_AFTER);
	const int passes = png_set_interlace_handling(png);
	png_read_update_info(png, decoder->info);

	const unsigned int width = png_get_image_width(png, decoder->info);
	const unsigned int height = png_get_image_height(png, decoder->info);
	const size_t rowbytes = png_get_rowbytes(png, decoder->info);
	if (rowbytes != static_cast<size_t>(width) * 4)
		png_error(png, "not RGBA");
	const size_t table = height * sizeof(unsigned char *);
	unsigned char **const rows = static_cast<unsigned char **>(malloc(table + height * rowbytes));
	if (!rows)
		return false;
	info->row_pointers = rows;
	memset(rows, 0, table + height * rowbytes);
	for (unsigned int y = 0; y < height; ++y)
		rows[y] = reinterpret_cast<unsigned char *>(rows) + table + y * rowbytes;
	for (int pass = 0; pass < passes; ++pass)
		for (unsigned int y = 0; y < height; ++y)
			png_read_row(png, rows[y], nullptr);
	png_read_end(png, nullptr);

	info->width = width;
	info->height = height;
	info->rowbytes = rowbytes;
	info->channels = 4;
	return true;
}

}  // namespace

void PngReader_Close()
{
	PngReader &reader = s_pngReader;
	if (reader.info)
		free(reader.info->row_pointers);
	free(reader.info);
	free(reader.png);
	memset(&reader, 0, sizeof(reader));
}

static void PngReader_Fail()
{
	if (s_pngReader.failed)
		s_pngReader.failed(s_pngReader.user);
	PngReader_Close();
}

bool PngReader_Open()
{
	PngReader &reader = s_pngReader;
	reader.offset = 0;
	reader.heap = nullptr;
	reader.png = static_cast<PngReaderStruct *>(malloc(sizeof(PngReaderStruct)));
	reader.info = static_cast<PngReaderInfo *>(malloc(sizeof(PngReaderInfo)));
	if (!reader.png || !reader.info)
	{
		// the viewer calls failed itself when this returns false
		free(reader.png);
		free(reader.info);
		reader.png = nullptr;
		reader.info = nullptr;
		return false;
	}
	memset(reader.png, 0, sizeof(PngReaderStruct));
	memset(reader.info, 0, sizeof(PngReaderInfo));
	return true;
}

void PngReader_ReadPng(PngReaderStruct *png, PngReaderInfo *info)
{
	if (!png || !info)
		return;
	Decoder decoder;
	memset(&decoder, 0, sizeof(decoder));
	const bool decoded = Decode(&decoder, &s_pngReader, info);
	if (decoder.png)
		png_destroy_read_struct(&decoder.png, &decoder.info, nullptr);
	if (!decoded)
		PngReader_Fail();
}
#endif
