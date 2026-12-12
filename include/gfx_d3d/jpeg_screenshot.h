// gfx_d3d/jpeg_screenshot.cpp and jpeg.cpp (the Xbox 360 MAP's jpeg_screenshot.obj, jpeg.obj): the high-resolution
// screenshot's JPEG encoder, as the Store build has it. Only Demo_HiResScreenshotInternal and HiResScreenshot_draw are
// reconstructed; the encoder's functions resolve to the original.
#pragma once

#ifdef T6_STORE
// The encoder's state (0x212 bytes written by jpeg_encode::begin 1405CD110; no build with types has it). Only what
// Demo_HiResScreenshotInternal's inlined jpeg_encode::end reads is placed.
struct jpeg_encode
{
	unsigned char unknown0[0x180];
	unsigned int unknown180;    // the entropy coder's bit buffer, filled from the top bit down
	unsigned short unknown184;  // how many of its bits are in use
	unsigned char unknown186[0x218 - 0x186];

	unsigned char *begin(unsigned char *out, int width, int height, int quality);  // 1405CD110
};
static_assert(__builtin_offsetof(jpeg_encode, unknown184) == 0x184, "jpeg_encode");

// 1405CD950: encodes the next 16 rows of the YUV frame (rows from `row`) and returns the new end of the output.
unsigned char *jpeg_screenshot_chunk(unsigned char *out, int row, jpeg_encode *encoder);
// 1405CD260: converts one rendered tile (the staging copy RB_SwapBuffers makes) into the YUV frame.
void HiResScreenshot_draw(int x, int y);

// The frame being captured (jpeg_screenshot.cpp statics; the Xbox 360's jpeg_screenshot_set_frame_info sets the same
// set): the whole frame's size, the tile size, the current tile, and the 4:2:0 frame itself (planes padded by 16).
extern int s_jpegFrameWidth;     // 143063C60
extern int s_jpegFrameHeight;    // 143063C64
extern int s_jpegTileWidth;      // 143063C68
extern int s_jpegTileHeight;     // 143063C6C
extern unsigned char *s_jpegYuv; // 143063C88
extern bool s_jpegSingleTile;    // 143063C90
extern int s_jpegTileX;          // 143063C94
extern int s_jpegTileY;          // 143063C98
extern float s_jpegProgress;     // 143063CA8
#endif
