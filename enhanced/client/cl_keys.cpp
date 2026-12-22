// client/cl_keys.cpp, enhanced: what the console's keys need that the Store build dropped with them (P0026).
//
// The Store build has no console key handling, so none of its state: here, with the server's starting values (all
// in its .bss, zero), the input line's history position and the completion state Console_Key keeps between keys,
// and the console's character height (server 00D9703C, 16). And an input field with no width no longer hangs (P0110).
// Store build only.
#ifdef T6_STORE
#include "client/client.h"
#include "gfx_d3d/r_font.h"
#include "ui/ui.h"
#include "universal/q_shared.h"
#include "universal/dvar.h"
#include "qcommon/qcommon.h"
#include "qcommon/threads.h"
#include "t6_static.h"

#include <ctype.h>
#include <string.h>

#define KEYS_STATIC(name) __asm__("t6s@client/cl_keys.cpp@@" #name)

extern const char *s_completionString KEYS_STATIC(s_completionString);
extern char s_shortestMatch[1024] KEYS_STATIC(s_shortestMatch);
extern int s_matchCount KEYS_STATIC(s_matchCount);
extern int s_prefixMatchCount KEYS_STATIC(s_prefixMatchCount);
extern bool s_hasExactMatch KEYS_STATIC(s_hasExactMatch);
extern bool s_shouldCompleteCmd KEYS_STATIC(s_shouldCompleteCmd);
const char *s_completionString;
char s_shortestMatch[1024];
int s_matchCount;
int s_prefixMatchCount;
bool s_hasExactMatch;
bool s_shouldCompleteCmd;

int historyLine;      // 0122DDF0: the history line being shown
int nextHistoryLine;  // 0122E200: the next line the history writes
float g_console_char_height = 16.0f;

int SEH_PrintStrlen(const char *string);    // stringed/stringed_hooks.cpp

// 004FD280  client/cl_keys.cpp:550
// Scrolls the field so the cursor shows within its width, and sets how many characters from the scroll point are
// drawn. A field whose text fits isn't scrolled. Its font: the console's at a fixed size, or the UI's for its height
// (charHeight / 48 of the UI's scale).
void Field_AdjustScroll(LocalClientNum_t localClientNum, const ScreenPlacement *scrPlace, field_t *edit)
{
	float scale = edit->charHeight * 0.020833334f;
	float widthInPixels = (float)edit->widthInPixels;
	Font_s *font;
	if (edit->fixedSize)
	{
		scale = scale / cg_hudSplitscreenScale / ScrPlace_HiResGetScaleX() * scrPlace->scaleRealToVirtual[0];
		widthInPixels =
			widthInPixels / cg_hudSplitscreenScale / ScrPlace_HiResGetScaleX() * scrPlace->scaleRealToVirtual[1];
		font = cls.consoleFont;
	}
	else
	{
		font = UI_GetFontHandle(scrPlace, 0, scale);
	}
	// P0110 (B0071): no room for a character; the original scrolled past the cursor and back for ever
	if (!(widthInPixels > 0.0f))
	{
		edit->scroll = edit->cursor;
		edit->drawWidth = 0;
		return;
	}
	const float normScale = R_NormalizedTextScale(font, scale);
	if (!(widthInPixels <= (float)R_TextWidth(localClientNum, edit->buffer, 0, font) * normScale))
	{
		edit->scroll = 0;
		edit->drawWidth = SEH_PrintStrlen(edit->buffer);
		return;
	}
	// back to where the text from the scroll point still fills the width
	if (0.0f < widthInPixels)
	{
		while (0 < edit->scroll &&
		       (float)R_TextWidth(localClientNum, &edit->buffer[edit->scroll - 1], 0, font) * normScale < widthInPixels)
			--edit->scroll;
	}
	// the cursor within the width
	for (;;)
	{
		const float toCursor =
			(float)R_TextWidth(localClientNum, &edit->buffer[edit->scroll], 0, font) * normScale -
			(float)R_TextWidth(localClientNum, &edit->buffer[edit->cursor], 0, font) * normScale;
		float past;
		if (toCursor < 0.0f)
		{
			if (edit->scroll)
			{
				--edit->scroll;
				continue;
			}
			past = 0.0f;
		}
		else
		{
			if (widthInPixels <= toCursor)
				++edit->scroll;
			past = toCursor;
		}
		if (!(widthInPixels <= past))
			break;
	}
	const int remaining = (int)strlen(&edit->buffer[edit->scroll]);
	edit->drawWidth = edit->cursor - edit->scroll;
	if (0.0f < widthInPixels)
	{
		while (edit->drawWidth < remaining &&
		       (float)R_TextWidth(localClientNum, &edit->buffer[edit->scroll], edit->drawWidth + 1, font) * normScale <
		           widthInPixels)
			++edit->drawWidth;
	}
}
#endif
