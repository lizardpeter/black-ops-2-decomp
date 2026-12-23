// The JPEG of a small screenshot, enhanced (P0142): libjpeg-turbo 3.2.2 instead of the exe's libjpeg 6b from 1998.
//
// Store has one function that writes JPEG with libjpeg, with all of the library's calls inlined in it, so the whole
// function is replaced. Two places use it: the 640x480 picture of the window it makes on request, in memory, and the
// 512x512 picture it saves as a file. The library's settings are the same, and so is every byte of the result.
// (The large theater screenshots have an encoder of the game's own.)
#define T6_SOURCE "gfx_d3d/r_screenshot.cpp"
#ifdef T6_STORE
#include <malloc.h>
#include <string.h>

enum FsThread : int;
int FS_WriteFile(const char *name, const void *buffer, int size);
int FS_FOpenFileWriteToDirForThread(const char *name, const char *dir, const char *basePath, FsThread thread);
int FS_Write(const void *buffer, int size, int file);
void FS_FCloseFile(int file);
int FS_Delete(const char *name);
extern char r_screenshotDir[];  // 142C3F690 (name made up): the folder screenshots go to; empty for the usual one

// external/config/libjpeg-turbo-3.2.2/t6_jpeg.c: the size, 0 when it can't be made
extern "C" unsigned int t6_jpeg_encode(const unsigned char *bgr, unsigned int width, unsigned int height, int quality,
	const char *comment, unsigned char *out, unsigned int size);

// Store MP 140751640, ZM 14074F180 (name made up). bgr is width * height pixels of blue, green
// and red (the exe's copy of the library is built to take them in that order), top row first. The JPEG goes to buffer,
// which has room for width * height * 3 bytes, or to the file name; size, when given, gets how long it is. When there is
// no JPEG (out of memory, or a picture too small for one to fit) the size is 0 and no file is written; the original
// stopped at nothing and wrote on past its buffer.
void R_SaveJpeg(const char *name, int quality, int width, int height, unsigned char *bgr, unsigned char *buffer,
	int *size, const char *comment)
{
	const unsigned int room = static_cast<unsigned int>(width) * height * 3;
	unsigned char *const jpeg = buffer != nullptr ? buffer : static_cast<unsigned char *>(malloc(room));
	const int length = jpeg == nullptr ? 0
		: static_cast<int>(t6_jpeg_encode(bgr, width, height, quality, comment, jpeg, room));
	if (name != nullptr && length > 0) {
		if (r_screenshotDir[0] == '\0') {
			FS_WriteFile(name, jpeg, length);
		} else {
			const int file = FS_FOpenFileWriteToDirForThread(name, r_screenshotDir, nullptr, static_cast<FsThread>(0));
			if (file != 0) {
				const int written = FS_Write(jpeg, length, file);
				FS_FCloseFile(file);
				if (written != length)
					FS_Delete(name);
			}
		}
	}
	if (size != nullptr)
		*size = length;
	if (buffer == nullptr)
		free(jpeg);
}
#endif
