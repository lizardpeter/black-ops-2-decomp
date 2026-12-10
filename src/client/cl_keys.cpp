// client/cl_keys.cpp (CoDMPServer_PC: cl_keys.obj)
//
// Key bindings, catchers and the input field (the console's input line, chat). The Store build keeps the bindings and
// chat but was linked without the console, so of the field's functions only what chat uses is in it.
#define T6_SOURCE "client/cl_keys.cpp"

#include "client/client.h"
#include "gfx_d3d/r_font.h"
#include "ui/ui.h"
#include "universal/q_shared.h"
#include "qcommon/qcommon.h"
#include "qcommon/threads.h"
#include "t6_static.h"

#include <ctype.h>
#include <string.h>

char *Sys_GetClipboardData();               // win32/win_shared.cpp
void Sys_FreeClipboardData(char *data);     // win32/win_shared.cpp
int SEH_PrintStrlen(const char *string);    // stringed/stringed_hooks.cpp
float R_NormalizedTextScale(Font_s *font, float scale);  // gfx_d3d/r_font.cpp
void SCR_UpdateScreen();                     // client_mp/cl_scrn_mp.cpp
bool DevGui_IsActive();                      // devgui/devgui.cpp
void UI_KeyEvent(LocalClientNum_t localClientNum, int key, int down);  // ui/ui_main.cpp
void PIXBeginNamedEvent(int color, const char *name, ...);           // gfx_d3d/r_utils.cpp
extern "C" __declspec(dllimport) int __stdcall D3DPERF_EndEvent();

// The completion for the line being typed is offered again after a key that isn't Tab.
T6_STATIC bool s_shouldCompleteCmd T6_AT("", "s_shouldCompleteCmd");

enum keyNum_t
{
	K_TAB = 9,
	K_ENTER = 13,
	K_ESCAPE = 27,
	K_BACKSPACE = 127,
	K_UPARROW = 0x9A,
	K_DOWNARROW = 0x9B,
	K_LEFTARROW = 0x9C,
	K_RIGHTARROW = 0x9D,
	K_ALT = 0x9E,
	K_CTRL = 0x9F,
	K_SHIFT = 0xA0,
	K_INS = 0xA1,
	K_DEL = 0xA2,
	K_PGDN = 0xA3,
	K_PGUP = 0xA4,
	K_HOME = 0xA5,
	K_END = 0xA6,
	K_KP_UPARROW = 0xB7,
	K_KP_LEFTARROW = 0xB9,
	K_KP_RIGHTARROW = 0xBB,
	K_KP_DOWNARROW = 0xBD,
	K_KP_ENTER = 0xBF,
	K_KP_INS = 0xC0,
	K_MWHEELDOWN = 0xCD,
	K_MWHEELUP = 0xCE,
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

// 004FE000  client/cl_keys.cpp:1161 (the key in EAX: link-time code generation)
// Up, keypad up, Shift with the wheel up, or Ctrl+P.
bool Console_IsScrollUpKey(int key, int isShiftDown, int isCtrlDown)
{
	if (key == K_MWHEELUP)
	{
		if (isShiftDown)
			return true;
	}
	else if (key == K_KP_UPARROW || key == K_UPARROW)
	{
		return true;
	}
	return tolower(key) == 'p' && isCtrlDown;
}

// 004FE050  client/cl_keys.cpp:1175 (the key in EAX: link-time code generation)
// Down, keypad down, Shift with the wheel down, or Ctrl+N.
bool Console_IsScrollDownKey(int key, int isShiftDown, int isCtrlDown)
{
	if (key == K_MWHEELDOWN)
	{
		if (isShiftDown)
			return true;
	}
	else if (key == K_KP_DOWNARROW || key == K_DOWNARROW)
	{
		return true;
	}
	return tolower(key) == 'n' && isCtrlDown;
}

// 004FF740  client/cl_keys.cpp:1196
// A key pressed with the console open. Ctrl+L clears the console. Enter runs the line: a line starting with a slash
// or backslash is a command, as is any line while every local client is disconnected (except one starting with quit
// or kill, which is said like the rest); otherwise the line is said in chat, unless it starts with rcon (B0072: then
// it is dropped). The line goes into the history and the field is cleared. Tab completes the line, or, pressed again,
// cycles the completions (back with Shift); Ctrl with up or down cycles them too. Up and down (and Ctrl+P, Ctrl+N,
// Shift with the wheel) walk the history; Page Up and Down and the wheel page the output, three times with Ctrl;
// Ctrl+Home and Ctrl+End go to its top and bottom. Delete and Escape cancel the completion shown, the arrows and a
// typed character (not with Alt, Shift or Ctrl) accept it. The rest goes to the field.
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
			if (I_strncmp(g_consoleField.buffer, "rcon", 4))
			{
				Cbuf_AddText(localClientNum, "cmd say ");
				Cbuf_AddText(localClientNum, g_consoleField.buffer);
				Cbuf_AddText(localClientNum, "\n");
			}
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

// 005014F0  client/cl_keys.cpp:3584 (localClientNum in ECX, the character in EAX: link-time code generation)
// A character typed into the console's line. A change lets the completions cycle again.
void CL_ConsoleCharEvent(LocalClientNum_t localClientNum, int key)
{
	if (Field_CharEvent(localClientNum, &scrPlaceFull, &g_consoleField, key))
		Con_AllowAutoCompleteCycling(true);
}

// 00501520  client/cl_keys.cpp:3592
// A typed character, to whatever has the keys: nothing while the developer GUI is up, and never the console key
// (` or ~); the console's line (backspace first cancels a completion shown), the chat line, the UI as a character
// event (0x400 set), or, with no catcher and disconnected, the console's line.
void CL_CharEvent(LocalClientNum_t localClientNum, int key)
{
	PIXBeginNamedEvent(-1, "CL_CharEvent");
	if (!DevGui_IsActive() && key != '`' && key != '~')
	{
		const int keyCatchers = CL_GetLocalClientUIGlobals(localClientNum)->keyCatchers;
		if (keyCatchers & KEYCATCH_CONSOLE)
		{
			if (key != 8 || !Con_CancelAutoComplete())
				CL_ConsoleCharEvent(localClientNum, key);
		}
		else if (keyCatchers & KEYCATCH_MESSAGE)
		{
			Field_CharEvent(localClientNum, ScrPlace_GetView(localClientNum), &playerKeys[localClientNum].chatField,
			                key);
		}
		else if (keyCatchers & KEYCATCH_UI)
		{
			UI_KeyEvent(localClientNum, key | 0x400, 1);
		}
		else if (CL_GetLocalClientConnectionState(localClientNum) == CA_DISCONNECTED)
		{
			CL_ConsoleCharEvent(localClientNum, key);
		}
	}
	if (Sys_IsRenderThread())
		D3DPERF_EndEvent();
}

// 004FEB60  client/cl_keys.cpp:3788 (inlined in the Store build)
// Whether any of mask's catchers (console, UI, chat, ...) takes the client's keys. No client: none.
bool Key_IsCatcherActive(LocalClientNum_t localClientNum, int mask)
{
	if (localClientNum == INVALID_LOCAL_CLIENT)
		return false;
	return (CL_GetLocalClientUIGlobals(localClientNum)->keyCatchers & mask) != 0;
}
