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
#include "stringed/stringed_hooks.h"
#include "cgame/cg_local.h"
#include "demo/demo.h"
#include "t6_static.h"

#include <ctype.h>
#include <stdio.h>
#include <math.h>
#include <string.h>

int SEH_PrintStrlen(const char *string);         // stringed/stringed_hooks.cpp
void Cmd_TokenizeStringNoEval(const char *text);  // qcommon/cmd.cpp
void Cmd_EndTokenizedString();                    // qcommon/cmd.cpp

T6_STATIC Console con T6_AT("", "con");
T6_STATIC ConDrawInputGlob conDrawInputGlob T6_AT("", "conDrawInputGlob");
T6_STATIC const vec4_t con_versionColor T6_AT("", "con_versionColor");  // yellow: the build line
T6_STATIC const vec4_t con_inputCommandMatchColor T6_AT("", "con_inputCommandMatchColor");
T6_STATIC const vec4_t con_inputDvarMatchColor T6_AT("", "con_inputDvarMatchColor");
T6_STATIC const vec4_t con_inputDvarValueColor T6_AT("", "con_inputDvarValueColor");
T6_STATIC const vec4_t con_inputDvarInfoColor T6_AT("", "con_inputDvarInfoColor");
T6_STATIC const vec4_t con_inputDvarInactiveValueColor T6_AT("", "con_inputDvarInactiveValueColor");
T6_STATIC const vec4_t con_inputDvarDescriptionColor T6_AT("", "con_inputDvarDescriptionColor");

extern const dvar_t *con_outputBarColor;
extern const dvar_t *con_outputSliderColor;
extern const dvar_t *con_outputWindowColor;
extern const dvar_t *con_inputHintBoxColor;
extern const dvar_t *con_inputBoxColor;
const char *Com_GetBuildName();                                                          // qcommon/common.cpp
bool Sys_IsMainThread();                                                                 // win32/win_main.cpp
bool Sys_IsRenderThread();                                                               // win32/win_main.cpp
void Cmd_ForEach(void (*callback)(const char *));                                         // qcommon/cmd.cpp
void Cmd_ForEach(LocalClientNum_t localClientNum, void (*callback)(LocalClientNum_t, const char *));
void Dvar_ForEachName(LocalClientNum_t localClientNum, void (*callback)(LocalClientNum_t, const char *));
int Cmd_Argc();                                                                          // qcommon/cmd.cpp
const char **Cmd_GetAutoCompleteFileList(const char *cmdName, int *fileCount, int allocTrackType);  // qcommon/cmd.cpp
void Sys_FreeFileList(char **list);                                                      // universal/com_files.cpp
extern "C" void qsort(void *base, unsigned int num, unsigned int width,
                      int(__cdecl *compare)(const void *, const void *));                  // the original's CRT

void Dvar_GetVec4(const dvar_t *dvar, vec4_t &result);                                  // universal/dvar.cpp
void CL_LookupColor(unsigned char c, vec4_t &color);                                     // client/cl_main.cpp
int Com_GetBuildNumber();                                                                // qcommon/common.cpp
void SCR_DrawSmallStringExt(int x, int y, const char *string, const vec4_t &setColor);  // client/cl_scrn.cpp
void R_AddCmdDrawStretchPicInternal(float x, float y, float w, float h, float s0, float t0, float s1, float t1,
                                    const vec4_t &color, Material *material);             // gfx_d3d/r_rendercmds.cpp
void R_AddCmdDrawConsoleTextInternal(const char *textPool, int poolSize, int firstChar, int charCount, Font_s *font,
                                     float x, float y, float xScale, float yScale, const vec4_t &color,
                                     int style);                                          // gfx_d3d/r_rendercmds.cpp
void R_AddCmdDrawConsoleTextSubtitleInternal(const char *textPool, int poolSize, int firstChar, int charCount,
                                             Font_s *font, float x, float y, float xScale, float yScale,
                                             const vec4_t &color, int style, const vec4_t &glowColor);
void R_AddCmdDrawConsoleTextTypewriterFXInternal(const char *textPool, int poolSize, int firstChar, int charCount,
                                                 Font_s *font, float x, float y, float xScale, float yScale,
                                                 const vec4_t &color, int style, int fxBirthTime, int fxLetterTime,
                                                 int fxDecayStartTime, int fxDecayDuration);
void R_AddCmdDrawConsoleTextPulseFXInternal(const char *textPool, int poolSize, int firstChar, int charCount,
                                            Font_s *font, float x, float y, float xScale, float yScale,
                                            const vec4_t &color, int style, const vec4_t &glowColor,
                                            int fxBirthTime, int fxLetterTime, int fxDecayStartTime,
                                            int fxDecayDuration, Material *fxMaterial, Material *fxMaterialGlow);
void CL_DrawText(const ScreenPlacement *scrPlace, const char *text, int maxChars, Font_s *font, float x, float y,
                 int horzAlign, int vertAlign, float xScale, float yScale, const vec4_t &color,
                 int style);  // client/cl_scrn.cpp
bool CL_SplitscreenEnabled();
extern const dvar_t *cl_deathMessageWidth;
const char *UI_SafeTranslateString(const char *reference);  // ui/ui_main.cpp
bool IsValidMaterialHandle(Material *const material);  // gfx_d3d/r_material.cpp
void CL_GetScreenDimensions(int *width, int *height, float *aspect, LocalClientNum_t localClientNum);  // client/splitscreen.cpp
extern const dvar_t *cg_paused;
extern const dvar_t *con_MiniConSplitscreenScale;
extern const dvar_t *con_miniconlines;
T6_STATIC const dvar_t *con_gameMsgWindowNLineCount[4] T6_AT("", "con_gameMsgWindowNLineCount");
T6_STATIC const dvar_t *con_gameMsgWindowNScrollTime[4] T6_AT("", "con_gameMsgWindowNScrollTime");
T6_STATIC const dvar_t *con_gameMsgWindowNFadeInTime[4] T6_AT("", "con_gameMsgWindowNFadeInTime");
T6_STATIC const dvar_t *con_gameMsgWindowNFadeOutTime[4] T6_AT("", "con_gameMsgWindowNFadeOutTime");
T6_STATIC const dvar_t *con_gameMsgWindowNSplitscreenScale[4] T6_AT("", "con_gameMsgWindowNSplitscreenScale");
bool CL_ShouldDisplayHud(LocalClientNum_t localClientNum);  // client/cl_main.cpp
int R_ConsoleTextWidth(const char *textPool, int poolSize, int firstChar, int charCount, Font_s *font);
void Dvar_GetVec3(const dvar_t *dvar, vec3_t &result);  // universal/dvar.cpp
void R_AddCmdDrawTextInternal(const char *text, int maxChars, Font_s *font, float x, float y, float xScale,
                              float yScale, float rotation, const vec4_t &color, int style);  // gfx_d3d/r_rendercmds.cpp
const char *Dvar_GetVariantString(const dvar_t *dvar);                                    // universal/dvar.cpp
const char *Dvar_GetDescription(const dvar_t *dvar);                                      // universal/dvar.cpp
void Field_DrawTextOverride(LocalClientNum_t localClientNum, const field_t *edit, int x, int y, int horzAlign,
                            int vertAlign, const char *str, int drawLen, int cursorPos, bool forceDisplayCursor);
void Field_Draw(LocalClientNum_t localClientNum, field_t *edit, int x, int y, int horzAlign, int vertAlign,
                bool forceDisplayCursor);                                                // client/cl_keys.cpp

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
void Con_ClearMessageWindow(MessageWindow *msgwnd);
void CL_ConsolePrint(LocalClientNum_t localClientNum, int channel, const char *txt, int duration, int pixelWidth,
                     int flags);
#ifdef T6_STORE
// the Store's CL_ConsolePrint_AddLine (1401A0F20): the server's without the color and flags arguments
char store_CL_ConsolePrint_AddLine(LocalClientNum_t localClientNum, int channel, const char *txt, int duration,
                                   int pixelWidth);
#endif
LocalClientNum_t Com_LocalClients_GetPrimary();  // qcommon/com_clients.cpp

// Where printed text goes: the console's output, a local client's mini console or errors, or one of its four game
// message windows.
enum print_msg_dest_t
{
	CON_DEST_CONSOLE = 0,
	CON_DEST_MINICON = 1,
	CON_DEST_ERROR = 2,
	CON_DEST_GAME_FIRST = 3,
	CON_DEST_GAME_LAST = 6,
};

extern const dvar_t *cl_noprint;
extern const dvar_t *con_typewriterEnabledSounds;
union SndEntHandle  // snd.h: a sound's entity (the local client's own sounds: (client << 17) | 0x80FFF)
{
	unsigned int handle;
};
void SND_Play(const char *alias, int fadeTimeMs, float attenuation, SndEntHandle ent, const vec3_t *origin,
              const vec3_t *direction, bool notify);  // sound/snd_play.cpp
extern const dvar_t *con_minicontime;
extern const dvar_t *con_errormessagetime;
extern const dvar_t *com_developer;
T6_STATIC const dvar_t *con_gameMsgWindowNMsgTime[4] T6_AT("", "con_gameMsgWindowNMsgTime");
bool Con_IsChannelOpen(int channel);  // qcommon/con_channels.cpp
void Con_UpdateMessageWindowLine(LocalClientNum_t localClientNum, MessageWindow *msgwnd, int linefeed, int flags);
MessageWindow *Con_GetDestWindow(LocalClientNum_t localClientNum, print_msg_dest_t dest);
int Con_GetDefaultMsgDuration(print_msg_dest_t dest);
void Con_UpdateMessage(LocalClientNum_t localClientNum, MessageWindow *msgwnd, int duration);
extern const dvar_t *con_typewriterPrintSpeed;
extern const dvar_t *con_typewriterDecayStartTime;
extern const dvar_t *con_typewriterDecayDuration;
extern const dvar_t *con_typewriterColorBase;
extern char con_gameMsgWindowNMsgTime_Names[4][26];
extern char con_gameMsgWindowNMsgTime_Descs[4][69];
extern char con_gameMsgWindowNLineCount_Names[4][28];
extern char con_gameMsgWindowNLineCount_Descs[4][73];
extern char con_gameMsgWindowNScrollTime_Names[4][29];
extern char con_gameMsgWindowNScrollTime_Descs[4][84];
extern char con_gameMsgWindowNFadeInTime_Names[4][29];
extern char con_gameMsgWindowNFadeInTime_Descs[4][54];
extern char con_gameMsgWindowNFadeOutTime_Names[4][30];
extern char con_gameMsgWindowNFadeOutTime_Descs[4][55];
extern char con_gameMsgWindowNSplitscreenScale_Names[4][35];
extern char con_gameMsgWindowNSplitscreenScale_Descs[4][48];
T6_STATIC const float defaultGameMessageTimes[4] T6_AT("", "defaultGameMessageTimes");
T6_STATIC const int defaultGameMessageWindowLineCounts[4] T6_AT("", "defaultGameMessageWindowLineCounts");
extern const dvar_t *con_typewriterColorGlowCheckpoint;
extern const dvar_t *con_typewriterColorGlowCompleted;
extern const dvar_t *con_typewriterColorGlowFailed;
extern const dvar_t *con_typewriterColorGlowUpdated;
void Con_OneTimeInit();
void Con_InitMessageBuffer();
bool Con_IsChannelVisible(print_msg_dest_t dest, int channel, int errorflags);  // qcommon/con_channels.cpp
char CL_ConsolePrint_AddLine(LocalClientNum_t localClientNum, int channel, const char *txt, int duration,
                             int pixelWidth, char color, int flags);
void Con_UpdateNotifyLine(LocalClientNum_t localClientNum, int channel, bool lineFeed, int flags);  // flags in ESI
void Con_UpdateNotifyMessage(LocalClientNum_t localClientNum, int channel, int duration, int flags);
const char *R_TextLineWrapPosition(const char *text, int bufferSize, int maxWidth, Font_s *font,
                                   float scale);  // gfx_d3d/r_font.cpp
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

// 004F38B0  client/cl_console.cpp:269 (localClientNum in EDI: link-time code generation)
// Opens the chat line (not in demos): public or team, the given width, 12 high on screens over 768 tall (16
// otherwise), and toggles the message key catcher.
void SetupChatField(LocalClientNum_t localClientNum, int teamChat, int widthInPixels)
{
	if (Demo_IsPlaying())
		return;
	int width;
	int height;
	float aspect;
	CL_GetScreenDimensions(&width, &height, &aspect, LOCAL_CLIENT_0);
	playerKeys[localClientNum].chat_team = teamChat;
	field_t *chatField = &playerKeys[localClientNum].chatField;
	Field_Clear(chatField);
	chatField->widthInPixels = widthInPixels;
	chatField->fixedSize = 0;
	chatField->charHeight = height > 768 ? 12.0f : 16.0f;
	CL_GetLocalClientUIGlobals(localClientNum)->keyCatchers ^= KEYCATCH_MESSAGE;
}

// 004F3960  client/cl_console.cpp:298
void Con_ChatModePublic_f()
{
	SetupChatField(LOCAL_CLIENT_0, 0, 588);
}

// 004F3980  client/cl_console.cpp:314
void Con_ChatModeTeam_f()
{
	SetupChatField(LOCAL_CLIENT_0, 1, 543);
}

// 004F8E30  client/cl_console.cpp:370
// Opens the console with "\\echo " typed.
void Con_Echo_f()
{
	Con_ToggleConsole();
	I_strncpyz(g_consoleField.buffer, "\\echo ", 256);
	g_consoleField.cursor = (int)strlen(g_consoleField.buffer);
	Field_AdjustScroll(LOCAL_CLIENT_0, &scrPlaceFull, &g_consoleField);
}

// 004F39A0  client/cl_console.cpp:379
// The console output's text, as much of the newest as fits in maxSize (with the terminator).
void Con_GetTextCopy(char *text, int maxSize)
{
	if (!con.consoleWindow.activeLineCount)
	{
		*text = 0;
		return;
	}
	const int end = con.consoleWindow.textBufPos;
	int begin = con.consoleWindow.lines[con.consoleWindow.firstLineIndex].textBufPos;
	int totalSize = end - begin;
	if (totalSize < 0)
		totalSize += con.consoleWindow.textBufSize;
	if (totalSize > maxSize - 1)
	{
		begin += totalSize - maxSize + 1;
		if (begin > con.consoleWindow.textBufSize)
			begin -= con.consoleWindow.textBufSize;
		totalSize = maxSize - 1;
	}
	if (begin < end)
	{
		memcpy(text, con.consoleWindow.circularTextBuffer + begin, end - begin);
	}
	else
	{
		memcpy(text, con.consoleWindow.circularTextBuffer + begin, con.consoleWindow.textBufSize - begin);
		memcpy(text + con.consoleWindow.textBufSize - begin, con.consoleWindow.circularTextBuffer, end);
	}
	text[totalSize] = 0;
}

