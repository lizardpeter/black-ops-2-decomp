// client/cl_keys.cpp (CoDMPServer_PC: cl_keys.obj)
//
// Key bindings, catchers and the input field (the console's input line, chat). The Store build keeps the bindings and
// chat but was linked without the console, so of the field's functions only what chat uses is in it.
#define T6_ASSERT_DIR "c:\\t6\\code\\src\\client\\"
#define T6_ASSERT_FILE T6_ASSERT_DIR "cl_keys.cpp"
#define T6_SOURCE "client/cl_keys.cpp"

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

char *Sys_GetClipboardData();               // win32/win_shared.cpp
void Sys_FreeClipboardData(char *data);     // win32/win_shared.cpp
int SEH_PrintStrlen(const char *string);    // stringed/stringed_hooks.cpp
void SCR_UpdateScreen();                     // client_mp/cl_scrn_mp.cpp
bool DevGui_IsActive();                      // devgui/devgui.cpp
void UI_KeyEvent(LocalClientNum_t localClientNum, int key, int down);  // ui/ui_main.cpp
void PIXBeginNamedEvent(int color, const char *name, ...);           // gfx_d3d/r_utils.cpp
extern "C" __declspec(dllimport) int __stdcall D3DPERF_EndEvent();

// The completion for the line being typed is offered again after a key that isn't Tab.
T6_STATIC bool s_shouldCompleteCmd T6_AT("", "s_shouldCompleteCmd");

// Completion: what is being completed, and what FindMatches found for it among the commands and dvars.
T6_STATIC const char *s_completionString T6_AT("", "s_completionString");
T6_STATIC char s_shortestMatch[1024] T6_AT("", "s_shortestMatch");  // the matches' common start
T6_STATIC int s_matchCount T6_AT("", "s_matchCount");
T6_STATIC int s_prefixMatchCount T6_AT("", "s_prefixMatchCount");  // matches that start with the string
T6_STATIC bool s_hasExactMatch T6_AT("", "s_hasExactMatch");       // s_shortestMatch is a whole name

// cl_console.cpp
extern bool con_ignoreMatchPrefixOnly;  // count every match as a prefix match regardless of con_matchPrefixOnly
extern int con_inputMaxMatchesShown;
extern const dvar_t *con_matchPrefixOnly;
const char *Con_TokenizeInput();
bool Con_IsAutoCompleteMatch(const char *query, const char *matchToText, int matchTextLen);
bool Con_IsDvarCommand(const char *cmd);
bool Con_AnySpaceAfterCommand();
bool Con_HasTooManyMatchesToShow();
void Con_AutoCompleteFromList(const char **const strings, unsigned int stringCount, const char *prefix,
                              char *const completed, unsigned int sizeofCompleted);  // const: the original's mangling

// cmd.cpp
int Cmd_Argc();
void Cmd_EndTokenizedString();
void Cmd_ForEach(void (*callback)(const char *));
const char **Cmd_GetAutoCompleteFileList(const char *cmdName, int *fileCount, int allocTrackType);

void Sys_FreeFileList(char **list);  // universal/com_files.cpp (FS_FreeFileList)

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

void CL_DrawTextWithCursor(const ScreenPlacement *scrPlace, const char *text, int maxChars, Font_s *font, float x,
                           float y, int horzAlign, int vertAlign, float xScale, float yScale, const vec4_t &color,
                           int style, int cursorPos, char cursor);  // client_mp/cl_cgame_mp.cpp

