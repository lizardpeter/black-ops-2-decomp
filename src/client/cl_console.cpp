// client/cl_console.cpp (CoDMPServer_PC: cl_console.obj)
//
// The developer console: its output window, the input line's completion, and the HUD message windows (game
// messages, mini console, errors). So far paging, the completion state and its helpers. The Store build keeps the
// message windows but was linked without the console.
#define T6_ASSERT_DIR "c:\\t6\\code\\src\\client\\"
#define T6_ASSERT_FILE T6_ASSERT_DIR "cl_console.cpp"
#define T6_SOURCE "client/cl_console.cpp"

#include "client/cl_console.h"
#include "qcommon/qcommon.h"
#include "universal/dvar.h"
#include "universal/q_shared.h"
#include "universal/win_common.h"
#include "gfx_d3d/r_font.h"
#include "ui/ui.h"
#include "t6_static.h"

#include <ctype.h>
#include <math.h>
#include <string.h>

int SEH_PrintStrlen(const char *string);         // stringed/stringed_hooks.cpp
void Cmd_TokenizeStringNoEval(const char *text);  // qcommon/cmd.cpp
void Cmd_EndTokenizedString();                    // qcommon/cmd.cpp

T6_STATIC Console con T6_AT("", "con");
T6_STATIC ConDrawInputGlob conDrawInputGlob T6_AT("", "conDrawInputGlob");

extern bool con_ignoreMatchPrefixOnly;
extern int con_inputMaxMatchesShown;
extern const dvar_t *con_matchPrefixOnly;

const char *Con_TokenizeInput();
bool Con_AnySpaceAfterCommand();
void Con_AutoCompleteFromList(const char **const strings, unsigned int stringCount, const char *prefix,
                              char *const completed, unsigned int sizeofCompleted);
bool Con_IsAutoCompleteMatch(const char *query, const char *matchToText, int matchTextLen);
bool Con_HasTooManyMatchesToShow();
bool Con_IsDvarCommand(const char *cmd);
bool Con_IsActive(LocalClientNum_t localClientNum);
void Con_ClearNotify(LocalClientNum_t localClientNum);
void Con_ClearMessageWindow(MessageWindow *msgwnd);  // the window in ESI (link-time code generation)
void Con_UpdateNotifyLine(LocalClientNum_t localClientNum, int channel, bool lineFeed, int flags);  // flags in ESI
void Con_DrawInput(LocalClientNum_t localClientNum);
void Con_DrawOuputWindow();
void Con_CheckResize();
void Con_DrawSolidConsole(LocalClientNum_t localClientNum);

// 004F8DC0  client/cl_console.cpp:213
// Opens or closes the console (the console key): a fresh line at the console's size, no completion shown, the
// output hidden until toggled.
void Con_ToggleConsole()
{
	Field_Clear(&g_consoleField);
	Con_CancelAutoComplete();
	g_consoleField.widthInPixels = g_console_field_width;
	clientUIActives[0].keyCatchers ^= KEYCATCH_CONSOLE;
	g_consoleField.charHeight = g_console_char_height;
	g_consoleField.fixedSize = 1;
	con.outputVisible = false;
}

// 004F3F50  client/cl_console.cpp:566
// The console's screen rectangle (4 virtual pixels in from the edges, floored) and, with its font loaded, how many
// output lines and pixels across fit in it (room for the input line, the borders and the scroll bar kept).
void Con_CheckResize()
{
	con.screenMin.v[0] = (float)floor(ScrPlace_ApplyX(&scrPlaceFullUnsafe, 4.0f, 1));
	con.screenMin.v[1] = (float)floor(ScrPlace_ApplyY(&scrPlaceFullUnsafe, 4.0f, 1));
	con.screenMax.v[0] = (float)floor(ScrPlace_ApplyX(&scrPlaceFullUnsafe, -4.0f, 3));
	con.screenMax.v[1] = (float)floor(ScrPlace_ApplyY(&scrPlaceFullUnsafe, -4.0f, 3));
	if (!cls.consoleFont)
	{
		con.fontHeight = 0;
		con.visibleLineCount = 0;
		con.visiblePixelWidth = 0;
		return;
	}
	con.fontHeight = R_TextHeight(cls.consoleFont);
	assert_at(584, con.fontHeight > 0);
	const int visibleLineCount =
		(int)(con.screenMax.v[1] - con.screenMin.v[1] - (float)(con.fontHeight * 2) - 24.0f) / con.fontHeight;
	con.visiblePixelWidth = (int)(con.screenMax.v[0] - con.screenMin.v[0] - 10.0f - 18.0f);
	con.visibleLineCount = visibleLineCount;
}