// 004F3A60  client/cl_console.cpp:418 (msgwnd in EDI: link-time code generation)
// After the server time jumps: every active line's message restarts now, keeping its duration.
void Con_ResetMessageWindowTimes(MessageWindow *msgwnd, int serverTime)
{
	for (int lineOffset = 0; lineOffset < msgwnd->activeLineCount; ++lineOffset)
	{
		assertf_at(432, (msgwnd->lineCount > 0), "(msgwnd->lineCount) = %i", msgwnd->lineCount);
		const int lineIndex = (msgwnd->firstLineIndex + lineOffset) % msgwnd->lineCount;
		assertftext_at(435, (unsigned)lineIndex < (unsigned)msgwnd->lineCount,
		               "unsigned)(lineIndex) < (unsigned)(msgwnd->lineCount",
		               "lineIndex doesn't index msgwnd->lineCount\n\t%i not in [0, %i)", lineIndex, msgwnd->lineCount);
		const MessageLine *line = &msgwnd->lines[lineIndex];
		assertftext_at(438, (unsigned)line->messageIndex < (unsigned)msgwnd->lineCount,
		               "unsigned)(line->messageIndex) < (unsigned)(msgwnd->lineCount",
		               "line->messageIndex doesn't index msgwnd->lineCount\n\t%i not in [0, %i)", line->messageIndex,
		               msgwnd->lineCount);
		Message *message = &msgwnd->messages[line->messageIndex];
		const int endTime = message->endTime - message->startTime + serverTime;
		message->startTime = serverTime;
		message->endTime = endTime;
	}
}

// 004F3B30  client/cl_console.cpp:449
// The server time jumped: every window's messages restart at the new time.
void Con_TimeJumped(LocalClientNum_t localClientNum, int serverTime)
{
	Con_ResetMessageWindowTimes(&con.consoleWindow, serverTime);
	for (int windowIndex = 0; windowIndex < 4; ++windowIndex)
		Con_ResetMessageWindowTimes(&con.messageBuffer[localClientNum].gamemsgWindows[windowIndex], serverTime);
#ifndef T6_STORE  // the Store build has no mini console
	Con_ResetMessageWindowTimes(&con.messageBuffer[localClientNum].miniconWindow, serverTime);
#endif
	Con_ResetMessageWindowTimes(&con.messageBuffer[localClientNum].errorWindow, serverTime);
}

// 004F3C60  client/cl_console.cpp:462 (msgwnd in EDI: link-time code generation)
// The server time was nudged: each message (once, however many lines it has) moves by the nudge, clamped to start
// no earlier than 0 and no later than a second from now, keeping its duration.
void Con_NudgeMessageWindowTimes(MessageWindow *msgwnd, int serverTimeNudge, int serverTime)
{
	int lastMessageIndex = -1;
	for (int lineOffset = 0; lineOffset < msgwnd->activeLineCount; ++lineOffset)
	{
		assertf_at(478, (msgwnd->lineCount > 0), "(msgwnd->lineCount) = %i", msgwnd->lineCount);
		const int lineIndex = (msgwnd->firstLineIndex + lineOffset) % msgwnd->lineCount;
		assertftext_at(481, (unsigned)lineIndex < (unsigned)msgwnd->lineCount,
		               "unsigned)(lineIndex) < (unsigned)(msgwnd->lineCount",
		               "lineIndex doesn't index msgwnd->lineCount\n\t%i not in [0, %i)", lineIndex, msgwnd->lineCount);
		const MessageLine *line = &msgwnd->lines[lineIndex];
		assertftext_at(484, (unsigned)line->messageIndex < (unsigned)msgwnd->lineCount,
		               "unsigned)(line->messageIndex) < (unsigned)(msgwnd->lineCount",
		               "line->messageIndex doesn't index msgwnd->lineCount\n\t%i not in [0, %i)", line->messageIndex,
		               msgwnd->lineCount);
		if (line->messageIndex == lastMessageIndex)
			continue;
		Message *message = &msgwnd->messages[line->messageIndex];
		message->startTime += serverTimeNudge;
		message->endTime += serverTimeNudge;
		lastMessageIndex = line->messageIndex;
		if (message->startTime < 0)
		{
			message->endTime -= message->startTime;
			message->startTime = 0;
		}
		if (message->startTime > serverTime + 1000)
		{
			const int duration = message->endTime - message->startTime;
			message->startTime = serverTime + 1000;
			message->endTime = serverTime + 1000 + duration;
		}
	}
}

// 004F3D80  client/cl_console.cpp:509
// The server time was nudged: every window's messages move with it.
void Con_TimeNudged(LocalClientNum_t localClientNum, int serverTimeNudge)
{
	const int serverTime = CL_GetLocalClientGlobals(localClientNum)->serverTime;
	Con_NudgeMessageWindowTimes(&con.consoleWindow, serverTimeNudge, serverTime);
	for (int windowIndex = 0; windowIndex < 4; ++windowIndex)
		Con_NudgeMessageWindowTimes(&con.messageBuffer[localClientNum].gamemsgWindows[windowIndex], serverTimeNudge,
		                            serverTime);
#ifndef T6_STORE  // the Store build has no mini console
	Con_NudgeMessageWindowTimes(&con.messageBuffer[localClientNum].miniconWindow, serverTimeNudge, serverTime);
#endif
	Con_NudgeMessageWindowTimes(&con.messageBuffer[localClientNum].errorWindow, serverTimeNudge, serverTime);
}

// 004F3E00  client/cl_console.cpp:526 (the window in ESI: link-time code generation)
// Empties a message window: no lines, the text buffer and messages from the start.
void Con_ClearMessageWindow(MessageWindow *msgwnd)
{
	assert_at(532, msgwnd);
	assert_at(533, msgwnd->messages);
	assert_at(534, msgwnd->lines);
	msgwnd->textBufPos = 0;
	msgwnd->messageIndex = 0;
	msgwnd->firstLineIndex = 0;
	msgwnd->activeLineCount = 0;
}

