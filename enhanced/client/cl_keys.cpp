// client/cl_keys.cpp, enhanced: what the console's keys need that the Store build dropped with them (P0026).
//
// The Store build has no console key handling, so none of its state: here, with the server's starting values (all
// in its .bss, zero), the input line's history position and the completion state Console_Key keeps between keys,
// and the console's character height (server 00D9703C, 16). And an input field with no width no longer hangs (P0110).
// Store build only.
#ifdef T6_STORE
#include "client/client.h"
#include "client/keycodes.h"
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

bool Field_Paste(LocalClientNum_t localClientNum, const ScreenPlacement *scrPlace, field_t *edit);
void CompleteCommand(LocalClientNum_t localClientNum);
bool Console_IsScrollUpKey(int key, int isShiftDown, int isCtrlDown);
bool Console_IsScrollDownKey(int key, int isShiftDown, int isCtrlDown);

void SCR_UpdateScreen();

// src: Store MP 1401A4A10, ZM 1401A78B0. Enhanced: P0117.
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
		{
			memmove(&edit->buffer[edit->cursor], &edit->buffer[edit->cursor + 1], len - edit->cursor);
			isModified = true;  // P0117 (B0070): as Backspace says
		}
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

// src: CoDMPServer_PC 004FF740 (not in the Store). Enhanced: P0117.
void Console_Key(LocalClientNum_t localClientNum, int key)
{
	const bool shouldCompleteCmd = s_shouldCompleteCmd;
	const int isShiftDown = playerKeys[localClientNum].keys[K_SHIFT].down;
	const int isCtrlDown = playerKeys[localClientNum].keys[K_CTRL].down;
	const int isAltDown = playerKeys[localClientNum].keys[K_ALT].down;
	s_shouldCompleteCmd = true;
	if (key == 'l')
	{
		if (isCtrlDown)
		{
			Cbuf_AddText(localClientNum, "clear\n");
			return;
		}
	}
	else if (key == K_ENTER || key == K_KP_ENTER)
	{
		if (Con_CommitToAutoComplete())
			return;
		Com_Printf(0, "]%s\n", g_consoleField.buffer);
		if (g_consoleField.buffer[0] == '\\' || g_consoleField.buffer[0] == '/')
		{
			Cbuf_AddText(localClientNum, &g_consoleField.buffer[1]);
			Cbuf_AddText(localClientNum, "\n");
		}
		else if (CL_AllLocalClientsDisconnected() && I_strnicmp(g_consoleField.buffer, "quit", 4) &&
		         I_strnicmp(g_consoleField.buffer, "kill", 4))
		{
			Cbuf_AddText(localClientNum, g_consoleField.buffer);
			Cbuf_AddText(localClientNum, "\n");
		}
		else
		{
			if (!g_consoleField.buffer[0])
				return;
			// P0117 (B0072): an rcon line is not said to everyone, and is run; the original dropped it
			if (I_strncmp(g_consoleField.buffer, "rcon", 4))
				Cbuf_AddText(localClientNum, "cmd say ");
			Cbuf_AddText(localClientNum, g_consoleField.buffer);
			Cbuf_AddText(localClientNum, "\n");
		}
		if (g_consoleField.buffer[0])
		{
			historyEditLines[nextHistoryLine % COMMAND_HISTORY] = g_consoleField;
			++nextHistoryLine;
			historyLine = nextHistoryLine;
		}
		Field_Clear(&g_consoleField);
		g_consoleField.widthInPixels = g_console_field_width;
		g_consoleField.charHeight = g_console_char_height;
		g_consoleField.fixedSize = 1;
		if (CL_AllLocalClientsDisconnected())
			SCR_UpdateScreen();
		return;
	}
	else if (key == K_TAB)
	{
		if (shouldCompleteCmd)
			CompleteCommand(localClientNum);
		else
			Con_CycleAutoComplete(isShiftDown ? -1 : 1);
		s_shouldCompleteCmd = false;
		return;
	}
	else if (key == K_UPARROW)
	{
		if (isCtrlDown)
		{
			Con_CycleAutoComplete(-1);
			return;
		}
	}
	else if (key == K_DOWNARROW && isCtrlDown)
	{
		Con_CycleAutoComplete(1);
		return;
	}
	if (Console_IsScrollUpKey(key, isShiftDown, isCtrlDown))
	{
		if (nextHistoryLine - historyLine < COMMAND_HISTORY && historyLine > 0)
			--historyLine;
		g_consoleField = historyEditLines[historyLine % COMMAND_HISTORY];
		Field_AdjustScroll(localClientNum, &scrPlaceFull, &g_consoleField);
		Con_AllowAutoCompleteCycling(false);
		return;
	}
	if (Console_IsScrollDownKey(key, isShiftDown, isCtrlDown))
	{
		if (Con_CycleAutoComplete(1) || historyLine == nextHistoryLine)
			return;
		++historyLine;
		g_consoleField = historyEditLines[historyLine % COMMAND_HISTORY];
		Field_AdjustScroll(localClientNum, &scrPlaceFull, &g_consoleField);
		return;
	}
	if (key == K_PGUP)
	{
		Con_PageUp();
		return;
	}
	if (key == K_PGDN)
	{
		Con_PageDown();
		return;
	}
	if (key == K_MWHEELUP)
	{
		Con_PageUp();
		if (isCtrlDown)
		{
			Con_PageUp();
			Con_PageUp();
		}
		return;
	}
	if (key == K_MWHEELDOWN)
	{
		Con_PageDown();
		if (isCtrlDown)
		{
			Con_PageDown();
			Con_PageDown();
		}
		return;
	}
	if (key == K_HOME || key == K_END)
	{
		if (isCtrlDown)
		{
			if (key == K_HOME)
				Con_Top();
			else
				Con_Bottom();
			return;
		}
		if (!isAltDown && !isShiftDown)
			Con_CommitToAutoComplete();
	}
	else if (key == K_DEL || key == K_ESCAPE)
	{
		if (Con_CancelAutoComplete())
			return;
	}
	else if (key == K_RIGHTARROW || key == K_KP_RIGHTARROW || key == K_LEFTARROW || key == K_KP_LEFTARROW)
	{
		Con_CommitToAutoComplete();
	}
	else if (key != K_BACKSPACE && !isCtrlDown && !isAltDown && !isShiftDown)
	{
		Con_CommitToAutoComplete();
	}
	if (Field_KeyDownEvent(localClientNum, &scrPlaceFull, &g_consoleField, key))
		Con_AllowAutoCompleteCycling(true);
}
#endif
