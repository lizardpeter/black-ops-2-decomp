// cgame/cg_drawtools.cpp and cg_draw_debug.cpp, Store build: the debug text. Each comment gives the server's address and line
// and the Store MP's address.
#ifdef T6_STORE
#include "cgame/cg_local.h"
#include "gfx_d3d/r_font.h"
#include "ui/ui.h"

float CG_GetCornerDebugPrintScale_X();
void CL_DrawText(const ScreenPlacement *scrPlace, const char *text, int maxChars, Font_s *font, float x, float y, int horzAlign, int vertAlign,
                 float xScale, float yScale, const vec4_t &color, int style);
extern const vec4_t colorWhiteFaded;

enum
{
	ALIGN_RIGHT = 2,
	ALIGN_CENTER = 3,
	ALIGN_X = 3,
	ALIGN_BOTTOM = 4,
	ALIGN_MIDDLE = 0xC,
	ALIGN_Y = 0xC,
};

// 00441280  cgame/cg_drawtools.cpp:255 (1400DE340): returns the text's height
int CG_DrawDevString(LocalClientNum_t localClientNum, const ScreenPlacement *scrPlace, float x, float y, float xScale, float yScale, const char *s,
                     const vec4_t &color, int align, Font_s *font)
{
	switch (align & ALIGN_X)
	{
	case ALIGN_RIGHT:
		x -= static_cast<float>(R_TextWidth(localClientNum, s, 0, font)) * xScale;
		break;
	case ALIGN_CENTER:
		x -= static_cast<float>(R_TextWidth(localClientNum, s, 0, font)) * xScale * 0.5f;
		break;
	}
	const int textHeight = font->pixelHeight;
	switch (align & ALIGN_Y)
	{
	case ALIGN_BOTTOM:
		y += static_cast<float>(textHeight) * yScale;
		break;
	case ALIGN_MIDDLE:
		y += static_cast<float>(textHeight) * yScale * 0.5f;
		break;
	}
	CL_DrawText(scrPlace, s, 0x7FFFFFFF, font, x, y, 1, 1, xScale, yScale, color, 0);
	return static_cast<int>(static_cast<float>(textHeight) * yScale);
}

// 004305B0  cgame/cg_draw_debug.cpp:3446 (1400D00C0; the label's CG_DrawDevString inlined): the text up to the label, and the label.
// Drawn on the whole screen, whatever scrPlace says, and always with its label (the server asks cg_drawFPSLabels).
float CG_CornerDebugPrint(LocalClientNum_t localClientNum, const ScreenPlacement *, float posX, float posY, float labelWidth, const char *text,
                          const char *label, const vec4_t &color, Font_s *font)
{
	const float xScale = CG_GetCornerDebugPrintScale_X();
	const float yScale = CG_GetCornerDebugPrintScale_X();
	const float x = posX - labelWidth;
	const int textHeight = CG_DrawDevString(localClientNum, &scrPlaceFull, x, posY, xScale, yScale, text, color, ALIGN_RIGHT | ALIGN_BOTTOM, font);
	const float height = static_cast<float>(font->pixelHeight) * yScale;
	CL_DrawText(&scrPlaceFull, label, 0x7FFFFFFF, font, x, height + posY, 1, 1, xScale, yScale, colorWhiteFaded, 0);
	const int labelHeight = static_cast<int>(height);
	return static_cast<float>(labelHeight > textHeight ? labelHeight : textHeight) * 0.8f;
}
#endif
