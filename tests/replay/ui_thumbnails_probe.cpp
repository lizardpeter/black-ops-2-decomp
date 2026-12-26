#include "client/client.h"
#include "demo/demo.h"
#include "gfx_d3d/r_store_local.h"
#include "ui/ui_screenshot_store.h"
#include "ui_command_fixture.h"
#include <cstdlib>
#include <cstring>
#define MS __attribute__((ms_abi))

void UI_ScreenshotThumbnailResetAll();
void UI_SetupThumbnailsForManageSegments_f();
void UI_SetupThumbnailsForFileshareSave_f();
void UI_AddThumbnail_f();
void UI_ResetThumbnailViewer_f();
screenshot_t s_screenshots[MAX_SCREENSHOTS];
screenshotKey_t s_screenshotKeys[MAX_SCREENSHOTS];
int s_thumbnailController;
bool s_thumbnailViewerActive;
TempRenderTargetSlot s_tempRenderTargets[32];
demoMain demo;
static demoPlayback playback;

extern "C" int MS ToInt(const char *s) { return std::atoi(s); }
extern "C" long long MS ToLong(const char *s) { return std::atoll(s); }

extern "C" int CheckThumbnail(char *image, unsigned *layout, void *fn, unsigned op, unsigned seed)
{
	unsigned rng = seed;
	auto next = [&](unsigned n) { rng = rng * 1664525u + 1013904223u; return (rng >> 8) % n; };
	const char *types[] = {"CLiP", "clip", "screenShot", "screenshot", "", "file"};
	const char *numbers[] = {"", "0", "1", "2", "3", "4", "1048576", "-1", "112233445566", "42x"};
	const char *argv[] = {"command", op == 2 ? types[next(6)] : numbers[next(10)], numbers[next(10)],
	                     numbers[next(10)], numbers[next(10)], ""};
	const int n = args.nesting = next(8);
	args.argv[n] = argv;
	args.argc[n] = next(4) ? (op == 2 ? 2 : 4 + next(2)) : next(7);
	auto *original = (demoMain *)(image + layout[0]);
	original->state = demo.state = next(4) ? DEMO_STATE_PLAYING : DEMO_STATE_IDLE;
	original->playbackInited = demo.playbackInited = next(2);
	original->playback = demo.playback = demo.playbackInited ? &playback : nullptr;
	playback.segmentCount = next(21);
	playback.thumbnailImageSize = next(65537);
	for (auto &segment : playback.segments)
		segment.thumbnailImageSize = next(65537);
	for (auto &target : s_tempRenderTargets)
	{
		target.inUse = next(3);
		target.image = (GfxImage *)(s_tempRenderTargets + next(28));
	}
	for (int i = 0; i < MAX_SCREENSHOTS; ++i)
	{
		auto &shot = s_screenshots[i];
		std::memset(&shot, 0x55, sizeof(shot));
		shot.image = next(2) ? nullptr : (GfxImage *)(s_tempRenderTargets + next(32));
		shot.renderTargetIndex = (int)next(36) - 4;
		shot.state = next(5);
		s_screenshotKeys[i].owner = next(6);
		s_screenshotKeys[i].fileID = next(100);
		s_screenshotKeys[i].kind = next(4);
		s_screenshotKeys[i].fileSize = next(8192);
	}
	auto *controller = (int *)(image + layout[4]);
	auto *active = (bool *)(image + layout[5]);
	*controller = s_thumbnailController = (int)next(4) - 2;
	*active = s_thumbnailViewerActive = next(2);
	std::memcpy(image + layout[1], s_tempRenderTargets, sizeof(s_tempRenderTargets));
	std::memcpy(image + layout[2], s_screenshots, sizeof(s_screenshots));
	std::memcpy(image + layout[3], s_screenshotKeys, sizeof(s_screenshotKeys));
	((void (MS *)())fn)();
	void (*commands[])() = {UI_ScreenshotThumbnailResetAll, UI_SetupThumbnailsForManageSegments_f,
	                       UI_SetupThumbnailsForFileshareSave_f, UI_AddThumbnail_f, UI_ResetThumbnailViewer_f};
	commands[op]();
	if (std::memcmp(image + layout[1], s_tempRenderTargets, sizeof(s_tempRenderTargets))) return 1;
	if (std::memcmp(image + layout[2], s_screenshots, sizeof(s_screenshots))) return 2;
	if (std::memcmp(image + layout[3], s_screenshotKeys, sizeof(s_screenshotKeys))) return 3;
	return *controller != s_thumbnailController || *active != s_thumbnailViewerActive ? 4 : 0;
}
