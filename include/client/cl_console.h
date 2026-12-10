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

// A local client's HUD windows: the game messages (4), the mini console and the errors. The Store build has no mini
// console (its Con_InitMessageBuffer 1401A0C00 sets the error window up straight after the game windows' messages).
struct MessageBuffer
{
	char gamemsgText[4][2048];
	MessageWindow gamemsgWindows[4];
	MessageLine gamemsgLines[4][12];
	Message gamemsgMessages[4][12];
#ifndef T6_STORE
	char miniconText[4096];
	MessageWindow miniconWindow;
	MessageLine miniconLines[100];
	Message miniconMessages[100];
#endif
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

#ifdef T6_STORE
// t6mp_msstore: con at 143C133F0 (Con_OneTimeInit 14019FA40 sets the console window's lines, messages and text at
// +0x48, +0x6048, +0x8048, and the colour at +0x12E58; Con_InitMessageBuffer 1401A0C00 the game windows at +0x12278
// and the error window at +0x12D78)
static_assert(sizeof(MessageWindow) == 0x40, "MessageWindow (Store)");
static_assert(__builtin_offsetof(Console, consoleLines) == 0x48, "Console.consoleLines (Store)");
static_assert(__builtin_offsetof(Console, consoleText) == 0x8048, "Console.consoleText (Store)");
static_assert(__builtin_offsetof(Console, messageBuffer) == 0x10278, "Console.messageBuffer (Store)");
static_assert(__builtin_offsetof(MessageBuffer, gamemsgWindows) == 0x2000, "MessageBuffer.gamemsgWindows (Store)");
static_assert(__builtin_offsetof(MessageBuffer, errorText) == 0x2700, "MessageBuffer.errorText (Store)");
static_assert(__builtin_offsetof(MessageBuffer, errorWindow) == 0x2B00, "MessageBuffer.errorWindow (Store)");
static_assert(__builtin_offsetof(Console, color) == 0x12E58, "Console.color (Store)");
#else
static_assert(sizeof(MessageWindow) == 0x34 && sizeof(MessageBuffer) == 0x4858, "MessageBuffer");
static_assert(sizeof(Console) == 0x14ACC, "Console");
static_assert(sizeof(ConDrawInputGlob) == 0x64, "ConDrawInputGlob");
#endif
