// win32/win_main.cpp, win_syscon.cpp, win_configure.cpp, win_net.cpp, win_wndproc.cpp and win_localize.cpp, and
// qcommon/threads.cpp (CoDMPServer_PC: ...), the Store build's functions: events, the error window and small questions.
#ifdef T6_STORE
#define T6_SOURCE "win32/win_syscon.cpp"

#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "client/client.h"
#include "qcommon/qcommon.h"
#include "t6_static.h"
#include "universal/q_parse_store.h"
#include "universal/q_shared.h"
#include "universal/win_common.h"
#include "win32/win_shared.h"

extern "C"
{
__declspec(dllimport) int __stdcall ShowWindow(HWND hWnd, int nCmdShow);
__declspec(dllimport) long long __stdcall SendMessageA(HWND hWnd, unsigned int Msg, unsigned long long wParam, long long lParam);
__declspec(dllimport) int __stdcall DestroyWindow(HWND hWnd);
__declspec(dllimport) unsigned int __stdcall MapVirtualKeyA(unsigned int uCode, unsigned int uMapType);
__declspec(dllimport) unsigned long __stdcall GetCurrentDirectoryA(unsigned long nBufferLength, char *lpBuffer);
}
enum { VK_NUMPAD0 = 0x60, VK_NUMPAD9 = 0x69, VK_DECIMAL = 0x6E };

// The window for the errors and the console (the server PDB's WinConData, at x64 offsets)
struct WinConData
{
	HWND hWnd;
	HWND hwndBuffer;
	HWND codLogo;
	void *hfBufferFont;
	HWND hwndInputLine;
	char errorString[512];
};
T6_STATIC WinConData s_wcd T6_AT("", "s_wcd");
void Sys_CreateConsole(HINSTANCE hInstance);
const char *Win_LocalizeRef(const char *ref);

// 0079DD00  win32/win_syscon.cpp:359 (14049E130)
void Sys_ShowConsole()
{
	if (!s_wcd.hWnd)
		Sys_CreateConsole(GetModuleHandleA(nullptr));
	ShowWindow(s_wcd.hWnd, 1);
	SendMessageA(s_wcd.hwndBuffer, 0xB6, 0, 0xFFFF);  // EM_LINESCROLL
	ShowCursor(1);
}

// 0079DF00  win32/win_syscon.cpp:461 (14049E300)
void Sys_SetErrorText(const char *buf)
{
	I_strncpyz(s_wcd.errorString, buf, sizeof(s_wcd.errorString));
	DestroyWindow(s_wcd.hwndInputLine);
	s_wcd.hwndInputLine = nullptr;
	ShowCursor(1);
	const char *caption = Win_LocalizeRef("WIN_ERROR");
	MessageBoxA(GetActiveWindow(), buf, caption, 0x10);
}

// win32/win_main.cpp: the events waiting for Com_EventLoop, a ring
struct sysEvent_t
{
	int evTime;
	int evType;  // sysEventType_t
	int evValue;
	int evValue2;
	int evPtrLength;
	void *evPtr;
};
static_assert(sizeof(sysEvent_t) == 0x20, "sysEvent_t");
extern sysEvent_t eventQue[256];
extern int eventHead;
extern int eventTail;

// win32/win_main.cpp (14049B890): when the ring is full the oldest event goes
void Sys_QueueEvent(unsigned int time, int type, int value, int value2, int ptrLength, void *ptr)
{
	Sys_EnterCriticalSection(CRITSECT_SYS_EVENT_QUEUE);
	sysEvent_t *ev = &eventQue[eventHead & 0xFF];
	if (eventHead - eventTail >= 256)
	{
		if (ev->evPtr)
			free(ev->evPtr);
		++eventTail;
	}
	++eventHead;
	if (!time)
		time = Sys_Milliseconds();
	ev->evTime = time;
	ev->evType = type;
	ev->evValue = value;
	ev->evValue2 = value2;
	ev->evPtrLength = ptrLength;
	ev->evPtr = ptr;
	Sys_LeaveCriticalSection(CRITSECT_SYS_EVENT_QUEUE);
}

// win32/win_configure.cpp (140497FF0): a processor's text without the spaces before it
void Sys_CopyCpuidString(char *dest, const char *src, unsigned int size)
{
	unsigned int from = 0;
	while (from < size && src[from] == ' ')
		++from;
	int to = 0;
	for (; from < size && src[from]; ++from)
		dest[to++] = src[from];
	dest[to] = '\0';
}

extern char store_quitCommandLine[1024];  // name made up: what starts after the game quits

// win32/win_main.cpp (14049B460)
void Sys_QuitAndStartProcess(const char *exeName, const char *parameters)
{
	char directory[260];
	GetCurrentDirectoryA(sizeof(directory), directory);
	if (parameters)
		Com_sprintf(store_quitCommandLine, sizeof(store_quitCommandLine), "\"%s\\%s\" %s", directory, exeName, parameters);
	else
		Com_sprintf(store_quitCommandLine, sizeof(store_quitCommandLine), "\"%s\\%s\"", directory, exeName);
	Cbuf_AddText(Com_LocalClients_GetPrimary(), "quit\n");
}

extern int numIP;
extern unsigned char localIP[16][4];

