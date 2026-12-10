// client/cl_keys.cpp (CoDMPServer_PC: cl_keys.obj)
//
// Key bindings, catchers and the input field (the console's input line, chat). The Store build keeps the bindings and
// chat but was linked without the console, so of the field's functions only what chat uses is in it.
#define T6_SOURCE "client/cl_keys.cpp"

#include "client/client.h"
#include "gfx_d3d/r_font.h"
#include "ui/ui.h"
#include "universal/q_shared.h"

#include <ctype.h>
#include <string.h>

char *Sys_GetClipboardData();               // win32/win_shared.cpp
void Sys_FreeClipboardData(char *data);     // win32/win_shared.cpp
int SEH_PrintStrlen(const char *string);    // stringed/stringed_hooks.cpp
float R_NormalizedTextScale(Font_s *font, float scale);  // gfx_d3d/r_font.cpp

enum keyNum_t
{
	K_LEFTARROW = 0x9C,
	K_RIGHTARROW = 0x9D,
	K_CTRL = 0x9F,
	K_SHIFT = 0xA0,
	K_INS = 0xA1,
	K_DEL = 0xA2,
	K_HOME = 0xA5,
	K_END = 0xA6,
	K_KP_INS = 0xC0,
};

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
	// the cursor within the width (B0071: never ends for a width of 0 or less)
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

// 004FD490  client/cl_keys.cpp:627
// Types the clipboard's text into the field, a character at a time. False when the clipboard has no text.
bool Field_Paste(LocalClientNum_t localClientNum, const ScreenPlacement *scrPlace, field_t *edit)
{
	char *cbd = Sys_GetClipboardData();
	if (!cbd)
		return false;
	const int pasteLen = (int)strlen(cbd);
	for (int i = 0; i < pasteLen; i++)
		Field_CharEvent(localClientNum, scrPlace, edit, cbd[i]);
	Sys_FreeClipboardData(cbd);
	return true;
}

// 004FF050  client/cl_keys.cpp:661 (the field in ESI: link-time code generation)
// The field's editing keys: Shift+Insert pastes; Delete removes the character at the cursor; the arrows move the
// cursor (by words with Ctrl); Home or Ctrl+A and End or Ctrl+E go to either end; Insert toggles overstrike. True
// when the text changed, which only a paste reports (B0070: Delete changes it too). The scroll is adjusted once the UI
// has started.
bool Field_KeyDownEvent(LocalClientNum_t localClientNum, const ScreenPlacement *scrPlace, field_t *edit, int key)
{
	const int isCtrlDown = playerKeys[localClientNum].keys[K_CTRL].down;
	bool isModified = false;
	const int len = (int)strlen(edit->buffer);
	if ((key == K_INS || key == K_KP_INS) && playerKeys[localClientNum].keys[K_SHIFT].down)
	{
		isModified = Field_Paste(localClientNum, scrPlace, edit);
	}
	else if (key == K_DEL)
	{
		if (edit->cursor < len)
			memmove(&edit->buffer[edit->cursor], &edit->buffer[edit->cursor + 1], len - edit->cursor);
	}
	else if (key == K_RIGHTARROW)
	{
		if (edit->cursor < len)
			++edit->cursor;
		if (isCtrlDown)
		{
			while (edit->cursor < len && isalnum(edit->buffer[edit->cursor]))
				++edit->cursor;
			while (edit->cursor < len && !isalnum(edit->buffer[edit->cursor]))
				++edit->cursor;
		}
	}
	else if (key == K_LEFTARROW)
	{
		if (edit->cursor > 0)
			--edit->cursor;
		if (isCtrlDown)
		{
			while (edit->cursor > 0 && isalnum(edit->buffer[edit->cursor - 1]))
				--edit->cursor;
		}
		if (edit->cursor < edit->scroll)
			edit->scroll = edit->cursor;
	}
	else if (key == K_HOME || (tolower(key) == 'a' && isCtrlDown))
	{
		edit->cursor = 0;
	}
	else if (key == K_END || (tolower(key) == 'e' && isCtrlDown))
	{
		edit->cursor = len;
	}
	else if (key == K_INS)
	{
		playerKeys[localClientNum].overstrikeMode = !playerKeys[localClientNum].overstrikeMode;
	}
	if (cls.uiStarted)
		Field_AdjustScroll(localClientNum, scrPlace, edit);
	return isModified;
}

// 004FF400  client/cl_keys.cpp:740
// A typed character: Ctrl+V pastes, Ctrl+C clears, backspace deletes before the cursor, Ctrl+A goes to the start
// (without adjusting the scroll) and Ctrl+E to the end; a printable character is inserted, or overwritten in
// overstrike mode, unless it would make a special token with the one before it or the line is full. True when the
// text changed.
bool Field_CharEvent(LocalClientNum_t localClientNum, const ScreenPlacement *scrPlace, field_t *edit, int ch)
{
	const int len = (int)strlen(edit->buffer);
	bool changed;
	if (ch == 'v' - 'a' + 1)
	{
		changed = Field_Paste(localClientNum, scrPlace, edit);
	}
	else if (ch == 'c' - 'a' + 1)
	{
		Field_Clear(edit);
		changed = true;
	}
	else if (ch == 'h' - 'a' + 1)
	{
		changed = edit->cursor > 0;
		if (changed)
		{
			memmove(&edit->buffer[edit->cursor - 1], &edit->buffer[edit->cursor], len + 1 - edit->cursor);
			--edit->cursor;
		}
	}
	else if (ch == 'a' - 'a' + 1)
	{
		edit->cursor = 0;
		edit->scroll = 0;
		return false;
	}
	else if (ch == 'e' - 'a' + 1)
	{
		edit->cursor = len;
		changed = false;
	}
	else
	{
		if ((unsigned)(ch - ' ') > 0x5F)
			return false;
		if (edit->cursor && I_IsSpecialToken(va("%c%c", edit->buffer[edit->cursor - 1], ch)))
			return false;
		if (playerKeys[localClientNum].overstrikeMode)
		{
			if (edit->cursor == MAX_EDIT_LINE - 1)
				return false;
			edit->buffer[edit->cursor] = (char)ch;
		}
		else
		{
			if (len == MAX_EDIT_LINE - 1)
				return false;
			memmove(&edit->buffer[edit->cursor + 1], &edit->buffer[edit->cursor], len + 1 - edit->cursor);
			edit->buffer[edit->cursor] = (char)ch;
		}
		++edit->cursor;
		if (edit->cursor == len + 1)
			edit->buffer[edit->cursor] = 0;
		changed = true;
	}
	Field_AdjustScroll(localClientNum, scrPlace, edit);
	return changed;
}

// 004FEB60  client/cl_keys.cpp:3788 (inlined in the Store build)
// Whether any of mask's catchers (console, UI, chat, ...) takes the client's keys. No client: none.
bool Key_IsCatcherActive(LocalClientNum_t localClientNum, int mask)
{
	if (localClientNum == INVALID_LOCAL_CLIENT)
		return false;
	return (CL_GetLocalClientUIGlobals(localClientNum)->keyCatchers & mask) != 0;
}