// 004FEDE0  client/cl_keys.cpp:460
// str (drawLen characters) where the field is, in white, its cursor at cursorPos: in the field's UI font at its
// height (scaled for split screen when aligned to the full screen), or in the console font when fixed size. The
// cursor is '|', or '_' in overstrike mode.
void Field_DrawTextOverride(LocalClientNum_t localClientNum, const field_t *edit, int x, int y, int horzAlign,
                            int vertAlign, const char *str, int drawLen, int cursorPos, bool fullUnsafe)
{
	assert_at(471, drawLen > 0);
	const ScreenPlacement *scrPlace = fullUnsafe ? &scrPlaceFullUnsafe : ScrPlace_GetView(localClientNum);
	Font_s *font;
	float xScale;
	float yScale;
	int style;
	char cursor;
	if (edit->fixedSize)
	{
		font = cls.consoleFont;
		xScale = 1.0f;
		yScale = 1.0f;
		cursor = playerKeys[localClientNum].overstrikeMode ? '_' : '|';
		style = 0;
	}
	else
	{
		const float scale = edit->charHeight * (1.0f / 48.0f);
		font = UI_GetFontHandle(scrPlace, 0, scale);
		xScale = yScale = R_NormalizedTextScale(font, scale);
		if (vertAlign == 5)
		{
			xScale = ScrPlace_HiResGetScaleX() * (xScale * cg_hudSplitscreenScale) * scrPlace->scaleVirtualToReal[0];
			yScale = ScrPlace_HiResGetScaleX() * (cg_hudSplitscreenScale * yScale) * scrPlace->scaleVirtualToReal[1];
		}
		cursor = playerKeys[localClientNum].overstrikeMode ? '_' : '|';
		style = 3;
	}
	const int fontHeight = R_TextHeight(font);
	CL_DrawTextWithCursor(scrPlace, str, drawLen, font, (float)x, (float)fontHeight * yScale + (float)y, horzAlign,
	                      vertAlign, xScale, yScale, colorWhite, style, cursorPos, cursor);
}

// 004FEFA0  client/cl_keys.cpp:530
// The field's visible text (from its scroll, at most its draw width) with the cursor.
void Field_Draw(LocalClientNum_t localClientNum, field_t *edit, int x, int y, int horzAlign, int vertAlign,
                bool fullUnsafe)
{
	char str[1024];
	if (!edit->drawWidth)
		edit->drawWidth = 256;
	assertf_at(537, (edit->scroll >= 0), "(edit->scroll) = %i", edit->scroll);
	I_strncpyz(str, &edit->buffer[edit->scroll], 256 - edit->scroll);
	Field_DrawTextOverride(localClientNum, edit, x, y, horzAlign, vertAlign, str, edit->drawWidth,
	                       edit->cursor - edit->scroll, fullUnsafe);
}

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

// 004FD4F0  client/cl_keys.cpp:827
// Cmd_ForEach's and Dvar_ForEachName's callback: counts a name matching what is being completed, and narrows the
// matches' common start. A match counts as a prefix match when it starts with the string, or always while
// con_matchPrefixOnly is set and not ignored; while there are prefix matches only they narrow the common start.
void FindMatches(const char *s)
{
	const int len = (int)strlen(s_completionString);
	if (!Con_IsAutoCompleteMatch(s, s_completionString, len))
		return;
	bool isPrefixMatch;
	if ((!con_ignoreMatchPrefixOnly && Dvar_GetBool(con_matchPrefixOnly)) || !I_strnicmp(s, s_completionString, len))
	{
		++s_prefixMatchCount;
		isPrefixMatch = true;
	}
	else
	{
		isPrefixMatch = false;
	}
	++s_matchCount;
	if (s_matchCount == 1 || (isPrefixMatch && s_prefixMatchCount == 1))
	{
		I_strncpyz(s_shortestMatch, s, sizeof(s_shortestMatch));
		s_hasExactMatch = true;
	}
	else if (!s_prefixMatchCount)
	{
		I_strncpyz(s_shortestMatch, s_completionString, sizeof(s_shortestMatch));
		s_hasExactMatch = false;
	}
	else if (isPrefixMatch)
	{
		int i;
		for (i = 0; s[i]; i++)
		{
			if (tolower(s_shortestMatch[i]) != tolower(s[i]))
				break;
		}
		if (s[i] && (!s_hasExactMatch || s_shortestMatch[i]))
		{
			s_shortestMatch[i] = 0;
			s_hasExactMatch = false;
		}
		else
		{
			s_shortestMatch[i] = 0;
			s_hasExactMatch = true;
		}
	}
}

// 004FD660  client/cl_keys.cpp:876
// Cmd_ForEach's and Dvar_ForEachName's callback: prints a name containing the common start, only names starting
// with it unless con_matchPrefixOnly is set and ignored.
void PrintMatches(const char *s)
{
	if (!con_ignoreMatchPrefixOnly || !Dvar_GetBool(con_matchPrefixOnly))
	{
		if (I_strnicmp(s, s_shortestMatch, (int)strlen(s_shortestMatch)))
			return;
	}
	if (I_stristr(s, s_shortestMatch))
		Com_Printf(0, "    %s\n", s);
}

