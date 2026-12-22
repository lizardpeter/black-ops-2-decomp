// client/cl_console.cpp, enhanced: the developer console is drawn again (P0026).
//
// The Store build keeps the console's state, its input field and its output, but draws none of it: its
// Con_DrawSolidConsole (inlined in CL_DrawScreen, 1401BC660) only finishes a line still being printed. Here it is
// the server's whole (004FA210): the output window when shown, then the input line with its completions. Store
// build only.
#ifdef T6_STORE
#define T6_SOURCE "client/cl_console.cpp"

#include "client/cl_console.h"
#include "client/client.h"
#include "gfx_d3d/r_font.h"

#include <stdarg.h>
#include <stddef.h>
#include <string.h>
#include "universal/dvar.h"
#include "universal/q_shared.h"
#include "t6_static.h"
#include "universal/win_common.h"

T6_STATIC Console con T6_AT("", "con");

// What the Store build dropped with the console's drawing, here with the server's values (CoDMPServer_PC .rdata):
// the input line's colors, its limits, and vec4_origin.
#define CON_STATIC(name) __asm__("t6s@client/cl_console.cpp@@" #name)
extern const vec4_t con_versionColor CON_STATIC(con_versionColor);
extern const vec4_t con_inputCommandMatchColor CON_STATIC(con_inputCommandMatchColor);
extern const vec4_t con_inputDvarMatchColor CON_STATIC(con_inputDvarMatchColor);
extern const vec4_t con_inputDvarValueColor CON_STATIC(con_inputDvarValueColor);
extern const vec4_t con_inputDvarInactiveValueColor CON_STATIC(con_inputDvarInactiveValueColor);
extern const vec4_t con_inputDvarInfoColor CON_STATIC(con_inputDvarInfoColor);
extern const vec4_t con_inputDvarDescriptionColor CON_STATIC(con_inputDvarDescriptionColor);
const vec4_t con_versionColor = {{1.0f, 1.0f, 0.0f, 1.0f}};                      // 00BBBC8C
const vec4_t con_inputCommandMatchColor = {{0.8f, 0.8f, 1.0f, 1.0f}};            // 00BBBCA0
const vec4_t con_inputDvarMatchColor = {{1.0f, 1.0f, 0.8f, 1.0f}};               // 00BBBCB0
const vec4_t con_inputDvarValueColor = {{1.0f, 1.0f, 1.0f, 1.0f}};               // 00BBBCC0
const vec4_t con_inputDvarInactiveValueColor = {{0.8f, 0.8f, 0.8f, 1.0f}};       // 00BBBCD0
const vec4_t con_inputDvarInfoColor = {{0.8f, 0.8f, 1.0f, 1.0f}};                // 00BBBCE0
const vec4_t con_inputDvarDescriptionColor = {{1.0f, 1.0f, 1.0f, 1.0f}};         // 00BBBCF0
bool con_ignoreMatchPrefixOnly;          // 0, set while a completion argument is drawn
int con_inputMaxMatchesShown = 24;       // 00D97034
extern const vec4_t vec4_origin;
const vec4_t vec4_origin = {{0.0f, 0.0f, 0.0f, 0.0f}};  // 00C58EA4

void Con_UpdateNotifyLine(LocalClientNum_t localClientNum, int channel, bool lineFeed, int flags);
void Con_DrawInput(LocalClientNum_t localClientNum);
void CL_ConsolePrint(LocalClientNum_t localClientNum, int channel, const char *txt, int duration, int pixelWidth,
                     int flags);
void Con_DrawOuputWindow();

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

// The console's six dvars, which the server registers in Dvar_Init (00778890) and the Store doesn't register at
// all: the server's names, defaults and descriptions, registered as its Dvar_RegisterVariant does (an existing dvar,
// from a config file or the command line, is re-registered). The colors are the server's floats as
// _Dvar_RegisterColor (007773E0) stores them: round(clamp(c) * 255 + 0.001). Registered once, before the console
// first reads them (Con_RegisterDvars_Enhanced, from CL_DrawScreen and Com_EventLoop); no flags (the server's
// 0x84000 has no meaning established for the Store's dvar flags).
const dvar_t *con_inputBoxColor;
const dvar_t *con_inputHintBoxColor;
const dvar_t *con_outputBarColor;
const dvar_t *con_outputSliderColor;
const dvar_t *con_outputWindowColor;
const dvar_t *con_matchPrefixOnly;

