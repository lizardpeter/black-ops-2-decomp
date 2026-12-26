#include "universal/q_shared.h"
#include "ui/ui_main_store.h"
#include "ui/ui_screenshot_store.h"
#include "win32/win_gamepad.h"
#include "ui_command_fixture.h"
#include <cstdlib>
#include <cstring>
#include <cmath>
#define MS __attribute__((ms_abi))

GfxImage *UI_Screenshot_GetImageAndParameters(LocalClientNum_t, int, unsigned long long, float *, float *, float *, float *, int *);
void UI_Screenshot_SetZoom_f();
void UI_Screenshot_ChangeZoom_f();

screenshot_t s_screenshots[MAX_SCREENSHOTS], s_ownScreenshot;
screenshotKey_t s_screenshotKeys[MAX_SCREENSHOTS];
GamePad s_gamePads[MAX_GPAD_COUNT];
float s_screenshotCenterY, s_screenshotCenterX, s_screenshotZoom;
ClientGameState clientGameStates[MAX_LOCAL_CLIENTS];
extern "C" { uiInfo_s store_uiRefresh_info; }
extern "C" double MS ToFloat(const char *s) { return std::atof(s); }

extern "C" int CheckImage(char *image, unsigned *layout, void *fn, unsigned op, unsigned seed)
{
	unsigned rng = seed;
	auto next = [&](unsigned n) { rng = rng * 1664525u + 1013904223u; return (rng >> 8) % n; };
	auto scalar = [&]()
	{
		const float choices[] = {-0.f, 0.f, 0.1f, -0.1f, 0.1001f, 1.f, 0.5f, 0.25f, NAN, INFINITY,
		                         ((int)next(4000) - 2000) * 0.001f};
		return choices[next(11)];
	};
	float *coords = (float *)(image + layout[0]);
	coords[0] = s_screenshotCenterY = scalar();
	coords[1] = s_screenshotCenterX = scalar();
	coords[2] = s_screenshotZoom = scalar();
	if (op)
	{
		const char *choices[] = {"", "-1", "0", "-0", "0.5", "2", "1e-7", " NaN", "inf", "-0.54321", "+0.25clamp"};
		const char *argv[] = {"command", choices[next(11)], "extra"};
		const int n = args.nesting = next(8);
		args.argv[n] = argv;
		args.argc[n] = next(4) ? 2 : next(4);
		((void (MS *)())fn)();
		(op == 1 ? UI_Screenshot_SetZoom_f : UI_Screenshot_ChangeZoom_f)();
	}
	else
	{
		const int kind = (int)next(7) - 1;
		const unsigned long long owner = (unsigned long long)next(9) << 32 | next(3);
		for (int i = 0; i < MAX_SCREENSHOTS; ++i)
		{
			s_screenshotKeys[i].owner = !next(6) ? owner : next(9);
			s_screenshotKeys[i].kind = next(3) + 1;
			s_screenshots[i].image = next(8) ? (GfxImage *)(s_screenshots + i) : nullptr;
		}
		s_ownScreenshot.image = next(9) ? (GfxImage *)&s_ownScreenshot : nullptr;
		std::memcpy(image + layout[1], s_screenshots, sizeof(s_screenshots));
		std::memcpy(image + layout[2], s_screenshotKeys, sizeof(s_screenshotKeys));
		std::memcpy(image + layout[3], &s_ownScreenshot, sizeof(s_ownScreenshot));
		clientGameStates[0].localClientNum = LOCAL_CLIENT_0;
		clientGameStates[0].controllerIndex = CONTROLLER_INDEX_0;
		clientGameStates[0].lastInput = next(2) ? LAST_INPUT_GAMEPAD : LAST_INPUT_MOUSEMOVE;
		std::memcpy(image + layout[4], clientGameStates, sizeof(clientGameStates));
		((uiInfo_s *)(image + layout[5]))->uiDC.frameTime = store_uiRefresh_info.uiDC.frameTime = (int)next(1000) - 100;
		s_gamePads[0].analogs[1] = scalar();
		s_gamePads[0].sticks[0] = scalar();
		s_gamePads[0].sticks[1] = scalar();
		std::memcpy(image + layout[6], s_gamePads, sizeof(s_gamePads));
		float a[] = {4, 5, 6, 7}, b[] = {4, 5, 6, 7};
		int i = -17, j = -17;
		using Original = GfxImage *(MS *)(LocalClientNum_t, int, unsigned long long, float *, float *, float *, float *, int *);
		auto *left = ((Original)fn)(LOCAL_CLIENT_0, kind, owner, a, a + 1, a + 2, a + 3, seed % 3 ? &i : nullptr);
		auto *right = UI_Screenshot_GetImageAndParameters(LOCAL_CLIENT_0, kind, owner, b, b + 1, b + 2, b + 3, seed % 3 ? &j : nullptr);
		if (left != right || i != j) return 1;
		if (std::memcmp(a, b, sizeof(a))) return 2;
	}
	const float actual[] = {s_screenshotCenterY, s_screenshotCenterX, s_screenshotZoom};
	return std::memcmp(coords, actual, sizeof(actual)) ? 3 : 0;
}