// 004FD6E0  client/cl_keys.cpp:888
// Appends the tokenized line's arguments to the console's line, each after a space, quoted if it has a space.
void keyConcatArgs()
{
	for (int i = 1; i < Cmd_Argc(); i++)
	{
		I_strncat(g_consoleField.buffer, sizeof(g_consoleField.buffer), " ");
		const char *arg;
		for (arg = Cmd_Argv(i); *arg; arg++)
		{
			if (*arg == ' ')
			{
				I_strncat(g_consoleField.buffer, sizeof(g_consoleField.buffer), "\"");
				break;
			}
		}
		I_strncat(g_consoleField.buffer, sizeof(g_consoleField.buffer), Cmd_Argv(i));
		if (*arg == ' ')
			I_strncat(g_consoleField.buffer, sizeof(g_consoleField.buffer), "\"");
	}
}

// 004FD790  client/cl_keys.cpp:931 (replaceCount in EDI: link-time code generation)
// Replaces the last replaceCount characters of the console's line (trailing spaces aside) with the replacement.
void ReplaceConsoleInputArgument(int replaceCount, const char *replacement)
{
	assert_at(935, replacement);
	if (!*replacement)
		return;
	int cmdLineLen = (int)strlen(g_consoleField.buffer);
	while (cmdLineLen && isspace(g_consoleField.buffer[cmdLineLen - 1]))
		--cmdLineLen;
	assertf_at(942, replaceCount < cmdLineLen, "%s",
	           va("%s: %i, %i", g_consoleField.buffer, replaceCount, cmdLineLen));
	I_strncpyz(&g_consoleField.buffer[cmdLineLen - replaceCount], replacement,
	           (int)sizeof(g_consoleField.buffer) - (cmdLineLen - replaceCount));
}

// 004FD850  client/cl_keys.cpp:950
// Completes a command's file argument from the files its auto-complete directory lists, without the extension.
void CompleteCmdArgument()
{
	const char *cmdName = Con_TokenizeInput();
	const char *prefix = Cmd_Argv(1);
	if (!*prefix)
	{
		Cmd_EndTokenizedString();
		return;
	}
	int fileCount;
	const char **files = Cmd_GetAutoCompleteFileList(cmdName, &fileCount, 12);
	Cmd_EndTokenizedString();
	if (!fileCount)
		return;
	char arg[256];
	Con_AutoCompleteFromList(files, fileCount, prefix, arg, sizeof(arg));
	Sys_FreeFileList((char **)files);
	Com_StripExtension(arg, arg);
	ReplaceConsoleInputArgument((int)strlen(prefix), arg);
}

// 004FD920  client/cl_keys.cpp:980
// Completes an enum dvar's value from its domain.
void CompleteDvarArgument()
{
	const dvar_t *dvar = Dvar_FindVar(Con_TokenizeInput());
	assert_at(988, dvar);
	if (Dvar_GetType(dvar) != DVAR_TYPE_ENUM)
	{
		Cmd_EndTokenizedString();
		return;
	}
	const char *prefix = Cmd_Argv(1);
	if (*prefix)
	{
		char dvarValue[256];
		const unsigned int stringCount = Dvar_GetDomainEnumStringCount(dvar);
		const char **strings = Dvar_GetDomainEnumStrings(dvar);
		Con_AutoCompleteFromList(strings, stringCount, prefix, dvarValue, sizeof(dvarValue));
		ReplaceConsoleInputArgument((int)strlen(prefix), dvarValue);
	}
	Cmd_EndTokenizedString();
}

// 004FDA00  client/cl_keys.cpp:1006 (matchLenAfterCmds in ESI: link-time code generation)
// Finds the matches among the commands (when searched) and then the dvars; the common start's length after each.
void UpdateMatches(bool searchCmds, int *matchLenAfterCmds, int *matchLenAfterDvars)
{
	s_matchCount = 0;
	s_prefixMatchCount = 0;
	s_shortestMatch[0] = 0;
	if (searchCmds)
	{
		Cmd_ForEach(FindMatches);
		*matchLenAfterCmds = (int)strlen(s_shortestMatch);
	}
	else
	{
		*matchLenAfterCmds = 0;
	}
	Dvar_ForEachName(FindMatches);
	*matchLenAfterDvars = (int)strlen(s_shortestMatch);
}

