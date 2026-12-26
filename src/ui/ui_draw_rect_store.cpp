// ui/ui_main.cpp, Store builds. The normal frame is four strips. The highlighted frame has mitered corners.
#define T6_SOURCE "ui/ui_main.cpp"
#ifdef T6_STORE
#include "universal/q_shared.h"
#include "ui/ui.h"
#include "gfx_d3d/r_draw_commands_store.h"

void CL_DrawStretchPicInternal(const ScreenPlacement *scrPlace, float x, float y, float w, float h, int horzAlign,
                               int vertAlign, float s0, float t0, float s1, float t1, const vec4_t &color,
                               Material *material);

static_assert(__builtin_offsetof(sharedUiInfo_t, assets.whiteMaterial) == 0x30, "UI white material");

// 0070F9D0  ui/ui_main.cpp:1045 (1403FC0F0)
void UI_DrawSides(const ScreenPlacement *scrPlace, float x, float y, float w, float h, int horzAlign, int vertAlign,
                  float size, const vec4_t &color)
{
	CL_DrawStretchPicInternal(scrPlace, x, y, size, h, horzAlign, vertAlign, 0, 0, 0, 0, color,
	                          sharedUiInfo.assets.whiteMaterial);
	CL_DrawStretchPicInternal(scrPlace, x + w - size, y, size, h, horzAlign, vertAlign, 0, 0, 0, 0, color,
	                          sharedUiInfo.assets.whiteMaterial);
}

// 0070FAB0  ui/ui_main.cpp:1051 (1403FC230)
void UI_DrawTopBottom(const ScreenPlacement *scrPlace, float x, float y, float w, float h, int horzAlign, int vertAlign,
                      float size, const vec4_t &color)
{
	CL_DrawStretchPicInternal(scrPlace, x, y, w, size, horzAlign, vertAlign, 0, 0, 0, 0, color,
	                          sharedUiInfo.assets.whiteMaterial);
	CL_DrawStretchPicInternal(scrPlace, x, y + h - size, w, size, horzAlign, vertAlign, 0, 0, 0, 0, color,
	                          sharedUiInfo.assets.whiteMaterial);
}

// 0070FB90  ui/ui_main.cpp:1064 (1403FC350)
void UI_DrawRect(const ScreenPlacement *scrPlace, float x, float y, float w, float h, int horzAlign, int vertAlign,
                 float size, const vec4_t &color)
{
	UI_DrawTopBottom(scrPlace, x, y, w, h, horzAlign, vertAlign, size, color);
	UI_DrawSides(scrPlace, x, y + size, w, h - (size + size), horzAlign, vertAlign, size, color);
}

// 0070FD60  ui/ui_main.cpp:1070 (1403FC430)
void UI_DrawHighlightRect(const ScreenPlacement *scrPlace, float x, float y, float w, float h, int horzAlign,
                          int vertAlign, float size, const vec4_t &color, const vec4_t &shadow)
{
	ScrPlace_ApplyRect(scrPlace, &x, &y, &w, &h, horzAlign, vertAlign);
	float originX = 0, originY = 0, dx = size, dy = size;
	ScrPlace_ApplyRect(scrPlace, &originX, &originY, &dx, &dy, horzAlign, vertAlign);
	const float right = x + w, bottom = y + h;
	const float x0 = dx + x, x1 = right - dx, y0 = dy + y, y1 = bottom - dy;
	const vec2_t top[] = {{{x, y}}, {{right, y}}, {{x1, y0}}, {{x0, y0}}};
	const vec2_t left[] = {{{x, y}}, {{x0, y0}}, {{x0, y1}}, {{x, bottom}}};
	const vec2_t lower[] = {{{x, bottom}}, {{x0, y1}}, {{x1, y1}}, {{right, bottom}}};
	const vec2_t side[] = {{{right, y}}, {{right, bottom}}, {{x1, y1}}, {{x1, y0}}};
	R_AddCmdDrawQuadPicWInternal(top, 1.0f, color, sharedUiInfo.assets.whiteMaterial);
	R_AddCmdDrawQuadPicWInternal(left, 1.0f, color, sharedUiInfo.assets.whiteMaterial);
	R_AddCmdDrawQuadPicWInternal(lower, 1.0f, shadow, sharedUiInfo.assets.whiteMaterial);
	R_AddCmdDrawQuadPicWInternal(side, 1.0f, shadow, sharedUiInfo.assets.whiteMaterial);
}
#endif
