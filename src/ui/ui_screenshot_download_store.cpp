// ui/ui_screenshot.cpp, Store screenshot viewer download and completion handlers.
#define T6_SOURCE "ui/ui_screenshot.cpp"
#if defined(T6_STORE) && !defined(T6_STORE_SP)
#include "universal/q_shared.h"
#include "ui/ui_shared.h"
#include "ui/ui_codtv_store.h"
#include "ui/ui_screenshot_store.h"
#include <stdlib.h>

struct TaskRecord;
bool LiveFileShare_IsReady(ControllerIndex_t controllerIndex, bool);
TaskRecord *LiveStorage_FileShare_ReadFile(ControllerIndex_t controllerIndex, fileShareReadFileInfo *info);
void UI_ScreenshotAbortDownload(ControllerIndex_t controllerIndex);  // name made up

// CoDMP_X360 826761A0  ui/ui_screenshot.cpp (140414750)
void UI_Screenshot_Success(ControllerIndex_t, dwFileShareReadFileTask *)
{
	// B1347: unlike failure, a completion arriving after cancellation can revive the request.
	s_ownScreenshot.state = 3;
}

// CoDMP_X360 82676268  ui/ui_screenshot.cpp (140414760)
void UI_Screenshot_Failure(ControllerIndex_t, dwFileShareReadFileTask *)
{
	if (s_ownScreenshot.state)
		s_ownScreenshot.state = 5;
}

// CoDMP_X360 826762E8  ui/ui_screenshot.cpp (140414780)
void UI_ScreenshotDownload(ControllerIndex_t controllerIndex, unsigned long long fileID, unsigned int fileSize)
{
	const unsigned int capacity = 1024 * 1024;
	if (!s_ownScreenshot.buffer)
		s_ownScreenshot.buffer = static_cast<unsigned char *>(Hunk_AllocAlign(capacity, 32));
	s_ownScreenshot.state = 1;
	if (!fileSize || fileSize >= capacity)
	{
		s_ownScreenshot.state = 5;
		return;
	}

	s_ownScreenshot.fileSize = fileSize;
	s_ownScreenshot.fileID = fileID;
	s_ownScreenshot.controllerIndex = controllerIndex;
	fileShareReadFileInfo info = {};
	info.fileID = fileID;
	info.fileSize = fileSize;
	info.location = FILESHARE_LOCATION_USERSTORAGE;
	info.buffer = info.cacheBuffer = s_ownScreenshot.buffer;
	info.bufferSize = info.cacheBufferSize = fileSize;
	info.successCallback = UI_Screenshot_Success;
	info.failureCallback = UI_Screenshot_Failure;
	// B1348: a failed readiness check or null task leaves the state at 1.
	if (LiveFileShare_IsReady(controllerIndex, false) && LiveStorage_FileShare_ReadFile(controllerIndex, &info))
		s_ownScreenshot.state = 2;
}

// CoDMP_X360 82676448  ui/ui_screenshot.cpp (140414A00)
void UI_ScreenshotViewerDownload_f()
{
	const unsigned int fileSize = atoi(Cmd_Argv(2));
	UI_ScreenshotDownload(CONTROLLER_INDEX_0, I_atoi64(Cmd_Argv(1)), fileSize);
}

// CoDMP_X360 826764A8  ui/ui_screenshot.cpp (140414AB0)
void UI_ScreenshotViewerAbortDownload_f()
{
	UI_ScreenshotAbortDownload(CONTROLLER_INDEX_0);
}
#endif