// 004FDA80  client/cl_keys.cpp:1025
// Tab on the console's line: completes the command or dvar name (or, after a dvar's name, an enum dvar's value) to
// the matches' common start, as a command (a backslash first). With one match, or an exact one followed by a space,
// it goes on to a space or to the argument; with several it lists them unless there are too many. With
// con_matchPrefixOnly set, matches that only contain the string count too while there are few enough to show.
void CompleteCommand(LocalClientNum_t localClientNum)
{
	const char *originalCommand = Con_TokenizeInput();
	s_completionString = originalCommand;
	s_shortestMatch[0] = 0;
	s_matchCount = 0;
	s_prefixMatchCount = 0;
	if (!*s_completionString)
	{
		Cmd_EndTokenizedString();
		return;
	}
	bool isDvarCommand;
	if (Cmd_Argc() > 1 && Con_IsDvarCommand(s_completionString))
	{
		isDvarCommand = true;
		s_completionString = Cmd_Argv(1);
	}
	else
	{
		isDvarCommand = false;
	}
	int matchLenAfterCmds = 0;
	int matchLenAfterDvars = 0;
	if (Dvar_GetBool(con_matchPrefixOnly))
	{
		con_ignoreMatchPrefixOnly = true;
		UpdateMatches(!isDvarCommand, &matchLenAfterCmds, &matchLenAfterDvars);
		if (s_matchCount > con_inputMaxMatchesShown)
		{
			con_ignoreMatchPrefixOnly = false;
			UpdateMatches(!isDvarCommand, &matchLenAfterCmds, &matchLenAfterDvars);
			if (!s_matchCount)
			{
				con_ignoreMatchPrefixOnly = true;
				UpdateMatches(!isDvarCommand, &matchLenAfterCmds, &matchLenAfterDvars);
			}
		}
	}
	else
	{
		con_ignoreMatchPrefixOnly = false;
		UpdateMatches(!isDvarCommand, &matchLenAfterCmds, &matchLenAfterDvars);
	}
	if (!s_matchCount)
	{
		Cmd_EndTokenizedString();
		return;
	}
	const field_t savedField = g_consoleField;
	bool useExactMatch;
	if (isDvarCommand || s_matchCount == 1 || (s_hasExactMatch && Con_AnySpaceAfterCommand()))
	{
		useExactMatch = true;
		if (isDvarCommand)
			Com_sprintf(g_consoleField.buffer, sizeof(g_consoleField.buffer), "\\%s %s", originalCommand,
			            s_shortestMatch);
		else
			Com_sprintf(g_consoleField.buffer, sizeof(g_consoleField.buffer), "\\%s", s_shortestMatch);
	}
	else
	{
		useExactMatch = false;
		Com_sprintf(g_consoleField.buffer, sizeof(g_consoleField.buffer), "\\%s", s_shortestMatch);
	}
	g_consoleField.cursor = (int)strlen(g_consoleField.buffer);
	// the rest of the line as typed: after the completed string where it is found, else the arguments re-joined
	const char *rest = strstr(savedField.buffer, s_completionString);
	if (rest)
		I_strncat(g_consoleField.buffer, sizeof(g_consoleField.buffer), rest + strlen(s_completionString));
	else
		keyConcatArgs();
	if (useExactMatch)
	{
		if (!isDvarCommand)
		{
			if (Cmd_Argc() == 1)
				I_strncat(g_consoleField.buffer, sizeof(g_consoleField.buffer), " ");
			else if (Cmd_Argc() == 2)
			{
				if (matchLenAfterCmds == matchLenAfterDvars)
					CompleteCmdArgument();
				else
					CompleteDvarArgument();
			}
		}
		g_consoleField.cursor = (int)strlen(g_consoleField.buffer);
	}
	else if (Con_HasTooManyMatchesToShow())
	{
		Com_Printf(0, "]%s\n", g_consoleField.buffer);
		Cmd_ForEach(PrintMatches);
		Dvar_ForEachName(PrintMatches);
	}
	Cmd_EndTokenizedString();
	Field_AdjustScroll(localClientNum, &scrPlaceFull, &g_consoleField);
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