// 004F5900  client/cl_console.cpp:1778
// The longest start the strings beginning with the prefix share (case-insensitively for the prefix, exactly after
// it), or empty when none does.
void Con_AutoCompleteFromList(const char **const strings, unsigned int stringCount, const char *prefix,
                              char *const completed, unsigned int sizeofCompleted)
{
	const int prefixLen = (int)strlen(prefix);
	*completed = 0;
	for (unsigned int i = 0; i < stringCount; i++)
	{
		const char *string = strings[i];
		if (I_strnicmp(prefix, string, prefixLen))
			continue;
		if (!*completed)
		{
			I_strncpyz(completed, string, sizeofCompleted);
			continue;
		}
		int len = prefixLen;
		while (string[len] == completed[len] && completed[len])
			++len;
		completed[len] = 0;
	}
}

// 004F59A0  client/cl_console.cpp:1805
// Tokenizes the console's line; its command, without a leading slash or backslash or spaces after it. The caller
// ends the tokenized string.
const char *Con_TokenizeInput()
{
	Cmd_TokenizeStringNoEval(g_consoleField.buffer);
	const char *cmd = Cmd_Argv(0);
	if (*cmd == '\\' || *cmd == '/')
		++cmd;
	while (isspace(*cmd))
		++cmd;
	return cmd;
}

// 004F59F0  client/cl_console.cpp:1821
// Whether the console's line has a space after its first word (leading spaces skipped).
bool Con_AnySpaceAfterCommand()
{
	int i = 0;
	while (isspace(g_consoleField.buffer[i]))
		++i;
	for (const char *c = &g_consoleField.buffer[i]; *c; c++)
	{
		if (isspace(*c))
			return true;
	}
	return false;
}

// 004F6210  client/cl_console.cpp:2029
// Whether query matches the first matchTextLen characters of matchToText: as a prefix while con_matchPrefixOnly is
// set (and not ignored), otherwise anywhere in it, case-insensitively: with con_matchPrefixOnly set but ignored as
// a run of characters (a partial match restarts on a mismatch), otherwise its characters in order with anything
// between (drawn by Con_GetAutoCompleteColorCodedStringDiscontiguous).
bool Con_IsAutoCompleteMatch(const char *query, const char *matchToText, int matchTextLen)
{
	assert_at(2034, query);
	assert_at(2035, matchToText);
	assert_at(2036, matchTextLen);
	const bool matchPrefixOnly = Dvar_GetBool(con_matchPrefixOnly);
	if (!con_ignoreMatchPrefixOnly && matchPrefixOnly)
		return I_strnicmp(query, matchToText, matchTextLen) == 0;
	int matched = 0;
	int next = tolower(*matchToText);
	for (; *query; query++)
	{
		if (tolower(*query) == next)
		{
			if (++matched == matchTextLen)
				return true;
			next = tolower(matchToText[matched]);
		}
		else if (matchPrefixOnly && matched)
		{
			matched = 0;
			next = tolower(*matchToText);
		}
	}
	return false;
}

// 004F7140  client/cl_console.cpp:2358
bool Con_HasTooManyMatchesToShow()
{
	return conDrawInputGlob.matchCount > con_inputMaxMatchesShown;
}

// 004F7160  client/cl_console.cpp:2364
// The commands whose first argument is a dvar's name.
bool Con_IsDvarCommand(const char *cmd)
{
	return !I_stricmp(cmd, "set") || !I_stricmp(cmd, "seta") || !I_stricmp(cmd, "sets") ||
	       !I_stricmp(cmd, "reset") || !I_stricmp(cmd, "toggle") || !I_stricmp(cmd, "togglep");
}

// 004F71E0  client/cl_console.cpp:2529
// Steps the completion choice through the matches, wrapping, when cycling is allowed and there are between two and
// con_inputMaxMatchesShown matches (and not an exact one with a space after the command). True when it stepped.
bool Con_CycleAutoComplete(int step)
{
	if (!conDrawInputGlob.mayAutoComplete || conDrawInputGlob.matchCount <= 1 ||
	    conDrawInputGlob.matchCount >= con_inputMaxMatchesShown ||
	    (conDrawInputGlob.hasExactMatch && Con_AnySpaceAfterCommand()))
		return false;
	conDrawInputGlob.matchIndex += step;
	if (conDrawInputGlob.matchIndex < 0)
		conDrawInputGlob.matchIndex = conDrawInputGlob.matchCount - 1;
	else if (conDrawInputGlob.matchIndex >= conDrawInputGlob.matchCount)
		conDrawInputGlob.matchIndex = 0;
	return true;
}

// 004F7250  client/cl_console.cpp:2575
// Drops the completion choice shown; true when there was one.
bool Con_CancelAutoComplete()
{
	if (conDrawInputGlob.matchIndex < 0 || !conDrawInputGlob.autoCompleteChoice[0])
		return false;
	conDrawInputGlob.matchIndex = -1;
	conDrawInputGlob.autoCompleteChoice[0] = 0;
	return true;
}

// 004F7280  client/cl_console.cpp:2588
void Con_AllowAutoCompleteCycling(bool isAllowed)
{
	conDrawInputGlob.mayAutoComplete = isAllowed;
}