// 004F3E90  client/cl_console.cpp:544
// Empties a local client's four game message windows (the notify lines).
void Con_ClearNotify(LocalClientNum_t localClientNum)
{
	for (int i = 0; i < 4; i++)
		Con_ClearMessageWindow(&con.messageBuffer[localClientNum].gamemsgWindows[i]);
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

// 004F40E0  client/cl_console.cpp:598 (msgwnd in ESI: link-time code generation)
// A window over the given messages, lines and text buffer, empty.
void Con_InitMessageWindow(MessageWindow *msgwnd, Message *messages, MessageLine *lines, char *const text,
                           int lineCount, int padding, int textPoolSize, int scrollTime, int fadeIn, int fadeOut)
{
	assert_at(604, msgwnd);
	assert_at(605, lines);
	assertftext_at(606, lineCount >= padding, "lineCount) >= (padding", "lineCount >= padding\n\t%i, %i", lineCount,
	               padding);
	msgwnd->lines = lines;
	msgwnd->messages = messages;
	msgwnd->circularTextBuffer = text;
	msgwnd->textBufSize = textPoolSize;
	msgwnd->textBufPos = 0;
	msgwnd->firstLineIndex = 0;
	msgwnd->activeLineCount = 0;
	msgwnd->messageIndex = 0;
	msgwnd->lineCount = lineCount;
	msgwnd->padding = padding;
	msgwnd->scrollTime = scrollTime;
	assertf_at(624, (fadeOut > 0), "(fadeOut) = %i", fadeOut);
	msgwnd->fadeOut = fadeOut;
	msgwnd->fadeIn = fadeIn;
}

// 004F41F0  client/cl_console.cpp:631
// The clear command: empties the console's output.
void Con_Clear_f()
{
	Con_ClearMessageWindow(&con.consoleWindow);
	con.lineOffset = 0;
	con.displayLineOffset = 0;
}

// A float to int as VC100 rounds it here (and seconds into milliseconds, the product rounded to float first): 2^-30 added and rounded to
// nearest on the x87 stack (so a half rounds up). In double precision, as the original's x87 runs.
static inline int Con_RoundToInt(float f)
{
	typedef double v2df __attribute__((__vector_size__(16)));
	v2df v = {f + 9.313225746154785e-10, 0.0};  // cvtsd2si: round to nearest, as fistp
	return __builtin_ia32_cvtsd2si(v);
}

static inline int Con_SecondsToMsec(float seconds)
{
	return Con_RoundToInt(seconds * 1000.0f);
}

// 004F4210  client/cl_console.cpp:732
void Con_InitClientAssets()
{
	Con_CheckResize();
}

// One game message window's dvar: its name and description written into the window's buffers from their formats,
// checked to fill them exactly (asserts at the macro's line), then registered.
#define CON_REGISTER_GAMEMSG_DVAR(line, var, nameFormat, descFormat, registration)                              \
	do                                                                                                       \
	{                                                                                                        \
		char *dvarName = var##_Names[gameWindowIndex];                                                       \
		sprintf(dvarName, nameFormat, gameWindowIndex);                                                      \
		asserttext_at(line, strlen(dvarName) == sizeof(var##_Names[gameWindowIndex]) - 1,                    \
		              "strlen( dvarName ) == sizeof( " #var "_Names[gameWindowIndex] ) - 1");                 \
		char *dvarDesc = var##_Descs[gameWindowIndex];                                                       \
		sprintf(dvarDesc, descFormat, gameWindowIndex);                                                      \
		asserttext_at(line, strlen(dvarDesc) == sizeof(var##_Descs[gameWindowIndex]) - 1,                    \
		              "strlen( dvarDesc ) == sizeof( " #var "_Descs[gameWindowIndex] ) - 1");                 \
		var[gameWindowIndex] = registration;                                                                 \
	} while (0)

// 004F8E80  client/cl_console.cpp:639
// The console's first use: each game message window's dvars (message time, line count, scroll, fade in and out,
// split screen scale), the typewriter base colour, the console's own window, the HUD windows, white text and the
// console's size.
void Con_OneTimeInit()
{
	for (int gameWindowIndex = 0; gameWindowIndex < 4; ++gameWindowIndex)
	{
		CON_REGISTER_GAMEMSG_DVAR(660, con_gameMsgWindowNMsgTime, "con_gameMsgWindow%dMsgTime",
		                          "On screen time for game messages in seconds in game message window %d",
		                          _Dvar_RegisterFloat(dvarName, defaultGameMessageTimes[gameWindowIndex], 0.0f,
		                                              3.4028235e38f, 1, dvarDesc));
		CON_REGISTER_GAMEMSG_DVAR(663, con_gameMsgWindowNLineCount, "con_gameMsgWindow%dLineCount",
		                          "Maximum number of lines of text visible at once in game message window %d",
		                          _Dvar_RegisterInt(dvarName, defaultGameMessageWindowLineCounts[gameWindowIndex], 1,
		                                            9, 1, dvarDesc));
		CON_REGISTER_GAMEMSG_DVAR(
			667, con_gameMsgWindowNScrollTime, "con_gameMsgWindow%dScrollTime",
			"Time to scroll messages when the oldest message is removed in game message window %d",
			_Dvar_RegisterFloat(dvarName, 0.25f, 0.0f, 3.4028235e38f, 1, dvarDesc));
		CON_REGISTER_GAMEMSG_DVAR(670, con_gameMsgWindowNFadeInTime, "con_gameMsgWindow%dFadeInTime",
		                          "Time to fade in new messages in game message window %d",
		                          _Dvar_RegisterFloat(dvarName, gameWindowIndex == 2 ? 0.75f : 0.25f, 0.0f,
		                                              3.4028235e38f, 1, dvarDesc));
		CON_REGISTER_GAMEMSG_DVAR(673, con_gameMsgWindowNFadeOutTime, "con_gameMsgWindow%dFadeOutTime",
		                          "Time to fade out old messages in game message window %d",
		                          _Dvar_RegisterFloat(dvarName, gameWindowIndex == 1 ? 0.01f : 0.5f, 0.01f,
		                                              3.4028235e38f, 1, dvarDesc));
		CON_REGISTER_GAMEMSG_DVAR(676, con_gameMsgWindowNSplitscreenScale, "con_gameMsgWindow%dSplitscreenScale",
		                          "Scaling of game message window %d in splitscreen",
		                          _Dvar_RegisterFloat(dvarName, 1.5f, 0.0f, 3.4028235e38f, 1, dvarDesc));
	}
	con_typewriterColorBase = _Dvar_RegisterVec3("con_typewriterColorBase", 1.0f, 1.0f, 1.0f, 0.0f, 1.0f, 0x1000,
	                                             "Base color of typewritten objective text.");
	Con_InitMessageWindow(&con.consoleWindow, con.consoleMessages, con.consoleLines, con.consoleText, 1024, 0,
	                      sizeof(con.consoleText), 0, 1, 1);
	Con_InitMessageBuffer();
	con.color.v[0] = colorWhite.v[0];
	con.color.v[1] = colorWhite.v[1];
	con.color.v[2] = colorWhite.v[2];
	con.color.v[3] = colorWhite.v[3];
	Con_CheckResize();
	con.initialized = 1;
}
#undef CON_REGISTER_GAMEMSG_DVAR

// 004F94B0  client/cl_console.cpp:694
// The console's client side: the obituary width dvar, the input line and its history at the console's size, no
// completion choice, the chat, clear and echo commands, and the console itself on first use.
#define T6_CMD_SCOPE "Con_Init"
void Con_Init()
{
	cl_deathMessageWidth = _Dvar_RegisterInt("cl_deathMessageWidth", 320, 1, 640, 0, "Pixel width of the obituary area");
	Field_Clear(&g_consoleField);
	g_consoleField.widthInPixels = g_console_field_width;
	g_consoleField.charHeight = g_console_char_height;
	g_consoleField.fixedSize = 1;
	for (int i = 0; i < COMMAND_HISTORY; ++i)
	{
		Field_Clear(&historyEditLines[i]);
		historyEditLines[i].widthInPixels = g_console_field_width;
		historyEditLines[i].charHeight = g_console_char_height;
		historyEditLines[i].fixedSize = 1;
	}
	conDrawInputGlob.matchIndex = -1;
	Cmd_AddCommand("chatmodepublic", Con_ChatModePublic_f);
	Cmd_AddCommand("chatmodeteam", Con_ChatModeTeam_f);
	Cmd_AddCommand("clear", Con_Clear_f);
	Cmd_AddCommand("con_echo", Con_Echo_f);
	if (!con.initialized)
	{
		Con_OneTimeInit();
		assert_at(721, con.initialized);
	}
}
#undef T6_CMD_SCOPE

// 004F4220  client/cl_console.cpp:743 (dest in ESI: link-time code generation)
// How long a message lasts in a window by default: the mini console's, the errors', or the game window's time.
int Con_GetDefaultMsgDuration(print_msg_dest_t dest)
{
	if (dest == CON_DEST_MINICON)
		return Con_SecondsToMsec(Dvar_GetFloat(con_minicontime));
	if (dest == CON_DEST_ERROR)
		return Con_SecondsToMsec(Dvar_GetFloat(con_errormessagetime));
	assert_at(755, dest >= CON_DEST_GAME_FIRST && dest <= CON_DEST_GAME_LAST);
	return Con_SecondsToMsec(Dvar_GetFloat(con_gameMsgWindowNMsgTime[dest - CON_DEST_GAME_FIRST]));
}

// 004F4300  client/cl_console.cpp:762 (localClientNum in EDI, msgwnd in EAX: link-time code generation)
// Starts a window's next message: from now (the server time, 0 with no client) for duration milliseconds.
void Con_UpdateMessage(LocalClientNum_t localClientNum, MessageWindow *msgwnd, int duration)
{
	assert_at(770, msgwnd);
	assertftext_at(771, (unsigned)msgwnd->messageIndex < (unsigned)msgwnd->lineCount,
	               "unsigned)(msgwnd->messageIndex) < (unsigned)(msgwnd->lineCount",
	               "msgwnd->messageIndex doesn't index msgwnd->lineCount\n\t%i not in [0, %i)", msgwnd->messageIndex,
	               msgwnd->lineCount);
	assert_at(774, msgwnd->lineCount != 0);
	msgwnd->messageIndex = (msgwnd->messageIndex + 1) % msgwnd->lineCount;
	Message *message = &msgwnd->messages[msgwnd->messageIndex];
	message->startTime = 0;
	if (CL_GetLocalClientGlobals(localClientNum))
		message->startTime = CL_GetLocalClientGlobals(localClientNum)->serverTime;
	message->endTime = message->startTime + duration;
}

// 004F43D0  client/cl_console.cpp:786 (the window in ESI: link-time code generation)
// Drops a message window's oldest line; for the console's output, keeping the scroll position on the same text.
void Con_FreeFirstMessageWindowLine(MessageWindow *msgwnd)
{
	assert_at(792, msgwnd->activeLineCount > 0);
	++msgwnd->firstLineIndex;
	--msgwnd->activeLineCount;
	if (msgwnd->firstLineIndex == msgwnd->lineCount)
		msgwnd->firstLineIndex = 0;
	if (msgwnd == &con.consoleWindow)
	{
		--con.displayLineOffset;
		if (con.displayLineOffset < con.visibleLineCount)
		{
			con.displayLineOffset = con.visibleLineCount;
			if (con.consoleWindow.activeLineCount < con.visibleLineCount)
				con.displayLineOffset = con.consoleWindow.activeLineCount;
		}
	}
}

// 004F4440  client/cl_console.cpp:809 (the window in ESI: link-time code generation)
// Whether adding charCount characters to a message window's circular text buffer would run over its oldest line's
// text.
bool Con_NeedToFreeMessageWindowLine(MessageWindow *msgwnd, int charCount)
{
	if (!msgwnd->activeLineCount)
		return false;
	assert_at(821, msgwnd->lineCount > 0);
	const int firstLineIndex = msgwnd->firstLineIndex;
	MessageLine *lines = msgwnd->lines;
	asserttext_at(824, (msgwnd->textBufSize & (msgwnd->textBufSize - 1)) == 0,
	              "(((msgwnd->textBufSize) & ((msgwnd->textBufSize) - 1)) == 0)");
	const int nextTextBufPos = (charCount + msgwnd->textBufPos) & (msgwnd->textBufSize - 1);
	const int firstTextBufPos = lines[firstLineIndex].textBufPos;
	if (nextTextBufPos < msgwnd->textBufPos)
	{
		if (firstTextBufPos >= msgwnd->textBufPos)
			return true;
	}
	else if (firstTextBufPos < msgwnd->textBufPos)
	{
		return false;
	}
	return nextTextBufPos > firstTextBufPos;
}

// The console line being built (con.textTempLine) is finished: into the console and the notify windows, the
// output scrolling on with it when it was at the bottom. Inlined at each of CL_ConsolePrint_AddLine's line breaks.
static void Con_FinishTempLine(LocalClientNum_t localClientNum, int channel, int flags)
{
	Con_UpdateNotifyLine(localClientNum, channel, true, flags);
	con.lineOffset = 0;
	if (con.displayLineOffset == con.consoleWindow.activeLineCount - 1)
		++con.displayLineOffset;
}

// Where text wrapping at the console's width (or pixelWidth) breaks within the room left in the line; null when the
// whole of it fits. Inlined (its assert names lineWrapPos, at cl_console.cpp:1212).
static const char *Con_GetWrapPosition(const char *text, int bufferSize, int pixelWidth, Font_s *font, float xScale)
{
	const char *lineWrapPos = R_TextLineWrapPosition(text, bufferSize, pixelWidth, font, xScale);
	asserttext_at(1212, lineWrapPos, "lineWrapPos");
	return *lineWrapPos ? lineWrapPos : 0;
}

#define CON_COLOR_ASSERT(line, c) \
	assertftext_at(line, (c) >= '0' && (c) <= '9', \
	               "((unsigned char)'0')) <= (color) && (color) <= (((unsigned char)'9')", \
	               "color not in [COLOR_FIRST, COLOR_LAST]\n\t%i not in [%i, %i]", (c), '0', '9')
#define CON_LINE_OFFSET_ASSERT(line, limit, sizeText, fmtText) \
	assertftext_at(line, con.lineOffset < (unsigned)(limit), \
	               "unsigned)(con.lineOffset) < (unsigned)(" sizeText, \
	               "con.lineOffset doesn't index " fmtText "\n\t%i not in [0, %i)", con.lineOffset, (limit))

// 004F4B20  client/cl_console.cpp:1115
// Starts a message in each window showing the channel: the mini console, the four game windows, and (developer
// only) the errors; each for duration milliseconds, or its window's default.
void Con_UpdateNotifyMessage(LocalClientNum_t localClientNum, int channel, int duration, int flags)
{
	assert_at(1118, Con_IsChannelOpen(channel));
#ifndef T6_STORE  // the Store build has no mini console
	if (Con_IsChannelVisible(CON_DEST_MINICON, channel, flags))
	{
		int msec = duration ? duration : Con_SecondsToMsec(Dvar_GetFloat(con_minicontime));
		if (msec < 0)
			msec = 0;
		Con_UpdateMessage(localClientNum, &con.messageBuffer[localClientNum].miniconWindow, msec);
	}
#endif
	for (int dest = CON_DEST_GAME_FIRST; dest <= CON_DEST_GAME_LAST; dest++)
	{
		if (!Con_IsChannelVisible((print_msg_dest_t)dest, channel, flags))
			continue;
		int msec = duration ? duration : Con_GetDefaultMsgDuration((print_msg_dest_t)dest);
		if (msec < 0)
			msec = 0;
		Con_UpdateMessage(localClientNum, Con_GetDestWindow(localClientNum, (print_msg_dest_t)dest), msec);
	}
	if (Dvar_GetInt(com_developer) && Con_IsChannelVisible(CON_DEST_ERROR, channel, flags))
	{
		int msec = duration ? duration : Con_SecondsToMsec(Dvar_GetFloat(con_errormessagetime));
		if (msec < 0)
			msec = 0;
		Con_UpdateMessage(localClientNum, &con.messageBuffer[localClientNum].errorWindow, msec);
	}
}

// 004F4CA0  client/cl_console.cpp:1140 (flags in ESI: link-time code generation)
// Finishes the console line being built into each window showing the channel: the console, the mini console, the
// four game windows, and (developer only) the errors.
void Con_UpdateNotifyLine(LocalClientNum_t localClientNum, int channel, bool lineFeed, int flags)
{
	assert_at(1143, Con_IsChannelOpen(channel));
	if (Con_IsChannelVisible(CON_DEST_CONSOLE, channel, flags))
		Con_UpdateMessageWindowLine(localClientNum, &con.consoleWindow, lineFeed, flags);
#ifndef T6_STORE  // the Store build has no mini console
	if (Con_IsChannelVisible(CON_DEST_MINICON, channel, flags))
		Con_UpdateMessageWindowLine(localClientNum, &con.messageBuffer[localClientNum].miniconWindow, lineFeed, flags);
#endif
	for (int dest = CON_DEST_GAME_FIRST; dest <= CON_DEST_GAME_LAST; dest++)
	{
		if (Con_IsChannelVisible((print_msg_dest_t)dest, channel, flags))
			Con_UpdateMessageWindowLine(localClientNum, Con_GetDestWindow(localClientNum, (print_msg_dest_t)dest),
			                            lineFeed, flags);
	}
	if (Dvar_GetInt(com_developer) && Con_IsChannelVisible(CON_DEST_ERROR, channel, flags))
		Con_UpdateMessageWindowLine(localClientNum, &con.messageBuffer[localClientNum].errorWindow, lineFeed, flags);
}

// 004F4DB0  client/cl_console.cpp:1165
// The HUD windows: each game window with its dvars' line count (plus 3 lines of padding) and times, the mini console
// with con_miniconlines lines, and 5 error lines.
void Con_InitMessageBuffer()
{
	MessageBuffer *msgBuf = &con.messageBuffer[0];
	for (int windowIndex = 0; windowIndex < 4; ++windowIndex)
	{
		const int lineCount = Dvar_GetInt(con_gameMsgWindowNLineCount[windowIndex]) + 3;
		const int scrollTime = Con_SecondsToMsec(Dvar_GetFloat(con_gameMsgWindowNScrollTime[windowIndex]));
		const int fadeIn = Con_SecondsToMsec(Dvar_GetFloat(con_gameMsgWindowNFadeInTime[windowIndex]));
		const int fadeOut = Con_SecondsToMsec(Dvar_GetFloat(con_gameMsgWindowNFadeOutTime[windowIndex]));
		Con_InitMessageWindow(&msgBuf->gamemsgWindows[windowIndex], msgBuf->gamemsgMessages[windowIndex],
		                      msgBuf->gamemsgLines[windowIndex], msgBuf->gamemsgText[windowIndex], lineCount, 3,
		                      sizeof(msgBuf->gamemsgText[windowIndex]), scrollTime, fadeIn, fadeOut);
	}
#ifndef T6_STORE  // the Store build has no mini console
	Con_InitMessageWindow(&msgBuf->miniconWindow, msgBuf->miniconMessages, msgBuf->miniconLines, msgBuf->miniconText,
	                      Dvar_GetInt(con_miniconlines), 0, sizeof(msgBuf->miniconText), 0, 0, 1);
#endif
	Con_InitMessageWindow(&msgBuf->errorWindow, msgBuf->errorMessages, msgBuf->errorLines, msgBuf->errorText, 5, 0,
	                      sizeof(msgBuf->errorText), 0, 1, 1);
}

// 004F4F20  client/cl_console.cpp:1219
// Adds text to the console's line being built, breaking lines at newlines and where they wrap at the console's
// width (each finished into the console and the notify windows); color codes and ^H/^I icons are copied whole, a
// wrapped line starts with the color in effect and without leading spaces. Channels 2 to 5 measure in the HUD's
// small font. Not reentrant (a print from within returns at once). The color in effect at the end.
char CL_ConsolePrint_AddLine(LocalClientNum_t localClientNum, int channel, const char *txt, int duration,
                             int pixelWidth, char color, int flags)
{
	T6_STATIC int callDepth T6_AT("CL_ConsolePrint_AddLine", "callDepth");
	assert_at(1232, txt);
	CON_COLOR_ASSERT(1233, color);
	if (callDepth)
		return color;
	callDepth = 1;
	Con_UpdateNotifyMessage(localClientNum, channel, duration, flags);
	if (channel != con.prevChannel && con.lineOffset)
		Con_FinishTempLine(localClientNum, con.prevChannel, flags);
	Font_s *font;
	float xScale;
	if (channel == 2 || channel == 3 || channel == 5 || channel == 4)
	{
		font = UI_GetFontHandle(&scrPlaceFullUnsafe, channel == 3 ? 4 : 0, 0.25f);
		xScale = R_NormalizedTextScale(font, 0.25f);
	}
	else
	{
		font = cls.consoleFont;
		xScale = 1.0f;
	}
	if (!pixelWidth)
		pixelWidth = con.visiblePixelWidth;
	const char *wrapPosition =
		Con_GetWrapPosition(txt, sizeof(con.textTempLine) - con.lineOffset, pixelWidth, font, xScale);
	if (txt == wrapPosition && con.lineOffset)
	{
		Con_FinishTempLine(localClientNum, channel, flags);
		wrapPosition = Con_GetWrapPosition(txt, sizeof(con.textTempLine), pixelWidth, font, xScale);
	}
	bool atStartOfBrokenLine = false;
	for (const char *text = txt; *text;)
	{
		const char c = *text++;
		bool breakLine = false;
		if (c == '\n')
		{
			if (!wrapPosition || (font && wrapPosition == text))
				breakLine = true;
			else if (font && *text)
				assertftext_at(1295, false, "!font || wrapPosition == text || !text[0]", "%s",
				               va("font is %s, wrapPosition is %s, text is %s, txt is %s", "valid", wrapPosition,
				                  text, txt));
		}
		else if (c == '^' && text && *text != '^' && ((*text >= '0' && *text <= '9') || *text == 'F'))
		{
			CON_LINE_OFFSET_ASSERT(1302, sizeof(con.textTempLine) - 1, "sizeof( con.textTempLine ) - 1",
			                       "sizeof( con.textTempLine ) - 1");
			color = *text;
			con.textTempLine[con.lineOffset++] = '^';
			con.textTempLine[con.lineOffset++] = color;
			CON_LINE_OFFSET_ASSERT(1306, sizeof(con.textTempLine) + 1, "sizeof( con.textTempLine ) + 1",
			                       "sizeof( con.textTempLine ) + 1");
			++text;
			atStartOfBrokenLine = false;
		}
		else if (c == '^' && (*text == 'H' || *text == 'I'))
		{
			// an icon: ^, its code, two bytes, the name's length and the name, copied whole
			con.textTempLine[con.lineOffset++] = '^';
			const int nameLen = text[3];
			memcpy(&con.textTempLine[con.lineOffset], text, nameLen + 4);
			con.lineOffset += nameLen + 4;
			text += nameLen + 4;
			CON_LINE_OFFSET_ASSERT(1329, sizeof(con.textTempLine) + 1, "sizeof( con.textTempLine ) + 1",
			                       "sizeof( con.textTempLine ) + 1");
			atStartOfBrokenLine = false;
		}
		else if (!(c == ' ' && atStartOfBrokenLine))
		{
			CON_LINE_OFFSET_ASSERT(1342, sizeof(con.textTempLine), "sizeof( con.textTempLine )",
			                       "sizeof( con.textTempLine )");
			con.textTempLine[con.lineOffset++] = c;
			CON_LINE_OFFSET_ASSERT(1345, sizeof(con.textTempLine) + 1, "sizeof( con.textTempLine ) + 1",
			                       "sizeof( con.textTempLine ) + 1");
			atStartOfBrokenLine = false;
		}
		if (!breakLine && text != wrapPosition)
			continue;
		Con_FinishTempLine(localClientNum, channel, flags);
		if (c != '\n')
		{
			// a wrapped line: it goes on in the same color, without the spaces at the break
			atStartOfBrokenLine = true;
			if (color != '7')
			{
				if (color < '0' || color > '9')
				{
					CON_COLOR_ASSERT(1359, color);
					CON_LINE_OFFSET_ASSERT(1360, sizeof(con.textTempLine) - 1, "sizeof( con.textTempLine ) - 1",
					                       "sizeof( con.textTempLine ) - 1");
				}
				con.textTempLine[con.lineOffset] = '^';
				con.textTempLine[con.lineOffset + 1] = color;
				con.lineOffset += 2;
				CON_LINE_OFFSET_ASSERT(1364, sizeof(con.textTempLine) + 1, "sizeof( con.textTempLine ) + 1",
				                       "sizeof( con.textTempLine ) + 1");
			}
		}
		const char *next = text;
		if (atStartOfBrokenLine)
		{
			while (*next == ' ')
				++next;
		}
		wrapPosition =
			Con_GetWrapPosition(next, sizeof(con.textTempLine) - con.lineOffset, pixelWidth, font, xScale);
	}
	if (con.lineOffset)
	{
		if (channel == 2 || channel == 3 || channel == 5 || channel == 4)
			Con_FinishTempLine(localClientNum, channel, flags);
		else
			Con_UpdateNotifyLine(localClientNum, channel, false, flags);
	}
	--callDepth;
	con.prevChannel = channel;
	return color;
}

// 004F95E0  client/cl_console.cpp:1387
// Prints text to the console's output (white), unless cl_noprint is set or the channel is 8; the console is set up
// on first use.
void CL_ConsolePrint(LocalClientNum_t localClientNum, int channel, const char *txt, int duration, int pixelWidth,
                     int flags)
{
#ifdef T6_STORE
	// inlined at each caller (CL_DeathMessagePrint 1401A1580, 140103CC0, ...): no cl_noprint, no channel 8 test,
	// and the line added by the Store's own CL_ConsolePrint_AddLine, which takes no color and no flags
	if (!con.initialized)
		Con_OneTimeInit();
	Sys_EnterCriticalSection(CRITSECT_CONSOLE);
	store_CL_ConsolePrint_AddLine(localClientNum, channel, txt, duration, pixelWidth);
	Sys_LeaveCriticalSection(CRITSECT_CONSOLE);
#else
	assert_at(1399, txt);
	if (Dvar_GetBool(cl_noprint) || channel == 8)
		return;
	if (!con.initialized)
	{
		Con_OneTimeInit();
		assert_at(1410, con.initialized);
	}
	Con_IsChannelVisible(CON_DEST_CONSOLE, channel, flags);
	Sys_EnterCriticalSection(CRITSECT_CONSOLE);
	CL_ConsolePrint_AddLine(localClientNum, channel, txt, duration, pixelWidth, '7', flags);
	Sys_LeaveCriticalSection(CRITSECT_CONSOLE);
#endif
}

// 004F96A0  client/cl_console.cpp:1454
// Ends the console output's current line and scrolls to it.
void CL_ConsoleFixPosition()
{
	CL_ConsolePrint(Com_LocalClients_GetPrimary(), 0, "\n", 0, 0, 0);
	con.displayLineOffset = con.consoleWindow.activeLineCount - 1;
}

// 004F44F0  client/cl_console.cpp:834 (msgwnd in EAX: link-time code generation)
// Copies the console line being built into a window's circular text buffer for msgLine, then a newline, first
// dropping the oldest lines its text would run over.
void Con_CopyCurrentConsoleLineText(MessageWindow *msgwnd, MessageLine *msgLine)
{
	assert_at(842, msgLine);
	while (Con_NeedToFreeMessageWindowLine(msgwnd, con.lineOffset + 1))
		Con_FreeFirstMessageWindowLine(msgwnd);
	const unsigned int roomToEnd = msgwnd->textBufSize - msgwnd->textBufPos;
	if (roomToEnd < con.lineOffset)
	{
		memcpy(&msgwnd->circularTextBuffer[msgwnd->textBufPos], con.textTempLine, roomToEnd);
		memcpy(msgwnd->circularTextBuffer, &con.textTempLine[roomToEnd], con.lineOffset - roomToEnd);
	}
	else
	{
		memcpy(&msgwnd->circularTextBuffer[msgwnd->textBufPos], con.textTempLine, con.lineOffset);
	}
	msgLine->textBufPos = msgwnd->textBufPos;
	msgLine->textBufSize = con.lineOffset;
	asserttext_at(861, (msgwnd->textBufSize & (msgwnd->textBufSize - 1)) == 0,
	              "(((msgwnd->textBufSize) & ((msgwnd->textBufSize) - 1)) == 0)");
	msgwnd->textBufPos = (msgwnd->textBufPos + con.lineOffset) & (msgwnd->textBufSize - 1);
	msgwnd->circularTextBuffer[msgwnd->textBufPos] = '\n';
	msgwnd->textBufPos = (msgwnd->textBufPos + 1) & (msgwnd->textBufSize - 1);
}

// 004F4690  client/cl_console.cpp:879 (the window in EAX: link-time code generation)
// The newest active line still being typed out (flag 1), or -1.
int LatestActiveTypewrittenLineIdx(MessageWindow *msgwnd)
{
	if (!msgwnd->activeLineCount)
		return -1;
	for (int i = msgwnd->activeLineCount - 1; i >= 0; i--)
	{
		const int lineIdx = (msgwnd->firstLineIndex + i) % msgwnd->lineCount;
		if (msgwnd->lines[lineIdx].flags & 1)
			return lineIdx;
	}
	return -1;
}

// 004F46D0  client/cl_console.cpp:901
// How many characters a line shows: its text decoded (multibyte letters count once), a color code counted as its
// caret alone.
int PrintableCharsCount(const MessageWindow *msgwnd, MessageLine *line)
{
	asserttext_at(910, !line->textBufSize || (msgwnd->textBufSize & (msgwnd->textBufSize - 1)) == 0,
	              "line->textBufSize ? (((msgwnd->textBufSize) & ((msgwnd->textBufSize) - 1)) == 0) : 1");
	int printedCnt = 0;
	for (int used = 0; used < line->textBufSize;)
	{
		const char *buf = msgwnd->circularTextBuffer;
		const unsigned int mask = msgwnd->textBufSize - 1;
		const unsigned int pos = line->textBufPos + used;
		int usedCharCnt;
		const unsigned int letter =
			SEH_DecodeLetter(buf[pos & mask], buf[(pos + 1) & mask], buf[(pos + 2) & mask], &usedCharCnt);
		used += usedCharCnt;
		++printedCnt;
		if (letter == '^')
		{
			const char code = msgwnd->circularTextBuffer[(line->textBufPos + used) & (msgwnd->textBufSize - 1)];
			if (code != '^' && ((code >= '0' && code <= '9') || code == 'F'))
				++used;
		}
	}
	return printedCnt;
}

// 004F47C0  client/cl_console.cpp:940 (the line in EAX: link-time code generation)
// How long a typed-out line lasts: typing it (at least the decay start time), then its decay; 0 for other lines.
int PrintTimeTotal(MessageWindow *msgwnd, MessageLine *line)
{
	if (!(line->flags & 1))
		return 0;
	const int printableChars = PrintableCharsCount(msgwnd, line);
	int printTime = Dvar_GetInt(con_typewriterPrintSpeed) * printableChars;
	const int decayStartTime = Dvar_GetInt(con_typewriterDecayStartTime);
	if (printTime < decayStartTime)
		printTime = decayStartTime;
	return Dvar_GetInt(con_typewriterDecayDuration) + printTime;
}

// 004F4820  client/cl_console.cpp:982 (the window in EAX: link-time code generation)
// When a new typed-out line may start: after the latest one finishes typing plus 150 ms, and at least 250 ms from
// now; 0 for a line that isn't typed out.
int GetNextValidPrintTimeForLine(LocalClientNum_t localClientNum, MessageWindow *msgwnd, int flags)
{
	if (!(flags & 1))
		return 0;
	const int serverTime = CL_GetLocalClientGlobals(localClientNum)->serverTime;
	const int lineIdx = LatestActiveTypewrittenLineIdx(msgwnd);
	if (lineIdx != -1)
	{
		MessageLine *line = &msgwnd->lines[lineIdx];
		const int typeTime =
			(line->flags & 1) ? Dvar_GetInt(con_typewriterPrintSpeed) * PrintableCharsCount(msgwnd, line) : 0;
		const int nextTime = line->typingStartTime + typeTime + 150;
		if (nextTime - serverTime >= 250)
			return nextTime;
	}
	return serverTime + 250;
}

// 004F48A0  client/cl_console.cpp:1014 (msgwnd in EAX: link-time code generation)
// The console line being built becomes a window's next line, timed for typing out when flagged; with a line feed
// it is kept (the oldest dropped when the window is full), and with more lines than the window shows (counting its
// padding), the line now scrolled off fades out from now.
void Con_UpdateMessageWindowLine(LocalClientNum_t localClientNum, MessageWindow *msgwnd, int linefeed, int flags)
{
	assert_at(1026, msgwnd);
	assertftext_at(1027, (unsigned)msgwnd->firstLineIndex < (unsigned)msgwnd->lineCount,
	               "unsigned)(msgwnd->firstLineIndex) < (unsigned)(msgwnd->lineCount",
	               "msgwnd->firstLineIndex doesn't index msgwnd->lineCount\n\t%i not in [0, %i)",
	               msgwnd->firstLineIndex, msgwnd->lineCount);
	assertftext_at(1028, (unsigned)msgwnd->messageIndex < (unsigned)msgwnd->lineCount,
	               "unsigned)(msgwnd->messageIndex) < (unsigned)(msgwnd->lineCount",
	               "msgwnd->messageIndex doesn't index msgwnd->lineCount\n\t%i not in [0, %i)", msgwnd->messageIndex,
	               msgwnd->lineCount);
	int serverTime = 0;
	if (CL_GetLocalClientGlobals(localClientNum))
		serverTime = CL_GetLocalClientGlobals(localClientNum)->serverTime;
	MessageLine *msgLine = &msgwnd->lines[(msgwnd->activeLineCount + msgwnd->firstLineIndex) % msgwnd->lineCount];
	msgLine->messageIndex = msgwnd->messageIndex;
	msgLine->typingStartTime = 0;
	msgLine->lastTypingSoundTime = 0;
	msgLine->flags = flags;
	msgLine->typingStartTime = GetNextValidPrintTimeForLine(localClientNum, msgwnd, flags);
	if (msgLine->typingStartTime)
		msgwnd->messages[msgLine->messageIndex].endTime = PrintTimeTotal(msgwnd, msgLine) + msgLine->typingStartTime;
	Con_CopyCurrentConsoleLineText(msgwnd, msgLine);
	if (!linefeed)
		return;
	if (msgwnd->activeLineCount == msgwnd->lineCount)
		Con_FreeFirstMessageWindowLine(msgwnd);
	++msgwnd->activeLineCount;
	const int overflow = msgwnd->padding - msgwnd->lineCount + msgwnd->activeLineCount;
	if (overflow <= 0)
		return;
	const unsigned int imod = (msgwnd->firstLineIndex - 1 + overflow) % msgwnd->lineCount;
	assertftext_at(1058, imod < (unsigned)msgwnd->lineCount, "unsigned)(imod) < (unsigned)(msgwnd->lineCount",
	               "imod doesn't index msgwnd->lineCount\n\t%i not in [0, %i)", imod, msgwnd->lineCount);
	const MessageLine *line = &msgwnd->lines[imod];
	assertftext_at(1060, (unsigned)line->messageIndex < (unsigned)msgwnd->lineCount,
	               "unsigned)(line->messageIndex) < (unsigned)(msgwnd->lineCount",
	               "line->messageIndex doesn't index msgwnd->lineCount\n\t%i not in [0, %i)", line->messageIndex,
	               msgwnd->lineCount);
	Message *message = &msgwnd->messages[line->messageIndex];
	if (serverTime < message->endTime - msgwnd->fadeOut)
	{
		assertftext_at(1065, message->endTime >= message->startTime, "message->endTime) >= (message->startTime",
		               "message->endTime >= message->startTime\n\t%i, %i", message->endTime, message->startTime);
		message->endTime = msgwnd->fadeOut + serverTime;
	}
}

// 004F4AA0  client/cl_console.cpp:1074 (localClientNum in ECX, dest in EAX: link-time code generation)
// The message window a destination prints to.
MessageWindow *Con_GetDestWindow(LocalClientNum_t localClientNum, print_msg_dest_t dest)
{
	if (dest == CON_DEST_CONSOLE)
		return &con.consoleWindow;
#ifndef T6_STORE  // the Store build has no mini console
	if (dest == CON_DEST_MINICON)
		return &con.messageBuffer[localClientNum].miniconWindow;
#endif
	if (dest == CON_DEST_ERROR)
		return &con.messageBuffer[localClientNum].errorWindow;
	assert_at(1092, dest >= CON_DEST_GAME_FIRST && dest <= CON_DEST_GAME_LAST);
	return &con.messageBuffer[localClientNum].gamemsgWindows[dest - CON_DEST_GAME_FIRST];
}

// 004F55F0  client/cl_console.cpp:1462 (msgLen in EDI: link-time code generation)
// Appends a character to a message being built; the new length.
int CL_AddMessageChar(char *const msg, unsigned int msgLen, unsigned int msgMaxLen, char c)
{
	asserttext_at(1463, c != '\0', "c != '\\0'");
	assert_at(1464, msgLen + 1 <= msgMaxLen);
	msg[msgLen] = c;
	return msgLen + 1;
}

// 004F5670  client/cl_console.cpp:1472 (msg in EAX, msgLen in ECX: link-time code generation)
// Appends a string to a message being built; the new length.
int CL_AddMessageString(char *const msg, unsigned int msgLen, unsigned int msgMaxLen, const char *string)
{
	for (; *string; ++string)
		msgLen = CL_AddMessageChar(msg, msgLen, msgMaxLen, *string);
	return msgLen;
}

// 004F5700  client/cl_console.cpp:1488 (msg in ESI: link-time code generation)
// Appends an inline icon to a message: "^H" (or "^I", flipped), its width and height in 32nds clamped to [16, 127]
// and stored plus 16, the material name's length, then the name.
int CL_AddMessageIcon(char *const msg, unsigned int msgLen, unsigned int msgMaxLen, Material *iconShader,
                      float iconWidth, float iconHeight, bool horzFlipIcon)
{
	assert_at(1489, iconWidth > 0);
	assert_at(1490, iconHeight > 0);
	assert_at(1493, IsValidMaterialHandle( iconShader ));
	msgLen = CL_AddMessageChar(msg, msgLen, msgMaxLen, '^');
	msgLen = CL_AddMessageChar(msg, msgLen, msgMaxLen, horzFlipIcon ? 'I' : 'H');
	int width = Con_RoundToInt(iconWidth * 32.0f);
	if (width >= 127)
		width = 127;
	else if (width <= 16)
		width = 16;
	msgLen = CL_AddMessageChar(msg, msgLen, msgMaxLen, (char)(width + 16));
	int height = Con_RoundToInt(iconHeight * 32.0f);
	if (height >= 127)
		height = 127;
	else if (height <= 16)
		height = 16;
	msgLen = CL_AddMessageChar(msg, msgLen, msgMaxLen, (char)(height + 16));
	const char *name = *reinterpret_cast<const char *const *>(iconShader);  // Material::info.name
	const unsigned int namelen = (unsigned int)strlen(name);
	assert_at(1508, namelen < 256);
	msgLen = CL_AddMessageChar(msg, msgLen, msgMaxLen, (char)namelen);
	return CL_AddMessageString(msg, msgLen, msgMaxLen, name);
}

// 004F96D0  client/cl_console.cpp:1521
// A revive line in the obituary window: the icon, then the text, at cl_deathMessageWidth (or the console's width
// when that is 0).
void CL_ReviveMessagePrint(LocalClientNum_t localClientNum, const char *reviveString, Material *iconShader,
                           float iconWidth, float iconHeight, bool horzFlipIcon)
{
	char reviveMsg[1024];
	unsigned int reviveMsgLen =
		CL_AddMessageIcon(reviveMsg, 0, sizeof(reviveMsg), iconShader, iconWidth, iconHeight, horzFlipIcon);
	reviveMsgLen = CL_AddMessageString(reviveMsg, reviveMsgLen, sizeof(reviveMsg), reviveString);
	reviveMsgLen = CL_AddMessageChar(reviveMsg, reviveMsgLen, sizeof(reviveMsg), '\n');
	assertftext_at(1530, reviveMsgLen < sizeof(reviveMsg),
	               "reviveMsgLen) < ((sizeof( reviveMsg ) / (sizeof( reviveMsg[0] ) * (sizeof( reviveMsg ) != 4 || "
	               "sizeof( reviveMsg[0] ) <= 4)))",
	               "reviveMsgLen < ARRAY_COUNT( reviveMsg )\n\t%i, %i", reviveMsgLen, 1024);
	reviveMsg[reviveMsgLen] = 0;
	assert_at(1534, cl_deathMessageWidth);
	int pixelWidth = Dvar_GetInt(cl_deathMessageWidth);
	if (!pixelWidth)
		pixelWidth = con.visiblePixelWidth;
	CL_ConsolePrint(localClientNum, 6, reviveMsg, 0, pixelWidth, 0);
}

// 004F9810  client/cl_console.cpp:1547
// A kill line in the obituary window: "^<color>attacker^7 " (when there is an attacker), the weapon's icon, then
// " ^<color>victim" (and " <suicide text>" without an attacker), at cl_deathMessageWidth or the console's width. A
// line still being built in the console is finished first.
void CL_DeathMessagePrint(LocalClientNum_t localClientNum, const char *attackerName, char attackerColorIndex,
                          const char *victimName, char victimColorIndex, Material *iconShader, float iconWidth,
                          float iconHeight, bool horzFlipIcon)
{
	assert_at(1553, attackerName != 0);
	assert_at(1554, victimName != 0);
	asserttext_at(1555, victimColorIndex != '^' && victimColorIndex >= (unsigned char)'0' &&
	                        victimColorIndex <= (unsigned char)'9',
	              "((&victimColorIndex) && (*(&victimColorIndex) != '^') && (*(&victimColorIndex) >= ((unsigned char)'0')) && (*(&victimColorIndex) <= ((unsigned char)'9')))");
	asserttext_at(1556, attackerColorIndex != '^' && attackerColorIndex >= (unsigned char)'0' &&
	                        attackerColorIndex <= (unsigned char)'9',
	              "((&attackerColorIndex) && (*(&attackerColorIndex) != '^') && (*(&attackerColorIndex) >= ((unsigned char)'0')) && (*(&attackerColorIndex) <= ((unsigned char)'9')))");
	if (Dvar_GetBool(cl_noprint))
		return;
	if (!con.initialized)
	{
		Con_OneTimeInit();
		assert_at(1565, con.initialized);
	}
	if (con.lineOffset)
		Con_FinishTempLine(localClientNum, con.prevChannel, 0);
	ColorIndex('7');  // its result unused: the white below is a literal '7'
	char deathMsg[1024];
	unsigned int deathMsgLen = 0;
	if (*attackerName)
	{
		assertftext_at(1579, (unsigned char)'0' <= attackerColorIndex && attackerColorIndex <= (unsigned char)'9',
		               "((unsigned char)'0')) <= (attackerColorIndex) && (attackerColorIndex) <= (((unsigned char)'9')",
		               "attackerColorIndex not in [COLOR_FIRST, COLOR_LAST]\n\t%i not in [%i, %i]",
		               attackerColorIndex, '0', '9');
		deathMsgLen = CL_AddMessageChar(deathMsg, deathMsgLen, sizeof(deathMsg), '^');
		deathMsgLen = CL_AddMessageChar(deathMsg, deathMsgLen, sizeof(deathMsg), attackerColorIndex);
		deathMsgLen = CL_AddMessageString(deathMsg, deathMsgLen, sizeof(deathMsg), attackerName);
		deathMsgLen = CL_AddMessageChar(deathMsg, deathMsgLen, sizeof(deathMsg), '^');
		deathMsgLen = CL_AddMessageChar(deathMsg, deathMsgLen, sizeof(deathMsg), '7');
		deathMsgLen = CL_AddMessageChar(deathMsg, deathMsgLen, sizeof(deathMsg), ' ');
	}
	deathMsgLen = CL_AddMessageIcon(deathMsg, deathMsgLen, sizeof(deathMsg), iconShader, iconWidth, iconHeight,
	                                horzFlipIcon);
	assertftext_at(1590, (unsigned char)'0' <= victimColorIndex && victimColorIndex <= (unsigned char)'9',
	               "((unsigned char)'0')) <= (victimColorIndex) && (victimColorIndex) <= (((unsigned char)'9')",
	               "victimColorIndex not in [COLOR_FIRST, COLOR_LAST]\n\t%i not in [%i, %i]", victimColorIndex, '0',
	               '9');
	deathMsgLen = CL_AddMessageChar(deathMsg, deathMsgLen, sizeof(deathMsg), ' ');
	deathMsgLen = CL_AddMessageChar(deathMsg, deathMsgLen, sizeof(deathMsg), '^');
	deathMsgLen = CL_AddMessageChar(deathMsg, deathMsgLen, sizeof(deathMsg), victimColorIndex);
	deathMsgLen = CL_AddMessageString(deathMsg, deathMsgLen, sizeof(deathMsg), victimName);
	if (!*attackerName)
	{
		deathMsgLen = CL_AddMessageChar(deathMsg, deathMsgLen, sizeof(deathMsg), ' ');
		deathMsgLen = CL_AddMessageString(deathMsg, deathMsgLen, sizeof(deathMsg),
		                                  UI_SafeTranslateString("CGAME_QUAKE_SUICIDE"));
	}
	deathMsgLen = CL_AddMessageChar(deathMsg, deathMsgLen, sizeof(deathMsg), '\n');
	assertftext_at(1607, deathMsgLen < sizeof(deathMsg),
	               "deathMsgLen) < ((sizeof( deathMsg ) / (sizeof( deathMsg[0] ) * (sizeof( deathMsg ) != 4 || "
	               "sizeof( deathMsg[0] ) <= 4)))",
	               "deathMsgLen < ARRAY_COUNT( deathMsg )\n\t%i, %i", deathMsgLen, 1024);
	deathMsg[deathMsgLen] = 0;
	assert_at(1610, cl_deathMessageWidth);
	int pixelWidth = Dvar_GetInt(cl_deathMessageWidth);
	if (!pixelWidth)
		pixelWidth = con.visiblePixelWidth;
	CL_ConsolePrint(localClientNum, 6, deathMsg, 0, pixelWidth, 0);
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

// 004F5A50  client/cl_console.cpp:1852 (the string in ESI: link-time code generation)
// Text at the input line's pen position, in the console's font, a line's height down.
void ConDrawInput_Text(const char *str, const vec4_t &color)
{
	assert_at(1853, str);
	R_AddCmdDrawTextInternal(str, 0x7FFFFFFF, cls.consoleFont, conDrawInputGlob.x,
	                         conDrawInputGlob.y + conDrawInputGlob.fontHeight, 1.0f, 1.0f, 0.0f, color, 0);
}

// 004F5AE0  client/cl_console.cpp:1859 (the string in ESI: link-time code generation)
// The same, at most maxChars of it.
void ConDrawInput_TextLimitChars(const char *str, int maxChars, const vec4_t &color)
{
	assert_at(1860, str);
	R_AddCmdDrawTextInternal(str, maxChars, cls.consoleFont, conDrawInputGlob.x,
	                         conDrawInputGlob.y + conDrawInputGlob.fontHeight, 1.0f, 1.0f, 0.0f, color, 0);
}

// 004F5B70  client/cl_console.cpp:1879
// The same, then the pen moves past it.
void ConDrawInput_TextAndOver(LocalClientNum_t localClientNum, const char *str, const vec4_t &color)
{
	assert_at(1880, str);
	ConDrawInput_Text(str, color);
	// ConDrawInput_GetTextWidth (inlined)
	asserttext_at(1846, str, "text");
	conDrawInputGlob.x = (float)R_TextWidth(localClientNum, str, 0, cls.consoleFont) + conDrawInputGlob.x;
}

// 004F5C00  client/cl_console.cpp:1888 (the color in ESI: link-time code generation)
// A filled box with a 2-pixel border at half the color's brightness; nothing when it is transparent.
void ConDraw_Box(float x, float y, float w, float h, const vec4_t &color)
{
	if (color.v[3] == 0.0f)
		return;
	R_AddCmdDrawStretchPicInternal(x, y, w, h, 0.0f, 0.0f, 0.0f, 0.0f, color, cls.whiteMaterial);
	vec4_t darkColor;
	darkColor.v[0] = color.v[0] * 0.5f;
	darkColor.v[1] = color.v[1] * 0.5f;
	darkColor.v[2] = color.v[2] * 0.5f;
	darkColor.v[3] = color.v[3];
	R_AddCmdDrawStretchPicInternal(x, y, 2.0f, h, 0.0f, 0.0f, 0.0f, 0.0f, darkColor, cls.whiteMaterial);
	R_AddCmdDrawStretchPicInternal(x + w - 2.0f, y, 2.0f, h, 0.0f, 0.0f, 0.0f, 0.0f, darkColor, cls.whiteMaterial);
	R_AddCmdDrawStretchPicInternal(x, y, w, 2.0f, 0.0f, 0.0f, 0.0f, 0.0f, darkColor, cls.whiteMaterial);
	R_AddCmdDrawStretchPicInternal(x, y + h - 2.0f, w, 2.0f, 0.0f, 0.0f, 0.0f, 0.0f, darkColor, cls.whiteMaterial);
}

// 004F5E50  client/cl_console.cpp:1907 (the color in ESI: link-time code generation)
// A box around lines of the input area from the pen position to the console's right edge, 6 pixels of margin.
void ConDrawInput_Box(int lines, const vec4_t &color)
{
	const float x = conDrawInputGlob.x - 6.0f;
	ConDraw_Box(x, conDrawInputGlob.y - 6.0f, con.screenMax.v[0] - con.screenMin.v[0] - (x - con.screenMin.v[0]),
	            (float)lines * conDrawInputGlob.fontHeight + 12.0f, color);
}

// 004F5ED0  client/cl_console.cpp:1924
// The completion choice for the console's line, colored: the letters of the typed text found in order (each the next
// one sought) green, the rest white, then a space. Its length.
int Con_GetAutoCompleteColorCodedStringDiscontiguous(const char *query, const char *matchToText, int matchTextLen,
                                                     char *const colorCoded)
{
	assert_at(1932, query);
	assert_at(1933, matchToText);
	assert_at(1934, matchTextLen);
	int len = 0;
	bool isMatching = false;
	int matchLetter = tolower(*matchToText);
	for (const char *c = query; *c; c++)
	{
		const bool isMatch = tolower(*c) == matchLetter;
		if (isMatch)
			matchLetter = tolower(*++matchToText);
		if (isMatch != isMatching)
		{
			isMatching = isMatch;
			strcpy(&colorCoded[len], isMatch ? "^2" : "^7");
			len += 2;
		}
		colorCoded[len++] = *c;
	}
	strcpy(&colorCoded[len], "^7 ");
	assert_at(1965, strlen( colorCoded ) > 0);
	return len + 3;
}

// 004F6050  client/cl_console.cpp:1971 (colorCoded in EAX: link-time code generation)
// The same for a prefix-only match: the typed text where it appears green, then a space; its length. Not appearing,
// the choice as it is, and 0.
int Con_GetAutoCompleteColorCodedStringContiguous(const char *query, const char *matchToText, int matchTextLen,
                                                  char *const colorCoded)
{
	assert_at(1976, query);
	assert_at(1977, matchToText);
	assert_at(1978, matchTextLen);
	int len = 0;
	const char *match = I_stristr(query, matchToText);
	if (match)
	{
		len = (int)(match - query);
		strncpy(colorCoded, query, len);
		strcpy(&colorCoded[len], "^2");
		len += 2;
		const int matchLen = (int)strlen(matchToText);
		strncpy(&colorCoded[len], match, matchLen);
		len += matchLen;
		strcpy(&colorCoded[len], "^7");
		len += 2;
		strcpy(&colorCoded[len], match + matchLen);
		len += (int)strlen(match + matchLen);
		colorCoded[len++] = ' ';
		colorCoded[len] = 0;
	}
	else
	{
		assert_at(2003, strlen( query ) > 0);
		strcpy(colorCoded, query);
	}
	assert_at(2007, strlen( colorCoded ) > 0);
	return len;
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

// 004F6340  client/cl_console.cpp:2073
// Cmd_ForEach's and Dvar_ForEachName's callback while drawing: counts a name matching the line, keeping it as the
// completion choice when it is the one cycled to; an exact match is noted.
void ConDrawInput_IncrMatchCounter(const char *str)
{
	if (!Con_IsAutoCompleteMatch(str, conDrawInputGlob.inputText, conDrawInputGlob.inputTextLen))
		return;
	if (conDrawInputGlob.matchCount == conDrawInputGlob.matchIndex)
		I_strncpyz(conDrawInputGlob.autoCompleteChoice, str, sizeof(conDrawInputGlob.autoCompleteChoice));
	++conDrawInputGlob.matchCount;
	if (!str[conDrawInputGlob.inputTextLen])
		conDrawInputGlob.hasExactMatch = true;
}

// 004F63A0  client/cl_console.cpp:2086
// Dvar_ForEachName's callback while drawing the matches: a matching dvar's name (24 characters at
// most) and, 200 pixels on, its value (40), then the next line.
void ConDrawInput_DvarMatch(const char *str)
{
	assert_at(2087, str);
	if (!Con_IsAutoCompleteMatch(str, conDrawInputGlob.inputText, conDrawInputGlob.inputTextLen))
		return;
	ConDrawInput_TextLimitChars(str, 24, con_inputDvarMatchColor);
	conDrawInputGlob.x += 200.0f;
	ConDrawInput_TextLimitChars(Dvar_GetVariantString(Dvar_FindVar(str)), 40, con_inputDvarValueColor);
	conDrawInputGlob.y += conDrawInputGlob.fontHeight;
	conDrawInputGlob.x = conDrawInputGlob.leftX;
}

// 004F6460  client/cl_console.cpp:2102 (folded with CG_SortPlayersAlphabeticallyComparator)
// qsort's comparison for a list of strings, ignoring case.
int ConDrawInput_CompareStrings(const void *a, const void *b)
{
	return I_stricmp(*(const char *const *)a, *(const char *const *)b);
}

// 004F6480  client/cl_console.cpp:2108
// Where the console line's first argument starts: past leading spaces, the command, and the spaces after it
// (B0075: no stop at the line's end, for a line without an argument).
int ConDrawInput_TextFieldFirstArgChar()
{
	int i = 0;
	while (isspace(g_consoleField.buffer[i]))
		++i;
	while (!isspace(g_consoleField.buffer[i]))
		++i;
	while (isspace(g_consoleField.buffer[i]))
		++i;
	return i;
}

// 004F6510  client/cl_console.cpp:2124
// The files a command's argument completes to, in a hint box under the argument: those starting with what is typed,
// without their extension, sorted; nothing at all past 16 of them or 1 KB of names.
void ConDrawInput_AutoCompleteArg(LocalClientNum_t localClientNum, const char **const stringList, int stringCount)
{
	const char *prefix = Cmd_Argv(1);
	const int prefixLen = (int)strlen(prefix);
	if (!prefixLen)
		return;
	const char *matches[16];
	char matchBuffer[1024];
	int matchCount = 0;
	int matchLenMax = 0;
	unsigned int matchBufferUsed = 0;
	for (int stringIndex = 0; stringIndex < stringCount; stringIndex++)
	{
		if (I_strnicmp(prefix, stringList[stringIndex], prefixLen))
			continue;
		if (matchCount == 16)
			return;
		if (strlen(stringList[stringIndex]) + matchBufferUsed >= sizeof(matchBuffer))
			return;
		matches[matchCount] = &matchBuffer[matchBufferUsed];
		Com_StripExtension(stringList[stringIndex], &matchBuffer[matchBufferUsed]);
		matchBufferUsed += (unsigned int)strlen(matches[matchCount]) + 1;
		// ConDrawInput_GetTextWidth (inlined)
		asserttext_at(1846, matches[matchCount], "text");
		const int matchLen = R_TextWidth(localClientNum, matches[matchCount], 0, cls.consoleFont);
		if (matchLen > matchLenMax)
			matchLenMax = matchLen;
		++matchCount;
	}
	if (!matchCount)
		return;
	qsort(matches, matchCount, sizeof(matches[0]), ConDrawInput_CompareStrings);
	const float x = (float)R_TextWidth(localClientNum, g_consoleField.buffer, ConDrawInput_TextFieldFirstArgChar(),
	                                   cls.consoleFont) +
	                conDrawInputGlob.leftX - 6.0f;
	const float y = con.screenMin.v[1] + conDrawInputGlob.fontHeight + 6.0f;
	const float h = (float)matchCount * conDrawInputGlob.fontHeight + 12.0f;
	vec4_t inputHintBoxColor;
	Dvar_GetVec4(con_inputHintBoxColor, inputHintBoxColor);
	ConDraw_Box(x, y, (float)matchLenMax + 12.0f, h, inputHintBoxColor);
	conDrawInputGlob.x = x + 6.0f;
	conDrawInputGlob.y = y + 6.0f;
	conDrawInputGlob.leftX = conDrawInputGlob.x;
	for (int matchIndex = 0; matchIndex < matchCount; matchIndex++)
	{
		ConDrawInput_Text(matches[matchIndex], con_inputDvarInfoColor);
		conDrawInputGlob.y += conDrawInputGlob.fontHeight;
		conDrawInputGlob.x = conDrawInputGlob.leftX;
	}
}

// 004F6880  client/cl_console.cpp:2190 (the dvar in EAX: link-time code generation)
// How many lines a dvar's description takes.
int ConDrawInput_GetDvarDescriptionLines(const dvar_t *dvar)
{
	const char *description = Dvar_GetDescription(dvar);
	assert_at(2196, description);
	const int len = (int)strlen(description);
	int lineCount = 1;
	for (int i = 0; i < len; i++)
	{
		if (description[i] == '\n')
			++lineCount;
	}
	return lineCount;
}

// 004F68E0  client/cl_console.cpp:2209
// Dvar_ForEachName's callback with a single dvar matching: its name and value in a hint box, the latched value when
// one is waiting, the default; then a second box with its description and its domain; then, for an enum dvar with
// its value being typed, the values it completes to.
void ConDrawInput_DetailedDvarMatch(LocalClientNum_t localClientNum, const char *str)
{
	assert_at(2218, str);
	if (!Con_IsAutoCompleteMatch(str, conDrawInputGlob.inputText, conDrawInputGlob.inputTextLen) ||
	    (conDrawInputGlob.hasExactMatch && str[conDrawInputGlob.inputTextLen]))
		return;
	const dvar_t *dvar = Dvar_FindVar(str);
	assert_at(2226, dvar);
	const bool hasLatchedValue = Dvar_HasLatchedValue(dvar);
	vec4_t inputHintBoxColor;
	Dvar_GetVec4(con_inputHintBoxColor, inputHintBoxColor);
	ConDrawInput_Box(hasLatchedValue + 2, inputHintBoxColor);
	ConDrawInput_TextLimitChars(str, 24, con_inputDvarMatchColor);
	conDrawInputGlob.x += 200.0f;
	ConDrawInput_TextLimitChars(Dvar_DisplayableValue(dvar), 40, con_inputDvarValueColor);
	conDrawInputGlob.y += conDrawInputGlob.fontHeight;
	conDrawInputGlob.x = conDrawInputGlob.leftX;
	if (hasLatchedValue)
	{
		ConDrawInput_Text("  latched value", con_inputDvarInactiveValueColor);
		conDrawInputGlob.x += 200.0f;
		ConDrawInput_TextLimitChars(Dvar_DisplayableLatchedValue(dvar), 40, con_inputDvarInactiveValueColor);
		conDrawInputGlob.y += conDrawInputGlob.fontHeight;
		conDrawInputGlob.x = conDrawInputGlob.leftX;
	}
	ConDrawInput_Text("  default", con_inputDvarInactiveValueColor);
	conDrawInputGlob.x += 200.0f;
	ConDrawInput_TextLimitChars(Dvar_DisplayableResetValue(dvar), 40, con_inputDvarInactiveValueColor);
	conDrawInputGlob.y += conDrawInputGlob.fontHeight;
	conDrawInputGlob.y += conDrawInputGlob.fontHeight;
	conDrawInputGlob.x = conDrawInputGlob.leftX;
	const dvarType_t dvarType = Dvar_GetType(dvar);
	char dvarInfo[1024];
	int infoLineCount;
	Dvar_DomainToString_GetLines(dvarType, Dvar_GetDomain(dvar), dvarInfo, sizeof(dvarInfo), &infoLineCount);
	const char *description = Dvar_GetDescription(dvar);
	const int descriptionLineCount = description ? ConDrawInput_GetDvarDescriptionLines(dvar) : 0;
	ConDrawInput_Box(descriptionLineCount + infoLineCount + 1, inputHintBoxColor);
	if (description)
	{
		ConDrawInput_Text(description, con_inputDvarDescriptionColor);
		for (int i = 0; i < descriptionLineCount; i++)
		{
			conDrawInputGlob.y += conDrawInputGlob.fontHeight;
			conDrawInputGlob.x = conDrawInputGlob.leftX;
		}
	}
	ConDrawInput_Text(dvarInfo, con_inputDvarInfoColor);
	conDrawInputGlob.y += conDrawInputGlob.fontHeight;
	conDrawInputGlob.x = conDrawInputGlob.leftX;
	if (dvarType == DVAR_TYPE_ENUM && Cmd_Argc() == 2)
	{
		const int stringCount = Dvar_GetDomainEnumStringCount(dvar);
		ConDrawInput_AutoCompleteArg(localClientNum, Dvar_GetDomainEnumStrings(dvar), stringCount);
	}
}

// 004F6DB0  client/cl_console.cpp:2287
// Cmd_ForEach's callback with a single command matching: its name in a hint box (the exact one only, when there is
// one), then, once an argument is being typed, the files it completes to.
void ConDrawInput_DetailedCmdMatch(LocalClientNum_t localClientNum, const char *str)
{
	assert_at(2293, str);
	if (!Con_IsAutoCompleteMatch(str, conDrawInputGlob.inputText, conDrawInputGlob.inputTextLen) ||
	    (conDrawInputGlob.hasExactMatch && str[conDrawInputGlob.inputTextLen]))
		return;
	vec4_t inputHintBoxColor;
	Dvar_GetVec4(con_inputHintBoxColor, inputHintBoxColor);
	ConDrawInput_Box(1, inputHintBoxColor);
	ConDrawInput_Text(str, con_inputCommandMatchColor);
	conDrawInputGlob.y += conDrawInputGlob.fontHeight;
	conDrawInputGlob.x = conDrawInputGlob.leftX;
	if (Cmd_Argc() != 2)
		return;
	int fileCount;
	const char **files = Cmd_GetAutoCompleteFileList(str, &fileCount, 12);
	if (!fileCount)
		return;
	ConDrawInput_AutoCompleteArg(localClientNum, files, fileCount);
	Sys_FreeFileList((char **)files);
}

// 004F6F30  client/cl_console.cpp:2321
// Cmd_ForEach's callback while drawing the matches: a matching command's name, then the next line.
void ConDrawInput_CmdMatch(const char *str)
{
	assert_at(2322, str);
	if (!Con_IsAutoCompleteMatch(str, conDrawInputGlob.inputText, conDrawInputGlob.inputTextLen))
		return;
	ConDrawInput_Text(str, con_inputCommandMatchColor);
	conDrawInputGlob.y += conDrawInputGlob.fontHeight;
	conDrawInputGlob.x = conDrawInputGlob.leftX;
}

// 004F6FB0  client/cl_console.cpp:2333
// The console's line showing the completion choice instead of what was typed (after the dvar command, for one),
// colored by how it matches, the cursor after it.
void Con_DrawAutoCompleteChoice(LocalClientNum_t localClientNum, bool isDvarCommand, const char *originalCommand)
{
	char colorCodedLine[256];
	const char *inputText = conDrawInputGlob.inputText;
	const int inputTextLen = conDrawInputGlob.inputTextLen;
	const int prefixLen = isDvarCommand ? sprintf(colorCodedLine, "^2%s ", originalCommand) : 0;
	int choiceLen;
	if (Dvar_GetBool(con_matchPrefixOnly))
		choiceLen = Con_GetAutoCompleteColorCodedStringContiguous(conDrawInputGlob.autoCompleteChoice, inputText,
		                                                          inputTextLen, &colorCodedLine[prefixLen]);
	else
		choiceLen = Con_GetAutoCompleteColorCodedStringDiscontiguous(conDrawInputGlob.autoCompleteChoice, inputText,
		                                                             inputTextLen, &colorCodedLine[prefixLen]);
	const int x = (int)conDrawInputGlob.x;
	const int cursorPos = prefixLen + choiceLen;
	const int y = (int)conDrawInputGlob.y;
	assert_at(2344, strlen( colorCodedLine ) > 0);
	const int drawLen = SEH_PrintStrlen(colorCodedLine);
	assertf_at(2346, (drawLen > 0), "(colorCodedLine) = %s", colorCodedLine);
	Field_DrawTextOverride(localClientNum, &g_consoleField, x, y, 5, 5, colorCodedLine, drawLen, cursorPos, false);
}

// 004F7110  client/cl_console.cpp:2352 (localClientNum in EDX: link-time code generation)
// The console's line at the pen position.
void Con_DrawInputPrompt(LocalClientNum_t localClientNum)
{
	Field_Draw(localClientNum, &g_consoleField, (int)conDrawInputGlob.x, (int)conDrawInputGlob.y, 5, 5, false);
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

// 004F9D00  client/cl_console.cpp:2382
// The console's input area: the version prompt in a box, then the line. With text typed (the dvar's name after a
// dvar command), it counts the commands and dvars matching (as for Tab: by prefix while few enough show, with
// con_matchPrefixOnly set) and shows the line with the completion choice, if one is cycled to, then a hint: how
// many match when too many, a single match in detail, or the matches listed.
void Con_DrawInput(LocalClientNum_t localClientNum)
{
	assert_at(2390, Sys_IsMainThread() || Sys_IsRenderThread());
	if (!Key_IsCatcherActive(localClientNum, KEYCATCH_CONSOLE))
		return;
	const char *buildName = Com_GetBuildName();
	const int buildNumber = Com_GetBuildNumber();
	const char *promptString = va("%s.%s.%d: %s> ", "1", "0", buildNumber, buildName);
	conDrawInputGlob.fontHeight = (float)R_TextHeight(cls.consoleFont);
	conDrawInputGlob.x = con.screenMin.v[0] + 6.0f;
	conDrawInputGlob.y = con.screenMin.v[1] + 6.0f;
	conDrawInputGlob.leftX = conDrawInputGlob.x;
	vec4_t inputBoxColor;
	Dvar_GetVec4(con_inputBoxColor, inputBoxColor);
	ConDrawInput_Box(1, inputBoxColor);
	ConDrawInput_TextAndOver(localClientNum, promptString, con_versionColor);
	conDrawInputGlob.leftX = conDrawInputGlob.x;
	g_consoleField.widthInPixels = (int)(con.screenMax.v[0] - 6.0f - conDrawInputGlob.x);
	const char *originalCommand = Con_TokenizeInput();
	conDrawInputGlob.inputText = originalCommand;
	conDrawInputGlob.inputTextLen = (int)strlen(originalCommand);
	conDrawInputGlob.autoCompleteChoice[0] = 0;
	if (!conDrawInputGlob.inputTextLen)
	{
		conDrawInputGlob.mayAutoComplete = false;
		Field_Draw(localClientNum, &g_consoleField, (int)conDrawInputGlob.x, (int)conDrawInputGlob.y, 5, 5, false);
		Cmd_EndTokenizedString();
		return;
	}
	bool isDvarCommand = false;
	if (Cmd_Argc() > 1 && Con_IsDvarCommand(conDrawInputGlob.inputText))
	{
		isDvarCommand = true;
		conDrawInputGlob.inputText = Cmd_Argv(1);
		conDrawInputGlob.inputTextLen = (int)strlen(conDrawInputGlob.inputText);
		if (!conDrawInputGlob.inputTextLen)
		{
			conDrawInputGlob.mayAutoComplete = false;
			Con_DrawInputPrompt(localClientNum);
			Cmd_EndTokenizedString();
			return;
		}
	}
	const bool matchPrefixOnly = Dvar_GetBool(con_matchPrefixOnly);
	conDrawInputGlob.hasExactMatch = false;
	conDrawInputGlob.matchCount = 0;
	bool countAll = true;
	if (matchPrefixOnly)
	{
		con_ignoreMatchPrefixOnly = true;
		Dvar_ForEachName(ConDrawInput_IncrMatchCounter);
		if (!isDvarCommand)
			Cmd_ForEach(ConDrawInput_IncrMatchCounter);
		countAll = false;
		if (conDrawInputGlob.matchCount > con_inputMaxMatchesShown)
		{
			conDrawInputGlob.hasExactMatch = false;
			conDrawInputGlob.matchCount = 0;
			con_ignoreMatchPrefixOnly = false;
			Dvar_ForEachName(ConDrawInput_IncrMatchCounter);
			Cmd_ForEach(ConDrawInput_IncrMatchCounter);  // B0080: commands too, after a dvar command
			if (!conDrawInputGlob.matchCount)
			{
				conDrawInputGlob.hasExactMatch = false;
				conDrawInputGlob.matchCount = 0;
				con_ignoreMatchPrefixOnly = true;
				countAll = true;
			}
		}
	}
	else
	{
		con_ignoreMatchPrefixOnly = false;
	}
	if (countAll)
	{
		Dvar_ForEachName(ConDrawInput_IncrMatchCounter);
		if (!isDvarCommand)
			Cmd_ForEach(ConDrawInput_IncrMatchCounter);
	}
	const int matchCount = conDrawInputGlob.matchCount;
	if (!matchCount)
	{
		Con_DrawInputPrompt(localClientNum);
		Cmd_EndTokenizedString();
		return;
	}
	if (conDrawInputGlob.matchIndex < matchCount && conDrawInputGlob.autoCompleteChoice[0])
	{
		if (conDrawInputGlob.matchIndex < 0)
			Con_DrawInputPrompt(localClientNum);
		else
			Con_DrawAutoCompleteChoice(localClientNum, isDvarCommand, originalCommand);
	}
	else
	{
		conDrawInputGlob.matchIndex = -1;
		Con_DrawInputPrompt(localClientNum);
	}
	conDrawInputGlob.y = conDrawInputGlob.y + conDrawInputGlob.fontHeight + conDrawInputGlob.fontHeight;
	conDrawInputGlob.x = conDrawInputGlob.leftX;
	vec4_t inputHintBoxColor;
	Dvar_GetVec4(con_inputHintBoxColor, inputHintBoxColor);
	if (matchCount > con_inputMaxMatchesShown)
	{
		const char *tooMany =
			va("%i matches (too many to show here, press shift+tilde to open full console)", matchCount);
		ConDrawInput_Box(1, inputHintBoxColor);
		ConDrawInput_Text(tooMany, con_inputDvarMatchColor);
	}
	else if (matchCount == 1 || (conDrawInputGlob.hasExactMatch && Con_AnySpaceAfterCommand()))
	{
		Dvar_ForEachName(localClientNum, ConDrawInput_DetailedDvarMatch);
		if (!isDvarCommand)
			Cmd_ForEach(localClientNum, ConDrawInput_DetailedCmdMatch);
	}
	else
	{
		ConDrawInput_Box(matchCount, inputHintBoxColor);
		Dvar_ForEachName(ConDrawInput_DvarMatch);
		if (!isDvarCommand)
			Cmd_ForEach(ConDrawInput_CmdMatch);
	}
	Cmd_EndTokenizedString();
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

// 004F7290  client/cl_console.cpp:2629
// A typewriter click for each letter of a line being typed out, at most one per print step; none once the typing
// (or the decay start, if later) is over. B0084: a print speed of 0 divides by zero.
void TypewriterSounds(LocalClientNum_t localClientNum, const MessageWindow *msgwnd, MessageLine *line)
{
	if (!Dvar_GetBool(con_typewriterEnabledSounds))
		return;
	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	const int typingTime = cl->serverTime - line->typingStartTime;
	const int lastSoundTime = line->lastTypingSoundTime - line->typingStartTime;
	const int printCnt = PrintableCharsCount(msgwnd, line);
	const int typewriterPrintSpeed = Dvar_GetInt(con_typewriterPrintSpeed);
	const int printTime = typewriterPrintSpeed * printCnt;
	int soundTime = Dvar_GetInt(con_typewriterDecayStartTime);
	if (soundTime < printTime)
		soundTime = printTime;
	if (typingTime > soundTime || typingTime > printTime ||
	    lastSoundTime >= typingTime / typewriterPrintSpeed * typewriterPrintSpeed)
		return;
	SndEntHandle ent;
	ent.handle = ((localClientNum & 3) << 17) | 0x80FFF;
	SND_Play("uin_typewriter", 0, 1.0f, ent, 0, 0, false);
	line->lastTypingSoundTime = cl->serverTime;
}

// 004F7370  client/cl_console.cpp:2680
// One line of a HUD message window, aligned by textAlignMode (bits 0-1 horizontal: 1 centred, 2 right; bits 2-3
// vertical: 4 below, 8 half below) and placed on screen. Typewriter lines (flag 1) use the HUD font and type out
// letter by letter; with flag 0x40 they pulse instead, coloured by the con_typewriterColor dvars (glow: checkpoint
// 0x10, completed 4, failed 8, otherwise updated). Other lines draw plainly, with a green glow for subtitles (0x20).
void Con_DrawMessageLineOnHUD(LocalClientNum_t localClientNum, const ScreenPlacement *scrPlace, int x, int y,
                              int charHeight, int horzAlign, int vertAlign, Font_s *font, const MessageWindow *msgwnd,
                              int lineIdx, vec4_t &color, int textStyle, float msgwndScale, int textAlignMode)
{
	T6_STATIC const vec4_t MY_GLOWCOLOR T6_AT("Con_DrawMessageLineOnHUD", "MY_GLOWCOLOR");
	const int time = CL_GetLocalClientGlobals(localClientNum)->serverTime;
	assert_at(2619, msgwnd);
	MessageLine *line = &msgwnd->lines[lineIdx];
	if (time < line->typingStartTime)
		return;
	if (line->flags & 1)
		font = UI_GetFontHandle(0, 1, 1.0f);
	float xScale = R_NormalizedTextScale(font, (float)charHeight * 0.020833334f * msgwndScale);
	float yScale = xScale;
	switch (textAlignMode & 3)
	{
	case 1:
		x += (int)((float)R_ConsoleTextWidth(msgwnd->circularTextBuffer, msgwnd->textBufSize, line->textBufPos,
		                                     line->textBufSize, font) *
		           xScale * -0.5f);
		break;
	case 2:
		x -= (int)((float)R_ConsoleTextWidth(msgwnd->circularTextBuffer, msgwnd->textBufSize, line->textBufPos,
		                                     line->textBufSize, font) *
		           xScale);
		break;
	}
	switch (textAlignMode & 0xC)
	{
	case 4:
		y += (int)((float)R_TextHeight(font) * yScale);
		break;
	case 8:
		y += (int)((float)R_TextHeight(font) * yScale * 0.5f);
		break;
	}
	float xAdj = (float)x;
	float yAdj = (float)y;
	ScrPlace_ApplyRect(scrPlace, &xAdj, &yAdj, &xScale, &yScale, horzAlign, vertAlign);
	if (!(line->flags & 1))
	{
		if (line->flags & 0x20)
			R_AddCmdDrawConsoleTextSubtitleInternal(msgwnd->circularTextBuffer, msgwnd->textBufSize, line->textBufPos,
			                                        line->textBufSize, font, xAdj, yAdj, xScale, yScale, color,
			                                        textStyle, MY_GLOWCOLOR);
		else
			R_AddCmdDrawConsoleTextInternal(msgwnd->circularTextBuffer, msgwnd->textBufSize, line->textBufPos,
			                                line->textBufSize, font, xAdj, yAdj, xScale, yScale, color, textStyle);
		return;
	}
	if (!(line->flags & 0x40))
	{
		TypewriterSounds(localClientNum, msgwnd, line);
		R_AddCmdDrawConsoleTextTypewriterFXInternal(
			msgwnd->circularTextBuffer, msgwnd->textBufSize, line->textBufPos, line->textBufSize, font, xAdj, yAdj,
			xScale, yScale, color, textStyle, line->typingStartTime, Dvar_GetInt(con_typewriterPrintSpeed),
			Dvar_GetInt(con_typewriterDecayStartTime), Dvar_GetInt(con_typewriterDecayDuration));
		return;
	}
	vec3_t typewriterColorBase;
	Dvar_GetVec3(con_typewriterColorBase, typewriterColorBase);
	vec4_t typewriterColor;
	typewriterColor.v[0] = typewriterColorBase.v[0];
	typewriterColor.v[1] = typewriterColorBase.v[1];
	typewriterColor.v[2] = typewriterColorBase.v[2];
	typewriterColor.v[3] = 1.0f;
	vec4_t glowColor;
	if (line->flags & 0x10)
		Dvar_GetVec4(con_typewriterColorGlowCheckpoint, glowColor);
	else if (line->flags & 4)
		Dvar_GetVec4(con_typewriterColorGlowCompleted, glowColor);
	else if (line->flags & 8)
		Dvar_GetVec4(con_typewriterColorGlowFailed, glowColor);
	else
		Dvar_GetVec4(con_typewriterColorGlowUpdated, glowColor);
	TypewriterSounds(localClientNum, msgwnd, line);
	R_AddCmdDrawConsoleTextPulseFXInternal(
		msgwnd->circularTextBuffer, msgwnd->textBufSize, line->textBufPos, line->textBufSize, font, xAdj, yAdj, xScale,
		yScale, typewriterColor, textStyle, glowColor, line->typingStartTime, Dvar_GetInt(con_typewriterPrintSpeed),
		Dvar_GetInt(con_typewriterDecayStartTime), Dvar_GetInt(con_typewriterDecayDuration),
		cgMedia.textDecodeCharacters, cgMedia.textDecodeCharactersGlow);
}

// 004F77D0  client/cl_console.cpp:2778
// Drops a window's oldest lines whose messages have ended.
void Con_CullFinishedLines(int serverTime, MessageWindow *msgwnd)
{
	assert_at(2787, msgwnd);
	assert_at(2788, msgwnd->lineCount > 0);
	while (msgwnd->activeLineCount)
	{
		const MessageLine *line = &msgwnd->lines[msgwnd->firstLineIndex];
		assertftext_at(2794, (unsigned)line->messageIndex < (unsigned)msgwnd->lineCount,
		               "unsigned)(line->messageIndex) < (unsigned)(msgwnd->lineCount",
		               "line->messageIndex doesn't index msgwnd->lineCount\n\t%i not in [0, %i)", line->messageIndex,
		               msgwnd->lineCount);
		if (serverTime - msgwnd->messages[line->messageIndex].endTime < 0)
			return;
		Con_FreeFirstMessageWindowLine(msgwnd);
	}
}

// 004F7900  client/cl_console.cpp:2805
// A message's opacity: fading out over the window's fadeOut before it ends, and in over its fadeIn after it starts
// (or, scrolling into place, over the end of the scroll time; hidden before that).
float Con_GetMessageAlpha(Message *message, MessageWindow *msgwnd, int serverTime, bool scrollsIntoPlace)
{
	float curalpha = 1.0f;
	assert_at(2813, message);
	assert_at(2814, msgwnd);
	if (message->endTime - serverTime < msgwnd->fadeOut)
	{
		assertf_at(2821, (msgwnd->fadeOut > 0), "(msgwnd->fadeOut) = %i", msgwnd->fadeOut);
		curalpha = (float)(message->endTime - serverTime) / (float)msgwnd->fadeOut;
	}
	int fadeTime;
	if (scrollsIntoPlace && msgwnd->scrollTime > msgwnd->fadeIn)
	{
		const int age = serverTime - message->startTime;
		if (age >= msgwnd->scrollTime)
			return -curalpha >= 0.0f ? 0.0f : curalpha;
		if (age <= msgwnd->scrollTime - msgwnd->fadeIn)
			return 0.0f;
		assertf_at(2833, (msgwnd->fadeIn > 0), "(msgwnd->fadeIn) = %i", msgwnd->fadeIn);
		fadeTime = msgwnd->fadeIn - message->startTime - msgwnd->scrollTime + serverTime;
	}
	else
	{
		if (!msgwnd->fadeIn || serverTime - message->startTime >= msgwnd->fadeIn)
			return -curalpha >= 0.0f ? 0.0f : curalpha;
		fadeTime = serverTime - message->startTime;
	}
	curalpha = (float)fadeTime / (float)msgwnd->fadeIn * curalpha;
	if (-curalpha >= 0.0f)
		curalpha = 0.0f;
	return curalpha;
}

// 004F7A90  client/cl_console.cpp:2852 (localClientNum in ECX, msgwnd in EDX)
// A window's lines newest first, each a line further from y (up or down) and drawn while its message lasts. The lines
// first slide by how far the newer ones are still scrolling into place (a demo's messages from more than a second
// ahead don't count).
void Con_DrawMessageWindowNewToOld(LocalClientNum_t localClientNum, MessageWindow *msgwnd, int x, int y,
                                   int hudCharHeight, int horzAlign, int vertAlign, bool up, Font_s *font,
                                   vec4_t &color, int textStyle, float msgwndScale, int textAlignMode)
{
	assert_at(2869, msgwnd);
	const int serverTime = CL_GetLocalClientGlobals(localClientNum)->serverTime;
	Con_CullFinishedLines(serverTime, msgwnd);
	if (!up)
		y -= hudCharHeight;
	int lineOffset;
	for (lineOffset = 0; lineOffset < msgwnd->activeLineCount; ++lineOffset)
	{
		assert_at(2880, msgwnd->lineCount > 0);
		const int imod = (msgwnd->firstLineIndex + lineOffset) % msgwnd->lineCount;
		assertftext_at(2882, (unsigned)imod < (unsigned)msgwnd->lineCount,
		               "unsigned)(imod) < (unsigned)(msgwnd->lineCount",
		               "imod doesn't index msgwnd->lineCount\n\t%i not in [0, %i)", imod, msgwnd->lineCount);
		const MessageLine *line = &msgwnd->lines[imod];
		assertftext_at(2884, (unsigned)line->messageIndex < (unsigned)msgwnd->lineCount,
		               "unsigned)(line->messageIndex) < (unsigned)(msgwnd->lineCount",
		               "line->messageIndex doesn't index msgwnd->lineCount\n\t%i not in [0, %i)", line->messageIndex,
		               msgwnd->lineCount);
		const Message *message = &msgwnd->messages[line->messageIndex];
		if (Demo_IsPlaying() && message->startTime > serverTime + 1000)
			continue;
		const int age = serverTime - message->startTime;
		if (age >= msgwnd->scrollTime)
			continue;
		const float frac = 1.0f - (float)age / (float)msgwnd->scrollTime;
		float scrolled = frac - 1.0f < 0.0f ? frac : 1.0f;
		if (-frac >= 0.0f)
			scrolled = 0.0f;
		if (up)
			y += Con_RoundToInt((float)hudCharHeight * scrolled);
		else
			y -= Con_RoundToInt((float)hudCharHeight * scrolled);
	}
	vec4_t finalColor = color;
	const ScreenPlacement *scrPlaceView = ScrPlace_GetView(localClientNum);
	for (lineOffset = msgwnd->activeLineCount - 1; lineOffset >= 0; --lineOffset)
	{
		const int imod = (msgwnd->firstLineIndex + lineOffset) % msgwnd->lineCount;
		assertftext_at(2912, (unsigned)imod < (unsigned)msgwnd->lineCount,
		               "unsigned)(imod) < (unsigned)(msgwnd->lineCount",
		               "imod doesn't index msgwnd->lineCount\n\t%i not in [0, %i)", imod, msgwnd->lineCount);
		const MessageLine *line = &msgwnd->lines[imod];
		assertftext_at(2915, (unsigned)line->messageIndex < (unsigned)msgwnd->lineCount,
		               "unsigned)(line->messageIndex) < (unsigned)(msgwnd->lineCount",
		               "line->messageIndex doesn't index msgwnd->lineCount\n\t%i not in [0, %i)", line->messageIndex,
		               msgwnd->lineCount);
		Message *message = &msgwnd->messages[line->messageIndex];
		if (up)
			y -= hudCharHeight;
		else
			y += hudCharHeight;
		if (serverTime - message->endTime < 0)
		{
			finalColor.v[3] = Con_GetMessageAlpha(message, msgwnd, serverTime, true) * color.v[3];
			Con_DrawMessageLineOnHUD(localClientNum, scrPlaceView, x, y, hudCharHeight, horzAlign, vertAlign, font,
			                         msgwnd, imod, finalColor, textStyle, msgwndScale, textAlignMode);
		}
	}
}

// 004F7DD0  client/cl_console.cpp:2935 (localClientNum in ECX, msgwnd in EDX)
// A window's lines oldest first, a line apart from y (up or down), each drawn while its message lasts, sliding the
// rest of the way into place over the window's scroll time before its message ends.
void Con_DrawMessageWindowOldToNew(LocalClientNum_t localClientNum, MessageWindow *msgwnd, int x, int y,
                                   int charHeight, int horzAlign, int vertAlign, bool up, Font_s *font,
                                   vec4_t &color, int textStyle, float msgwndScale, int textAlignMode)
{
	assert_at(2953, msgwnd);
	const int serverTime = CL_GetLocalClientGlobals(localClientNum)->serverTime;
	Con_CullFinishedLines(serverTime, msgwnd);
	int v = y;
	if (up)
		v = y - charHeight;
	vec4_t finalColor = color;
	const ScreenPlacement *scrPlaceView = ScrPlace_GetView(localClientNum);
	const clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	for (int lineOffset = 0; lineOffset < msgwnd->activeLineCount; ++lineOffset)
	{
		assert_at(2971, msgwnd->lineCount > 0);
		const int imod = (msgwnd->firstLineIndex + lineOffset) % msgwnd->lineCount;
		assertftext_at(2973, (unsigned)imod < (unsigned)msgwnd->lineCount,
		               "unsigned)(imod) < (unsigned)(msgwnd->lineCount",
		               "imod doesn't index msgwnd->lineCount\n\t%i not in [0, %i)", imod, msgwnd->lineCount);
		const MessageLine *line = &msgwnd->lines[imod];
		assertftext_at(2975, (unsigned)line->messageIndex < (unsigned)msgwnd->lineCount,
		               "unsigned)(line->messageIndex) < (unsigned)(msgwnd->lineCount",
		               "line->messageIndex doesn't index msgwnd->lineCount\n\t%i not in [0, %i)", line->messageIndex,
		               msgwnd->lineCount);
		Message *message = &msgwnd->messages[line->messageIndex];
		if (Demo_IsPlaying() && message->startTime > serverTime + 1000)
			continue;
		if (cl->serverTime > message->endTime)
			continue;
		if (cl->serverTime > message->endTime - msgwnd->scrollTime)
		{
			const int scrollingTime = msgwnd->scrollTime - message->endTime + cl->serverTime;
			if (scrollingTime > 0)
			{
				assertf_at(2990, (msgwnd->scrollTime > 0), "(msgwnd->scrollTime) = %i", msgwnd->scrollTime);
				const float offset = (float)scrollingTime / (float)msgwnd->scrollTime * (float)charHeight;
				if (up)
					v += Con_RoundToInt(offset);
				else
					v -= Con_RoundToInt(offset);
			}
		}
		finalColor.v[3] = Con_GetMessageAlpha(message, msgwnd, cl->serverTime, false) * color.v[3];
		Con_DrawMessageLineOnHUD(localClientNum, scrPlaceView, x, v, charHeight, horzAlign, vertAlign, font, msgwnd,
		                         imod, finalColor, textStyle, msgwndScale, textAlignMode);
		if (up)
			v -= charHeight;
		else
			v += charHeight;
	}
}

// 004F80A0  client/cl_console.cpp:3030 (msgwnd in ESI)
// A window drawn by its mode, while the HUD shows (or at intermission): growing upwards newest first from the bottom
// (MWM_BOTTOMUP_ALIGN_BOTTOM), downwards newest first (MWM_TOPDOWN_ALIGN_TOP), or oldest first, downwards from the
// top (MWM_BOTTOMUP_ALIGN_TOP) or upwards (MWM_TOPDOWN_ALIGN_BOTTOM).
void Con_DrawMessageWindow(LocalClientNum_t localClientNum, MessageWindow *msgwnd, int x, int y, int charHeight,
                           int horzAlign, int vertAlign, Font_s *font, vec4_t &color, int textStyle,
                           float msgwndScale, msgwnd_mode_t mode, int textAlignMode)
{
	assert_at(3035, msgwnd);
	if (CL_GetLocalClientGlobals(localClientNum)->snap.ps.pm_type != PM_INTERMISSION &&
	    !CL_ShouldDisplayHud(localClientNum))
		return;
	switch (mode)
	{
	case MWM_BOTTOMUP_ALIGN_TOP:
	case MWM_TOPDOWN_ALIGN_BOTTOM:
		Con_DrawMessageWindowOldToNew(localClientNum, msgwnd, x, y, charHeight, horzAlign, vertAlign,
		                              mode == MWM_TOPDOWN_ALIGN_BOTTOM, font, color, textStyle, msgwndScale,
		                              textAlignMode);
		break;
	case MWM_BOTTOMUP_ALIGN_BOTTOM:
	case MWM_TOPDOWN_ALIGN_TOP:
		Con_DrawMessageWindowNewToOld(localClientNum, msgwnd, x, y, charHeight, horzAlign, vertAlign,
		                              mode == MWM_BOTTOMUP_ALIGN_BOTTOM, font, color, textStyle, msgwndScale,
		                              textAlignMode);
		break;
	default:
		assertfail_at(3053, "unhandled case");
		break;
	}
}

// 004F81D0  client/cl_console.cpp:3059
// A game message window (the HUD's obituaries, chat and so on), unless the game is paused: font scale 1 is 48 high,
// and split screen scales the window by its own dvar.
void Con_DrawGameMessageWindow(LocalClientNum_t localClientNum, int windowIndex, int xPos, int yPos, int horzAlign,
                               int vertAlign, Font_s *font, float fontScale, vec4_t &color, int textStyle,
                               int textAlignMode, msgwnd_mode_t mode)
{
	if (Dvar_GetInt(cg_paused))
		return;
	float msgwndScale;
	if (CL_SplitscreenEnabled())
		msgwndScale = Dvar_GetFloat(con_gameMsgWindowNSplitscreenScale[windowIndex]);
	else
		msgwndScale = 1.0f;
	const int charHeight = Con_RoundToInt(fontScale * 48.0f);
	assertftext_at(3078, (unsigned)windowIndex < (unsigned)(CON_DEST_GAME_LAST - CON_DEST_GAME_FIRST + 1),
	               "unsigned)(windowIndex) < (unsigned)((CON_DEST_GAME_LAST - CON_DEST_GAME_FIRST + 1)",
	               "windowIndex doesn't index GAMEMSG_WINDOW_COUNT\n\t%i not in [0, %i)", windowIndex, 4);
	Con_DrawMessageWindow(localClientNum, &con.messageBuffer[localClientNum].gamemsgWindows[windowIndex], xPos, yPos,
	                      charHeight, horzAlign, vertAlign, font, color, textStyle, msgwndScale, mode,
	                      textAlignMode);
}

#ifndef T6_STORE  // the Store build has no mini console
// 004F82D0  client/cl_console.cpp:3084
// The mini console: con_miniconlines lines (the window is cleared when that changes) in white at the given alpha.
void Con_DrawMiniConsole(LocalClientNum_t localClientNum, int xPos, int yPos, float alpha)
{
	float msgwndScale;
	if (CL_SplitscreenEnabled())
		msgwndScale = Dvar_GetFloat(con_MiniConSplitscreenScale);
	else
		msgwndScale = 1.0f;
	Font_s *font = UI_GetFontHandle(&scrPlaceFullUnsafe, 0, 1.0f);
	const int miniconlines = Dvar_GetInt(con_miniconlines);
	assertf_at(3105, (miniconlines >= 0 && miniconlines <= 100), "(miniconlines) = %i", miniconlines);
	if (con.messageBuffer[localClientNum].miniconWindow.lineCount != miniconlines)
	{
		con.messageBuffer[localClientNum].miniconWindow.lineCount = miniconlines;
	#ifndef T6_STORE  // the Store build has no mini console
	Con_ClearMessageWindow(&con.messageBuffer[localClientNum].miniconWindow);
#endif
	}
	vec4_t color;
	color.v[0] = 1.0f;
	color.v[1] = 1.0f;
	color.v[2] = 1.0f;
	color.v[3] = alpha;
	Con_DrawMessageWindow(localClientNum, &con.messageBuffer[localClientNum].miniconWindow, xPos, yPos, 12, 1, 1,
	                      font, color, 3, msgwndScale, MWM_BOTTOMUP_ALIGN_TOP, 4);
}
#endif

// 004F8440  client/cl_console.cpp:3118
// The error window, in white at the given alpha.
void Con_DrawErrors(LocalClientNum_t localClientNum, int xPos, int yPos, float alpha)
{
	Font_s *font = UI_GetFontHandle(ScrPlace_GetView(localClientNum), 1, 1.0f);
	vec4_t color;
	color.v[0] = 1.0f;
	color.v[1] = 1.0f;
	color.v[2] = 1.0f;
	color.v[3] = alpha;
	Con_DrawMessageWindow(localClientNum, &con.messageBuffer[localClientNum].errorWindow, xPos, yPos, 12, 1, 1, font,
	                      color, 3, 1.0f, MWM_BOTTOMUP_ALIGN_TOP, 4);
}

// 004F8530  client/cl_console.cpp:3131
bool Con_IsValidGameMessageWindow(int windowIndex)
{
	return (unsigned)windowIndex <= 3;
}

// 004F8540  client/cl_console.cpp:3137
bool Con_IsGameMessageWindowActive(LocalClientNum_t localClientNum, int windowIndex)
{
	assertftext_at(3140, (unsigned)windowIndex < (unsigned)(CON_DEST_GAME_LAST - CON_DEST_GAME_FIRST + 1),
	               "unsigned)(windowIndex) < (unsigned)((CON_DEST_GAME_LAST - CON_DEST_GAME_FIRST + 1)",
	               "windowIndex doesn't index GAMEMSG_WINDOW_COUNT\n\t%i not in [0, %i)", windowIndex, 4);
	return con.messageBuffer[localClientNum].gamemsgWindows[windowIndex].activeLineCount > 0;
}

// 004F8590  client/cl_console.cpp:3150
// The chat line while typing a message: "Say: " or "Say Team: ", then the chat field after it, at its own height.
void Con_DrawSay(LocalClientNum_t localClientNum, int x, int y)
{
	if (!Key_IsCatcherActive(localClientNum, KEYCATCH_MESSAGE))
		return;
	const char *string = va("%s: ", SEH_SafeTranslateString(playerKeys[localClientNum].chat_team ? "EXE_SAYTEAM"
	                                                                                              : "EXE_SAY"));
	const float scale = playerKeys[localClientNum].chatField.charHeight * 0.020833334f;
	Font_s *font = UI_GetFontHandle(&scrPlaceFullUnsafe, 0, scale);
	const float normalizedScale = R_NormalizedTextScale(font, scale);
	CL_DrawText(&scrPlaceFullUnsafe, string, 0x7FFFFFFF, font, (float)x,
	            (float)(y + (int)((float)R_TextHeight(font) * normalizedScale)), 1, 1, normalizedScale,
	            normalizedScale, colorWhite, 3);
	Field_Draw(localClientNum, &playerKeys[localClientNum].chatField,
	           x + (int)((float)R_TextWidth(localClientNum, string, 0, font) * normalizedScale), y, 1, 1, true);
}

// 004F86E0  client/cl_console.cpp:3186
void Con_ToggleConsoleOutput()
{
	con.outputVisible = !con.outputVisible;
}

// 004F86F0  client/cl_console.cpp:3193
// The output's scroll bar along the window's right edge: the bar, and a slider sized to the share of the output on
// screen (at least 10 high) placed at the scroll position.
void Con_DrawOutputScrollBar(float x, float y, float width, float height)
{
	x = x + width - 10.0f;
	vec4_t outputBarColor;
	Dvar_GetVec4(con_outputBarColor, outputBarColor);
	ConDraw_Box(x, y, 10.0f, height, outputBarColor);
	vec4_t outputSliderColor;
	Dvar_GetVec4(con_outputSliderColor, outputSliderColor);
	if (con.consoleWindow.activeLineCount <= con.visibleLineCount)
	{
		ConDraw_Box(x, y, 10.0f, height, outputSliderColor);
		return;
	}
	const float hiddenLineFrac = 1.0f / (float)(con.consoleWindow.activeLineCount - con.visibleLineCount);
	const float pos = (float)(con.displayLineOffset - con.visibleLineCount) * hiddenLineFrac;
	float frac = pos - 1.0f < 0.0f ? pos : 1.0f;
	if (-pos >= 0.0f)
		frac = 0.0f;
	const double sliderSize = ceil((double)((float)con.visibleLineCount * hiddenLineFrac * height));
	const float sliderHeight = 10.0 - sliderSize < 0.0 ? (float)sliderSize : 10.0f;
	ConDraw_Box(x, (y + height - sliderHeight - y) * frac + y, 10.0f, sliderHeight, outputSliderColor);
}

// 004F88B0  client/cl_console.cpp:3221
// The output lines shown, in the console's font and white (color code 7), from the scroll position down; with less
// output than fits, starting lower so the last line stays at the bottom.
void Con_DrawOutputText(float x, float y, float width, float height)
{
	vec4_t color;
	CL_LookupColor('7', color);
	assert_at(3231, con.fontHeight);
	int firstLine = con.displayLineOffset - con.visibleLineCount;
	int lineCount = con.visibleLineCount;
	if (firstLine < 0)
	{
		y -= (float)(con.fontHeight * firstLine);
		lineCount += firstLine;
		firstLine = 0;
	}
	for (int i = 0; i < lineCount; i++)
	{
		const int lineIndex = (con.consoleWindow.firstLineIndex + i + firstLine) % con.consoleWindow.lineCount;
		y += (float)con.fontHeight;
		R_AddCmdDrawConsoleTextInternal(con.consoleWindow.circularTextBuffer, con.consoleWindow.textBufSize,
		                                con.consoleWindow.lines[lineIndex].textBufPos,
		                                con.consoleWindow.lines[lineIndex].textBufSize, cls.consoleFont, x, y, 1.0f,
		                                1.0f, color, 0);
	}
}

// 004F89F0  client/cl_console.cpp:3270
// The output window below the input line: its box, the build number in its bottom-left corner, the scroll bar and
// the text.
void Con_DrawOuputWindow()
{
	float x = con.screenMin.v[0];
	const float width = con.screenMax.v[0] - con.screenMin.v[0];
	float y = con.screenMin.v[1] + 32.0f;
	float height = con.screenMax.v[1] - con.screenMin.v[1] - 32.0f;
	vec4_t outputWindowColor;
	Dvar_GetVec4(con_outputWindowColor, outputWindowColor);
	ConDraw_Box(x, y, width, height, outputWindowColor);
	x += 6.0f;
	y += 6.0f;
	height -= 12.0f;
	SCR_DrawSmallStringExt((int)x, (int)(height - 16.0f + y), va("Build %d %s", Com_GetBuildNumber(), "win-x86"),
	                       con_versionColor);
	Con_DrawOutputScrollBar(x, y, width - 12.0f, height);
	Con_DrawOutputText(x, y, width - 12.0f, height);
}

// 004FA210  client/cl_console.cpp:3306 (localClientNum in EDI: link-time code generation; inlined in the Store's
// CL_DrawScreen, 1401BC660, which keeps only the unfinished line's part)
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
#ifndef T6_STORE  // the Store build draws no console: its output window and input line are gone
	if (!Key_IsCatcherActive(localClientNum, KEYCATCH_CONSOLE))
	{
		con.outputVisible = false;
		Con_DrawInput(localClientNum);
		return;
	}
	if (con.outputVisible)
		Con_DrawOuputWindow();
	Con_DrawInput(localClientNum);
#endif
}

// 004FA290  client/cl_console.cpp:3336 (inlined in the Store's CL_DrawScreen, 1401BC660)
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
#ifndef T6_STORE  // the Store build has no mini console
	Con_ClearMessageWindow(&con.messageBuffer[localClientNum].miniconWindow);
#endif
	Con_ClearMessageWindow(&con.messageBuffer[localClientNum].errorWindow);
	clientUIActives[0].keyCatchers &= ~KEYCATCH_CONSOLE;
}

// 004F8CB0  client/cl_console.cpp:3390
bool Con_IsActive(LocalClientNum_t localClientNum)
{
	return Key_IsCatcherActive(localClientNum, KEYCATCH_CONSOLE);
}

// 004F8CD0  client/cl_console.cpp:3396
// The pulse text's sounds: a click per letter step while it types out, then one delete sound once the decay starts
// (each once, by soundTimeKeeper).
void CL_PlayTextFXPulseSounds(LocalClientNum_t localClientNum, int currentTime, int strLength, int fxBirthTime,
                              int fxLetterTime, int fxDecayStartTime, int *soundTimeKeeper)
{
	const int timeSinceStart = currentTime - fxBirthTime;
	const int lastSoundTime = *soundTimeKeeper - fxBirthTime;
	const int typingTime = strLength * fxLetterTime;
	int decayStartTime = fxDecayStartTime;
	if (decayStartTime < typingTime)
		decayStartTime = typingTime;
	if (timeSinceStart < 0)
		return;
	SndEntHandle ent;
	if (timeSinceStart > decayStartTime)
	{
		if (lastSoundTime >= decayStartTime)
			return;
		ent.handle = ((localClientNum & 3) << 17) | 0x80FFF;
		SND_Play("uin_pulse_text_delete", 0, 1.0f, ent, 0, 0, false);
		*soundTimeKeeper = currentTime;
		return;
	}
	if (timeSinceStart >= typingTime)
		return;
	assert_at(3429, fxLetterTime);
	if (lastSoundTime >= timeSinceStart / fxLetterTime * fxLetterTime)
		return;
	ent.handle = ((localClientNum & 3) << 17) | 0x80FFF;
	SND_Play("uin_pulse_text_type", 0, 1.0f, ent, 0, 0, false);
	*soundTimeKeeper = currentTime;
}