// win32/win_net.cpp (14049D2C0): 10.x, 127.x, 169.254.x, 172.16.x to 172.31.x and 192.168.x, or the same first three
// numbers as one of this machine's
bool Sys_IsLANAddress(netadr_t adr)
{
	if (Com_IsDedicatedServer())
		return false;
	if (adr.type == NA_BOT || adr.type == NA_LOOPBACK)
		return true;
	if (adr.type == NA_IP)
	{
		if (adr.ip[0] == 10 || adr.ip[0] == 127)
			return true;
		if (adr.ip[0] == 169 && adr.ip[1] == 254)
			return true;
		if (adr.ip[0] == 172 && (adr.ip[1] & 0xF0) == 16)
			return true;
		if (adr.ip[0] == 192 && adr.ip[1] == 168)
			return true;
	}
	for (int i = 0; i < numIP; ++i)
	{
		if (adr.ip[0] == localIP[i][0] && adr.ip[1] == localIP[i][1] && adr.ip[2] == localIP[i][2])
			return true;
	}
	return false;
}

struct LocalizedKey  // name made up
{
	unsigned char character;
	unsigned char key;
};
extern const unsigned char s_vkMap[0x92][2];          // name made up: a virtual key's, and the extended one's
extern const LocalizedKey store_localizedKeys[];      // name made up: the letters with accents, up to a null

// win32/win_wndproc.cpp (14049F870): the game's key for a virtual one
int MapKey(long lParam, unsigned long long wParam)
{
	if ((unsigned char)(lParam >> 16) == 0x29)  // the key below escape, whatever is on it
		return '~';
	if (wParam - 1 < 0x91)
	{
		int key = s_vkMap[wParam][lParam >> 24 & 1];
		if ((clientUIActives[0].keyCatchers & (KEYCATCH_CONSOLE | KEYCATCH_UI | 0x10)) && !(lParam & 0x1000000) &&
			((wParam >= VK_NUMPAD0 && wParam <= VK_NUMPAD9) || wParam == VK_DECIMAL))
			key = 0;  // the number pad types
		if (key)
			return key;
	}
	const int key = MapVirtualKeyA((unsigned int)wParam, 2) & 0xFF;
	if (key < 0x80)
		return key;
	for (const LocalizedKey *localized = store_localizedKeys; localized->character; ++localized)
	{
		if (localized->character == key)
			return localized->key;
	}
	return key;
}

struct LocalizationData  // name made up
{
	const char *language;
	const char *strings;
};
extern LocalizationData localization;

// 0078C590  universal/q_parse.cpp:213 (inlined)
static inline void Com_EndParseSession()
{
	ParseThreadInfo *parse = Com_GetParseThreadInfo();
	if (!parse->parseInfoNum)
		Com_Error(ERR_FATAL, "\x15" "Com_EndParseSession: session underflow");
	--parse->parseInfoNum;
}

// Com_Parse, as the compiler inlined it: the token that was put back is read again
static inline const char *Com_ParseInline(const char **data_p)  // name made up
{
	ParseThreadInfo *parse = Com_GetParseThreadInfo();
	parseInfo_t *pi = &parse->parseInfo[parse->parseInfoNum];
	if (pi->ungetToken)
	{
		*data_p = pi->backup_text;
		pi->lines = pi->backup_lines;
		pi->ungetToken = false;
	}
	return Com_ParseExt(data_p, 1);
}

// 007981D0  win32/win_localize.cpp:133 (14049A490): a text of the errors' in the player's language, by its name, which
// it is itself when there is none
const char *Win_LocalizeRef(const char *ref)
{
	if (!localization.strings)
		return va("%s", ref);
	Com_BeginParseSession("localization");
	const char *strings = localization.strings;
	const char *result = ref;
	for (;;)
	{
		const char *token = Com_ParseInline(&strings);
		if (!*token)
			break;
		const bool found = !strcmp(token, ref);
		token = Com_ParseInline(&strings);
		if (!*token)
			break;
		if (found)
		{
			result = token;
			break;
		}
	}
	Com_EndParseSession();
	return va("%s", result);
}

bool Sys_IsMainThread();
void Sys_Error(const char *error, ...);
extern char store_quitMessage[4096];  // name made up: Sys_Error's text from another thread
extern bool g_quitRequested;

// win32/win_main.cpp (14049B610): the end, or when this isn't the main thread, a request for it
void Sys_RequestQuit()  // name made up
{
	if (Sys_IsMainThread())
		Sys_Error(store_quitMessage[0] ? store_quitMessage : "Error quit was requested in the main thread\n");
	else
		g_quitRequested = true;
}

// 00799F00  win32/win_main.cpp:388 (14049B680)
void Sys_CheckQuitRequest()
{
	if (g_quitRequested && Sys_IsMainThread())
		Sys_Error(store_quitMessage[0] ? store_quitMessage : "Error quit was not requested in the main thread\n");
}

extern HANDLE databaseCompletedEvent __asm__("t6s@qcommon/threads.cpp@@databaseCompletedEvent");
extern void (**store_cinematicFunctions)();        // name made up: the video player's

// 006E0780  qcommon/threads.cpp:2051 (1403C2D80): waits for the database thread, and once a second lets a video off the
// disk and looks whether the game must end
void Sys_SyncDatabase()
{
	if (WaitForSingleObject(databaseCompletedEvent, 0) == 0)
		return;
	while (WaitForSingleObject(databaseCompletedEvent, 1000) != 0)
	{
		if (store_cinematicFunctions)
			store_cinematicFunctions[2]();  // R_Cinematic_ForceRelinquishIO
		Sys_CheckQuitRequest();
	}
}
#endif
