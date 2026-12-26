// ui/ui_screenshot.cpp: the Store thumbnail viewer and theater segment previews.
#define T6_SOURCE "ui/ui_screenshot.cpp"
#if defined(T6_STORE) && !defined(T6_STORE_SP)
#include "client/client.h"
#include "demo/demo.h"
#include "gfx_d3d/r_store_local.h"
#include "ui/ui_screenshot_store.h"
#include "universal/q_shared.h"
#include <stdlib.h>

extern int s_thumbnailController;  // names made up
extern bool s_thumbnailViewerActive;

static_assert(__builtin_offsetof(demoPlayback, segments[0].thumbnailImageSize) == 0x101800 &&
              __builtin_offsetof(demoPlayback, segmentCount) == 0x243FC0, "Store segment thumbnails");

// CoDMP_X360 82676530 (140414AC0)
void UI_ScreenshotThumbnailResetAll()
{
	for (int i = 0; i < MAX_SCREENSHOTS; ++i)
	{
		screenshot_t &shot = s_screenshots[i];
		shot.state = 0;
		if (shot.image)
		{
			for (TempRenderTargetSlot &target : s_tempRenderTargets)
			{
				if (target.image == shot.image)
				{
					target.inUse = 0;
					break;
				}
			}
			shot.image = nullptr;
		}
		else if (shot.renderTargetIndex >= 0)
		{
			// B1349: a saved target index has no upper bound check.
			s_tempRenderTargets[shot.renderTargetIndex].inUse = 0;
		}
		shot.renderTargetIndex = -1;
		s_screenshotKeys[i].owner = 0;
		s_screenshotKeys[i].fileSize = 0;
	}
	s_thumbnailController = -1;
	s_thumbnailViewerActive = false;
}

// CoDMP_X360 826765B0 (140414FD0)
void UI_SetupThumbnailsForManageSegments_f()
{
	if (demo.state != DEMO_STATE_PLAYING)
		return;
	UI_ScreenshotThumbnailResetAll();
	s_thumbnailViewerActive = true;
	if (!demo.playbackInited)
		return;
	// B1350: segmentCount is trusted to fit both arrays.
	for (int i = 0; i < demo.playback->segmentCount; ++i)
	{
		clipSegment &segment = demo.playback->segments[i];
		s_screenshots[i].fileSize = segment.thumbnailImageSize;
		s_screenshots[i].buffer = segment.thumbnailImageBuf;
		s_screenshots[i].state = 3;
		s_screenshotKeys[i].owner = i + 1;
		s_screenshotKeys[i].kind = 1;
	}
}

// CoDMP_X360 82676658 (140415090)
void UI_SetupThumbnailsForFileshareSave_f()
{
	if (demo.state != DEMO_STATE_PLAYING || Cmd_Argc() != 2)
		return;
	UI_ScreenshotThumbnailResetAll();
	s_thumbnailViewerActive = true;
	const char *type = Cmd_Argv(1);
	const bool clip = !I_stricmp(type, "clip");
	if (!clip && I_stricmp(type, "screenshot"))
		return;
	screenshot_t &shot = s_screenshots[0];
	// B1351: an uninitialized playback leaves the previous size and still enters state 3.
	shot.buffer = nullptr;
	if (demo.playbackInited)
	{
		if (clip)
		{
			shot.fileSize = demo.playback->segments[0].thumbnailImageSize;
			shot.buffer = demo.playback->segments[0].thumbnailImageBuf;
		}
		else
		{
			shot.fileSize = demo.playback->thumbnailImageSize;
			shot.buffer = demo.playback->thumbnailImageBuf;
		}
	}
	s_screenshotKeys[0].kind = 1;
	s_screenshotKeys[0].owner = 1;
	shot.state = 3;
}

// CoDMP_X360 82676868 (140415280)
void UI_AddThumbnail_f()
{
	if (Cmd_Argc() != 4 && Cmd_Argc() != 5)
		return;
	const int kind = atoi(Cmd_Argv(1));
	const unsigned long long owner = I_atoi64(Cmd_Argv(2));
	const int fileSize = atoi(Cmd_Argv(3));
	const unsigned long long fileID = I_atoi64(Cmd_Argv(4));
	if (!owner || !fileSize)
		return;
	for (const screenshotKey_t &key : s_screenshotKeys)
		if (key.owner == owner && key.kind == kind)
			return;
	for (int i = 0; i < MAX_SCREENSHOTS; ++i)
	{
		screenshotKey_t &key = s_screenshotKeys[i];
		if (s_screenshots[i].state || key.owner)
			continue;
		if (s_thumbnailController != -1 && s_thumbnailController != 0)
			return;
		s_thumbnailController = 0;
		s_thumbnailViewerActive = true;
		s_screenshots[i].state = 1;
		key.owner = owner;
		key.kind = kind;
		key.fileSize = fileSize;
		key.fileID = fileID;
		return;
	}
}

// CoDMP_X360 82676A08 (140415490)
void UI_ResetThumbnailViewer_f()
{
	UI_ScreenshotThumbnailResetAll();
}
#endif