static const dvar_t *Con_RegisterColor(const char *dvarName, unsigned char r, unsigned char g, unsigned char b,
                                       unsigned char a, const char *description)
{
	DvarValue value = {};
	value.color[0] = r;
	value.color[1] = g;
	value.color[2] = b;
	value.color[3] = a;
	DvarLimits domain = {};
	dvar_t *dvar = Dvar_FindMalleableVar(dvarName);
	if (!dvar)
		return Dvar_RegisterNew(dvarName, DVAR_TYPE_COLOR, 0, value, domain, description);
	Dvar_Reregister(dvar, dvarName, DVAR_TYPE_COLOR, 0, value, domain, description);
	return dvar;
}

void Con_RegisterDvars_Enhanced()
{
	if (con_matchPrefixOnly)
		return;
	con_matchPrefixOnly = _Dvar_RegisterBool("con_matchPrefixOnly", true, 0,
	                                         "Only match the prefix when listing matching Dvars");
	con_inputBoxColor = Con_RegisterColor("con_inputBoxColor", 64, 64, 51, 255,              // 0.25 0.25 0.2 1
	                                      "Color of the console input box");
	con_inputHintBoxColor = Con_RegisterColor("con_inputHintBoxColor", 102, 102, 89, 255,  // 0.4 0.4 0.35 1
	                                          "Color of the console input hint box");
	con_outputBarColor = Con_RegisterColor("con_outputBarColor", 255, 255, 242, 153,       // 1 1 0.95 0.6
	                                       "Color of the console output slider bar");
	con_outputSliderColor = Con_RegisterColor("con_outputSliderColor", 38, 38, 26, 153,    // 0.15 0.15 0.1 0.6
	                                          "Color of the console slider");
	con_outputWindowColor = Con_RegisterColor("con_outputWindowColor", 89, 89, 77, 191,    // 0.35 0.35 0.3 0.75
	                                          "Color of the console output");
}

// Com_Printf: the Store build compiled it out (its prints go nowhere), so the console's own output (the "]command"
// echo of what is entered) had nowhere to go. Here the server's path for the console: the text formatted and
// printed to the console's output (CL_ConsolePrint, as Com_PrintMessage does for a client build).
extern "C" int vsnprintf(char *buffer, size_t count, const char *format, va_list args);

void Com_Printf(int channel, const char *fmt, ...)
{
	char msg[4096];
	va_list args;
	va_start(args, fmt);
	vsnprintf(msg, sizeof(msg), fmt, args);
	va_end(args);
	msg[sizeof(msg) - 1] = 0;
	CL_ConsolePrint(LOCAL_CLIENT_0, channel, msg, 0, 0, 0);
}

// src: CoDMPServer_PC Con_DrawInput (not in the Store). Enhanced: P0117.
T6_STATIC ConDrawInputGlob conDrawInputGlob T6_AT("", "conDrawInputGlob");
const char *Com_GetBuildName();
int Com_GetBuildNumber();
void ConDrawInput_Box(int lines, const vec4_t &color);
void ConDrawInput_CmdMatch(const char *str);
void ConDrawInput_DetailedCmdMatch(LocalClientNum_t localClientNum, const char *str);
void ConDrawInput_DetailedDvarMatch(LocalClientNum_t localClientNum, const char *str);
void ConDrawInput_DvarMatch(const char *str);
void ConDrawInput_IncrMatchCounter(const char *str);
void ConDrawInput_Text(const char *str, const vec4_t &color);
void ConDrawInput_TextAndOver(LocalClientNum_t localClientNum, const char *str, const vec4_t &color);
bool Con_AnySpaceAfterCommand();
void Con_DrawAutoCompleteChoice(LocalClientNum_t localClientNum, bool isDvarCommand, const char *originalCommand);
void Con_DrawInputPrompt(LocalClientNum_t localClientNum);
bool Con_IsDvarCommand(const char *cmd);
const char *Con_TokenizeInput();
void Field_Draw(LocalClientNum_t localClientNum, field_t *edit, int x, int y, int horzAlign, int vertAlign,
                bool drawCursor);
void Cmd_ForEach(LocalClientNum_t localClientNum, void (*callback)(LocalClientNum_t, const char *));
void Dvar_ForEachName(LocalClientNum_t localClientNum, void (*callback)(LocalClientNum_t, const char *));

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
			if (!isDvarCommand)  // P0117 (B0080): as the other two counts
				Cmd_ForEach(ConDrawInput_IncrMatchCounter);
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
#endif