// 004FA140  client/cl_console.cpp:2550
// Puts the completion choice shown into the line (after the command for a dvar command), then a space, and drops
// the choice. True when there was one.
bool Con_CommitToAutoComplete()
{
	if (conDrawInputGlob.matchIndex < 0 || !conDrawInputGlob.autoCompleteChoice[0])
		return false;
	const char *cmd = Con_TokenizeInput();
	if (Con_IsDvarCommand(cmd))
		Com_sprintf(g_consoleField.buffer, sizeof(g_consoleField.buffer), "%s %s", cmd,
		            conDrawInputGlob.autoCompleteChoice);
	else
		strcpy(g_consoleField.buffer, conDrawInputGlob.autoCompleteChoice);
	Cmd_EndTokenizedString();
	g_consoleField.cursor = (int)strlen(g_consoleField.buffer);
	g_consoleField.buffer[g_consoleField.cursor] = ' ';
	++g_consoleField.cursor;
	g_consoleField.buffer[g_consoleField.cursor] = 0;
	g_consoleField.drawWidth = SEH_PrintStrlen(g_consoleField.buffer);
	Con_CancelAutoComplete();
	return true;
}

// 004F86E0  client/cl_console.cpp:3186
void Con_ToggleConsoleOutput()
{
	con.outputVisible = !con.outputVisible;
}

// 004FA210  client/cl_console.cpp:3306 (localClientNum in EDI: link-time code generation)
// The open console: a line still being printed is finished first (so the output scrolls on with it if it was at
// the bottom); the output window when shown, then the input line. The output hides once the console has closed.
void Con_DrawSolidConsole(LocalClientNum_t localClientNum)
{
	Sys_EnterCriticalSection(CRITSECT_CONSOLE);
	if (con.lineOffset)
	{
		Con_UpdateNotifyLine(localClientNum, con.prevChannel, true, 0);
		con.lineOffset = 0;
		if (con.displayLineOffset == con.consoleWindow.activeLineCount - 1)
			++con.displayLineOffset;
	}
	Sys_LeaveCriticalSection(CRITSECT_CONSOLE);
	if (!Key_IsCatcherActive(localClientNum, KEYCATCH_CONSOLE))
	{
		con.outputVisible = false;
		Con_DrawInput(localClientNum);
		return;
	}
	if (con.outputVisible)
		Con_DrawOuputWindow();
	Con_DrawInput(localClientNum);
}

// 004FA290  client/cl_console.cpp:3336
void Con_DrawConsole(LocalClientNum_t localClientNum)
{
	Con_CheckResize();
	if (Key_IsCatcherActive(localClientNum, KEYCATCH_CONSOLE))
		Con_DrawSolidConsole(localClientNum);
}

// 004F8B80  client/cl_console.cpp:3346
// Scrolls the output back two lines, no further than a full window from the top.
void Con_PageUp()
{
	con.displayLineOffset -= 2;
	if (con.displayLineOffset < con.visibleLineCount)
	{
		con.displayLineOffset = con.visibleLineCount;
		if (con.consoleWindow.activeLineCount < con.visibleLineCount)
			con.displayLineOffset = con.consoleWindow.activeLineCount;
	}
}

// 004F8BB0  client/cl_console.cpp:3354
void Con_PageDown()
{
	const int offset = con.displayLineOffset + 2;
	con.displayLineOffset = offset < con.consoleWindow.activeLineCount ? offset : con.consoleWindow.activeLineCount;
}

// 004F8BD0  client/cl_console.cpp:3360
void Con_Top()
{
	con.displayLineOffset = con.consoleWindow.activeLineCount < con.visibleLineCount
	                            ? con.consoleWindow.activeLineCount
	                            : con.visibleLineCount;
}

// 004F8BF0  client/cl_console.cpp:3366
void Con_Bottom()
{
	con.displayLineOffset = con.consoleWindow.activeLineCount;
}

// 004F8C00  client/cl_console.cpp:3372
// Closes the console if it is open: a fresh line, no completion, and the HUD's notify lines, mini console and
// errors cleared.
void Con_Close(LocalClientNum_t localClientNum)
{
	// client/client.h:773's range check, then the client's flags read by index
	assertf_in("c:\\t6\\code\\src\\client_mp\\../client/client.h", 773,
	           (localClientNum >= 0 && localClientNum < 1), "(localClientNum) = %i", localClientNum);
	if (!(clientUIActives[localClientNum].flags & 2))
		return;
	Field_Clear(&g_consoleField);
	Con_CancelAutoComplete();
	Con_ClearNotify(localClientNum);
	Con_ClearMessageWindow(&con.messageBuffer[localClientNum].miniconWindow);
	Con_ClearMessageWindow(&con.messageBuffer[localClientNum].errorWindow);
	clientUIActives[0].keyCatchers &= ~KEYCATCH_CONSOLE;
}

// 004F8CB0  client/cl_console.cpp:3390
bool Con_IsActive(LocalClientNum_t localClientNum)
{
	return Key_IsCatcherActive(localClientNum, KEYCATCH_CONSOLE);
}
