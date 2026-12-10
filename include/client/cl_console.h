// client/cl_console.cpp's structures: the console's output (a message window over its own line and text buffers),
// the HUD message windows, and the input line's completion state. Layouts from the server's PDB.
#pragma once

#include "client/client.h"

// How a HUD message window grows and which end its newest line is at (Con_DrawMessageWindow)
enum msgwnd_mode_t
{
	MWM_BOTTOMUP_ALIGN_TOP = 0,
	MWM_BOTTOMUP_ALIGN_BOTTOM = 1,
	MWM_TOPDOWN_ALIGN_TOP = 2,
	MWM_TOPDOWN_ALIGN_BOTTOM = 3,
};

struct Message
{
	int startTime;
	int endTime;
};

struct MessageLine
{
	int messageIndex;
	int textBufPos;   // where the line's text starts in the window's circular buffer
	int textBufSize;
	int typingStartTime;
	int lastTypingSoundTime;
	int flags;
};

// Lines of text over a circular buffer; the active lines are the last activeLineCount from firstLineIndex.
struct MessageWindow
{
	MessageLine *lines;
	Message *messages;
	char *circularTextBuffer;
	int textBufSize;
	int lineCount;
	int padding;
	int scrollTime;
	int fadeIn;
	int fadeOut;
	int textBufPos;
	int firstLineIndex;
	int activeLineCount;
	int messageIndex;
};

// A local client's HUD windows: the game messages (4), the mini console and the errors.
struct MessageBuffer
{
	char gamemsgText[4][2048];
	MessageWindow gamemsgWindows[4];
	MessageLine gamemsgLines[4][12];
	Message gamemsgMessages[4][12];
	char miniconText[4096];
	MessageWindow miniconWindow;
	MessageLine miniconLines[100];
	Message miniconMessages[100];
	char errorText[1024];
	MessageWindow errorWindow;
	MessageLine errorLines[5];
	Message errorMessages[5];
};

struct Console
{
	int initialized;
	MessageWindow consoleWindow;
	MessageLine consoleLines[1024];
	Message consoleMessages[1024];
	char consoleText[32768];
	char textTempLine[512];
	unsigned int lineOffset;
	int displayLineOffset;  // the output's last shown line (scrolled back from activeLineCount)
	int prevChannel;
	bool outputVisible;
	int fontHeight;
	int visibleLineCount;
	int visiblePixelWidth;
	vec2_t screenMin;
	vec2_t screenMax;
	MessageBuffer messageBuffer[MAX_LOCAL_CLIENTS];
	vec4_t color;
};

// The input line's completion: the choice shown and how the matches were counted when it was last drawn.
struct ConDrawInputGlob
{
	char autoCompleteChoice[64];
	int matchIndex;  // the choice cycled to, or -1
	int matchCount;
	const char *inputText;
	int inputTextLen;
	bool hasExactMatch;
	bool mayAutoComplete;
	float x;
	float y;
	float leftX;
	float fontHeight;
};

#ifndef T6_STORE
static_assert(sizeof(MessageWindow) == 0x34 && sizeof(MessageBuffer) == 0x4858, "MessageBuffer");
static_assert(sizeof(Console) == 0x14ACC, "Console");
static_assert(sizeof(ConDrawInputGlob) == 0x64, "ConDrawInputGlob");
#endif
