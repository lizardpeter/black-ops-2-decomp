// ui/ui_screenshot.cpp: image selection and viewer zoom in the Store builds.
#define T6_SOURCE "win32/win_gamepad.cpp"
#if defined(T6_STORE) && !defined(T6_STORE_SP)
#include "t6_static.h"
#include "universal/q_shared.h"
#include "ui/ui_main_store.h"
#include "ui/ui_screenshot_store.h"
#include "win32/win_gamepad.h"
#include <math.h>
#include <stdlib.h>

T6_STATIC GamePad s_gamePads[MAX_GPAD_COUNT] T6_AT("", "s_gamePads");
#undef T6_SOURCE
#define T6_SOURCE "ui/ui_screenshot.cpp"
static_assert(offsetof(GamePad, analogs) == 8 && offsetof(GamePad, sticks) == 0x18, "GamePad viewer input");
extern float s_screenshotCenterX, s_screenshotCenterY, s_screenshotZoom;  // names made up

static float Screenshot_ClampCenter(float center, float halfSize)
{
	// The subtractions are significant for unordered inputs.
	const float maximum = 1.0f - halfSize;
	const float capped = center - maximum >= 0.0f ? maximum : center;
	return halfSize - center >= 0.0f ? halfSize : capped;
}

// CoDMP_X360 826757F8  ui/ui_screenshot.cpp (140413830)
GfxImage *UI_Screenshot_GetImageAndParameters(LocalClientNum_t localClientNum, int kind, unsigned long long owner,
                                             float *s0, float *t0, float *s1, float *t1, int *index)
{
	if ((unsigned)kind - 1 < 3)
	{
		int i = 0;
		while (i < MAX_SCREENSHOTS && (s_screenshotKeys[i].owner != owner || s_screenshotKeys[i].kind != kind))
			++i;
		if (i == MAX_SCREENSHOTS)
			return nullptr;
		GfxImage *image = s_screenshots[i].image;
		if (index)
			*index = i;
		*s0 = 0.0f;
		*t0 = 0.0f;
		*s1 = 1.0f;
		*t1 = 1.0f;
		return image;
	}

	GfxImage *image = s_ownScreenshot.image;
	float x = s_screenshotCenterX, y = s_screenshotCenterY;
	float zoom = s_screenshotZoom;
	if (clientGameStates[localClientNum].lastInput == LAST_INPUT_GAMEPAD)
	{
		// B1346: an unassigned client can index the gamepad array with -1.
		const GamePad &pad = s_gamePads[Com_LocalClient_GetControllerIndex(localClientNum)];
		zoom = pad.analogs[1];
		const int frameTime = store_uiRefresh_info.uiDC.frameTime;
		if (fabsf(pad.sticks[0]) > 0.1f)
			x += frameTime * 0.001f * pad.sticks[0];
		if (fabsf(pad.sticks[1]) > 0.1f)
			y += frameTime * -0.001f * pad.sticks[1];
		s_screenshotZoom = 0.0f;
	}
	const float halfSize = 0.5f / (zoom + 1.0f);
	s_screenshotCenterX = x = Screenshot_ClampCenter(x, halfSize);
	s_screenshotCenterY = y = Screenshot_ClampCenter(y, halfSize);
	*s0 = x - halfSize;
	*t0 = y - halfSize;
	// The center is the destination operand of ADDSS, so its NaN wins if both inputs are NaNs.
	*s1 = x != x ? x : x + halfSize;
	*t1 = y != y ? y : y + halfSize;
	return image;
}

static float Screenshot_ClampZoom(float zoom)
{
	return zoom >= 1.0f ? 1.0f : zoom > 0.0f ? zoom : 0.0f;
}

// 140413A50, registered as screenshotSetZoom
void UI_Screenshot_SetZoom_f()
{
	if (Cmd_Argc() == 2)
		s_screenshotZoom = Screenshot_ClampZoom((float)atof(Cmd_Argv(1)));
}

// 140413AC0, registered as screenshotChangeZoom
void UI_Screenshot_ChangeZoom_f()
{
	if (Cmd_Argc() == 2)
		s_screenshotZoom = Screenshot_ClampZoom((float)atof(Cmd_Argv(1)) + s_screenshotZoom);
}
#endif
