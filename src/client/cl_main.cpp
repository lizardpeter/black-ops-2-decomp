// client/cl_main.cpp (CoDMPServer_PC: cl_main.obj)
//
// The client's main loop and shared drawing helpers. So far text with a cursor.
#define T6_SOURCE "client/cl_main.cpp"

#include "client/client.h"
#include "ui/ui.h"
#include "universal/q_shared.h"

struct Font_s;
void R_AddCmdDrawTextWithCursorInternal(const char *text, int maxChars, Font_s *font, float x, float y, float w,
                                        float xScale, float yScale, float rotation, const vec4_t &color, int style,
                                        int cursorPos, char cursor, float padding);

// 00506940  client/cl_main.cpp:6590
// text placed by scrPlace and the alignments, with a cursor letter at cursorPos.
void CL_DrawTextWithCursor(const ScreenPlacement *scrPlace, const char *text, int maxChars, Font_s *font, float x,
                           float y, int horzAlign, int vertAlign, float xScale, float yScale, const vec4_t &color,
                           int style, int cursorPos, char cursor)
{
	ScrPlace_ApplyRect(scrPlace, &x, &y, &xScale, &yScale, horzAlign, vertAlign);
	R_AddCmdDrawTextWithCursorInternal(text, maxChars, font, x, y, 1.0f, xScale, yScale, 0.0f, color, style,
	                                   cursorPos, cursor, 0.0f);
}
