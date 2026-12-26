#pragma once
#ifdef T6_STORE
#include "qcommon/qcommon.h"
// ui/ui_screenshot.cpp: the pictures of files, by what they are of
struct GfxImage;
struct screenshotKey_t  // these names made up
{
	unsigned long long owner;
	unsigned long long fileID;
	int kind;
	int fileSize;
};
struct screenshot_t
{
	ControllerIndex_t controllerIndex;
	int state;  // 4: ready
	GfxImage *image;
	unsigned int fileSize;
	unsigned long long fileID;
	unsigned char unknown20[0x10];
	unsigned char *buffer;
	int renderTargetIndex;
	int unknown3C;
};
static_assert(sizeof(screenshotKey_t) == 0x18 && sizeof(screenshot_t) == 0x40, "screenshot_t");
enum { MAX_SCREENSHOTS = 20 };
extern screenshot_t s_screenshots[MAX_SCREENSHOTS];
extern screenshotKey_t s_screenshotKeys[MAX_SCREENSHOTS];
extern screenshot_t s_ownScreenshot;

static_assert(__builtin_offsetof(screenshot_t, image) == 8, "Screenshot image");
static_assert(__builtin_offsetof(screenshot_t, fileSize) == 0x10 && __builtin_offsetof(screenshot_t, fileID) == 0x18 &&
              __builtin_offsetof(screenshot_t, buffer) == 0x30 && __builtin_offsetof(screenshot_t, renderTargetIndex) == 0x38,
              "Screenshot data");

struct dwFileShareReadFileTask;
struct fileShareReadFileInfo
{
	unsigned long long fileID;
	unsigned int fileSize;
	int location;
	void *buffer;
	unsigned int bufferSize;
	bool isStreamed;
	void *cacheBuffer;
	unsigned int cacheBufferSize;
	unsigned int startByte;
	unsigned int endByte;
	void (*dataCallback)(void *, unsigned int, unsigned int, unsigned int);
	void (*successCallback)(ControllerIndex_t, dwFileShareReadFileTask *);
	void (*failureCallback)(ControllerIndex_t, dwFileShareReadFileTask *);
};
static_assert(sizeof(fileShareReadFileInfo) == 0x50 && __builtin_offsetof(fileShareReadFileInfo, cacheBuffer) == 0x20 &&
              __builtin_offsetof(fileShareReadFileInfo, successCallback) == 0x40, "Store screenshot download request");
#endif
