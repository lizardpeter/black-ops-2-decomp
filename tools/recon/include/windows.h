// The part of <windows.h> the reconstruction uses.
//
// Build environment, not game source. Declarations match the Win32 SDK, so calls go through the import
// table as in the original (__imp__Name@N). In the hybrid build those import slots are the original
// binary's, and the differential harness points them at its window model (tests/differential/harness.py).
#pragma once

typedef int BOOL;
#define FALSE 0
#define TRUE 1
typedef unsigned int UINT;
typedef __UINTPTR_TYPE__ WPARAM;  // UINT_PTR
typedef __INTPTR_TYPE__ LPARAM;   // LONG_PTR
// Windows is LLP64: long is 32 bits there. tests/replay builds this header for the x86-64 Linux host, where long is
// 64 bits, so there LONG and DWORD (and ULONG) are int, keeping every Windows structure's layout. The Windows builds
// keep long: it's part of the decorated names the exe's symbols have (K, not I, for an unsigned long).
#if defined(T6_REPLAY) && __SIZEOF_LONG__ == 8
#define T6_WIN_LONG int
#else
#define T6_WIN_LONG long
#endif
typedef T6_WIN_LONG LONG;
typedef unsigned T6_WIN_LONG DWORD;

struct HWND__ { int unused; };
typedef struct HWND__ *HWND;
struct HINSTANCE__ { int unused; };
typedef struct HINSTANCE__ *HINSTANCE;
struct HHOOK__ { int unused; };
typedef struct HHOOK__ *HHOOK;

typedef struct tagPOINT
{
	LONG x;
	LONG y;
} POINT, *LPPOINT;

typedef struct tagRECT
{
	LONG left;
	LONG top;
	LONG right;
	LONG bottom;
} RECT, *LPRECT;

#ifdef T6_REPLAY  // tests/replay builds for the host (x86-64 Linux): one calling convention
#define WINAPI
#else
#define WINAPI __stdcall
#endif
#define WINUSERAPI extern "C" __declspec(dllimport)

#define WM_LBUTTONDOWN 0x0201
#define MK_LBUTTON 0x0001

WINUSERAPI BOOL WINAPI GetWindowRect(HWND hWnd, LPRECT lpRect);
WINUSERAPI BOOL WINAPI AdjustWindowRectEx(LPRECT lpRect, DWORD dwStyle, BOOL bMenu, DWORD dwExStyle);
WINUSERAPI LONG WINAPI SetWindowLongA(HWND hWnd, int nIndex, LONG dwNewLong);
WINUSERAPI BOOL WINAPI SetWindowPos(HWND hWnd, HWND hWndInsertAfter, int X, int Y, int cx, int cy, UINT uFlags);
WINUSERAPI BOOL WINAPI GetCursorPos(LPPOINT lpPoint);
WINUSERAPI BOOL WINAPI SetCursorPos(int X, int Y);
WINUSERAPI HWND WINAPI GetForegroundWindow(void);
WINUSERAPI BOOL WINAPI ScreenToClient(HWND hWnd, LPPOINT lpPoint);
WINUSERAPI BOOL WINAPI ClientToScreen(HWND hWnd, LPPOINT lpPoint);
WINUSERAPI int WINAPI ShowCursor(BOOL bShow);
WINUSERAPI BOOL WINAPI ShowWindow(HWND hWnd, int nCmdShow);
#define SW_MINIMIZE 6
#define PM_NOREMOVE 0x0000
WINUSERAPI BOOL WINAPI PostMessageA(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam);

// Threads, message windows and raw input, as the enhanced build's raw mouse thread uses them
// (enhanced/win32/win_rawinput.cpp). RegisterRawInputDevices and GetRawInputData aren't imported by the Store exe:
// they're real imports of the enhanced DLL (tools/recon/lib/user32.def).
typedef void *HANDLE;
typedef unsigned short USHORT;
typedef unsigned T6_WIN_LONG ULONG;
typedef __INTPTR_TYPE__ LRESULT;  // LONG_PTR
typedef void *HRAWINPUT;
typedef LRESULT(WINAPI *WNDPROC)(HWND, UINT, WPARAM, LPARAM);
typedef DWORD(WINAPI *LPTHREAD_START_ROUTINE)(void *lpThreadParameter);

typedef struct tagWNDCLASSA
{
	UINT style;
	WNDPROC lpfnWndProc;
	int cbClsExtra;
	int cbWndExtra;
	HINSTANCE hInstance;
	HANDLE hIcon;
	HANDLE hCursor;
	HANDLE hbrBackground;
	const char *lpszMenuName;
	const char *lpszClassName;
} WNDCLASSA;

typedef struct tagMSG
{
	HWND hwnd;
	UINT message;
	WPARAM wParam;
	LPARAM lParam;
	DWORD time;
	POINT pt;
	DWORD lPrivate;
} MSG;

typedef struct tagRAWINPUTDEVICE
{
	USHORT usUsagePage;
	USHORT usUsage;
	DWORD dwFlags;
	HWND hwndTarget;
} RAWINPUTDEVICE;

typedef struct tagRAWINPUTHEADER
{
	DWORD dwType;
	DWORD dwSize;
	HANDLE hDevice;
	WPARAM wParam;
} RAWINPUTHEADER;

typedef struct tagRAWMOUSE
{
	USHORT usFlags;
	union
	{
		ULONG ulButtons;
		struct
		{
			USHORT usButtonFlags;
			USHORT usButtonData;
		};
	};
	ULONG ulRawButtons;
	LONG lLastX;
	LONG lLastY;
	ULONG ulExtraInformation;
} RAWMOUSE;

typedef struct tagRAWKEYBOARD
{
	USHORT MakeCode;
	USHORT Flags;
	USHORT Reserved;
	USHORT VKey;
	UINT Message;
	ULONG ExtraInformation;
} RAWKEYBOARD;

typedef struct tagRAWINPUT
{
	RAWINPUTHEADER header;
	union
	{
		RAWMOUSE mouse;
		RAWKEYBOARD keyboard;
		unsigned char other[24];  // RAWHID: not used
	} data;
} RAWINPUT;

#define WM_INPUT 0x00FF
#define RID_INPUT 0x10000003
#define RIM_TYPEMOUSE 0
#define RIM_TYPEKEYBOARD 1
#define RI_KEY_BREAK 0x01
#define HID_USAGE_GENERIC_KEYBOARD ((USHORT)0x06)
#define WM_KEYDOWN 0x0100
#define WM_KEYUP 0x0101
#define WM_SYSKEYDOWN 0x0104
#define WM_SYSKEYUP 0x0105
#define GWLP_WNDPROC (-4)
#define ProcessPowerThrottling 4
#define PROCESS_POWER_THROTTLING_CURRENT_VERSION 1
#define PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION 0x4
typedef struct _PROCESS_POWER_THROTTLING_STATE
{
	ULONG Version;
	ULONG ControlMask;
	ULONG StateMask;
} PROCESS_POWER_THROTTLING_STATE;
#define RIDEV_INPUTSINK 0x00000100
#define MOUSE_MOVE_ABSOLUTE 0x01
#define HID_USAGE_PAGE_GENERIC ((USHORT)0x01)
#define HID_USAGE_GENERIC_MOUSE ((USHORT)0x02)
#define HWND_MESSAGE ((HWND)(__INTPTR_TYPE__)-3)
#define INFINITE 0xFFFFFFFF
#define THREAD_PRIORITY_HIGHEST 2
#define WINBASEAPI extern "C" __declspec(dllimport)
WINBASEAPI BOOL WINAPI VirtualFree(void *address, __SIZE_TYPE__ size, DWORD freeType);
#define MEM_RELEASE 0x00008000

WINUSERAPI USHORT WINAPI RegisterClassA(const WNDCLASSA *lpWndClass);
WINUSERAPI HWND WINAPI CreateWindowExA(DWORD dwExStyle, const char *lpClassName, const char *lpWindowName,
                                       DWORD dwStyle, int X, int Y, int nWidth, int nHeight, HWND hWndParent,
                                       HANDLE hMenu, HINSTANCE hInstance, void *lpParam);
WINUSERAPI BOOL WINAPI DestroyWindow(HWND hWnd);
WINUSERAPI BOOL WINAPI IsWindow(HWND hWnd);
WINUSERAPI LRESULT WINAPI DefWindowProcA(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam);
WINUSERAPI BOOL WINAPI GetMessageA(MSG *lpMsg, HWND hWnd, UINT wMsgFilterMin, UINT wMsgFilterMax);
WINUSERAPI LRESULT WINAPI DispatchMessageA(const MSG *lpMsg);
WINUSERAPI BOOL WINAPI PeekMessageA(MSG *lpMsg, HWND hWnd, UINT wMsgFilterMin, UINT wMsgFilterMax, UINT wRemoveMsg);
WINUSERAPI BOOL WINAPI TranslateMessage(const MSG *lpMsg);

// Critical sections (universal/win_common.cpp): the SDK's layout (0x18 bytes on x86, 0x28 on x64)
typedef struct _RTL_CRITICAL_SECTION
{
	void *DebugInfo;
	LONG LockCount;
	LONG RecursionCount;
	HANDLE OwningThread;
	HANDLE LockSemaphore;
	__UINTPTR_TYPE__ SpinCount;
} CRITICAL_SECTION, *LPCRITICAL_SECTION;
WINBASEAPI void WINAPI EnterCriticalSection(LPCRITICAL_SECTION lpCriticalSection);
WINBASEAPI void WINAPI LeaveCriticalSection(LPCRITICAL_SECTION lpCriticalSection);
WINBASEAPI BOOL WINAPI TryEnterCriticalSection(LPCRITICAL_SECTION lpCriticalSection);
#ifndef T6_REPLAY  // the host compiler's -fms-extensions has these as builtins of its own width
extern "C" long _InterlockedIncrement(long volatile *addend);
extern "C" long _InterlockedDecrement(long volatile *addend);
#define InterlockedIncrement _InterlockedIncrement
#define InterlockedDecrement _InterlockedDecrement
extern "C" long long _InterlockedCompareExchange64(long long volatile *destination, long long exchange,
                                                   long long comparand);
extern "C" long long _InterlockedExchange64(long long volatile *target, long long value);
#define InterlockedCompareExchange64 _InterlockedCompareExchange64
#define InterlockedExchange64 _InterlockedExchange64
#else
#define InterlockedIncrement _InterlockedIncrement
#define InterlockedDecrement _InterlockedDecrement
#define InterlockedCompareExchange64 _InterlockedCompareExchange64
#define InterlockedExchange64 _InterlockedExchange64
#endif
WINUSERAPI BOOL WINAPI RegisterRawInputDevices(const RAWINPUTDEVICE *pRawInputDevices, UINT uiNumDevices,
                                               UINT cbSize);
WINUSERAPI UINT WINAPI GetRawInputData(HRAWINPUT hRawInput, UINT uiCommand, void *pData, UINT *pcbSize,
                                       UINT cbSizeHeader);
WINBASEAPI HINSTANCE WINAPI GetModuleHandleA(const char *lpModuleName);
WINBASEAPI HINSTANCE WINAPI GetModuleHandleW(const wchar_t *lpModuleName);
typedef HINSTANCE HMODULE;
typedef const wchar_t *LPCWSTR;
typedef struct _SECURITY_ATTRIBUTES { DWORD nLength; void *lpSecurityDescriptor; BOOL bInheritHandle; } SECURITY_ATTRIBUTES;
typedef void (WINAPI *FARPROC)();  // only ever cast to the real function's type (src/win32/win_gdk.cpp declares it so)
WINBASEAPI HMODULE WINAPI LoadLibraryA(const char *lpLibFileName);
WINBASEAPI DWORD WINAPI GetModuleFileNameA(HMODULE hModule, char *lpFilename, DWORD nSize);
WINBASEAPI HMODULE WINAPI LoadLibraryExA(const char *lpLibFileName, HANDLE hFile, DWORD dwFlags);
WINBASEAPI FARPROC WINAPI GetProcAddress(HMODULE hModule, const char *lpProcName);
WINBASEAPI DWORD WINAPI GetModuleFileNameW(HINSTANCE hModule, wchar_t *lpFilename, DWORD nSize);
#define GENERIC_WRITE 0x40000000
#define FILE_SHARE_READ 0x1
#define CREATE_ALWAYS 2
#define FILE_ATTRIBUTE_NORMAL 0x80
#define INVALID_HANDLE_VALUE ((HANDLE)(long long)-1)
WINBASEAPI HANDLE WINAPI CreateFileW(const wchar_t *lpFileName, DWORD dwDesiredAccess, DWORD dwShareMode,
                                     void *lpSecurityAttributes, DWORD dwCreationDisposition,
                                     DWORD dwFlagsAndAttributes, HANDLE hTemplateFile);
WINBASEAPI BOOL WINAPI WriteFile(HANDLE hFile, const void *lpBuffer, DWORD nNumberOfBytesToWrite,
                                 DWORD *lpNumberOfBytesWritten, void *lpOverlapped);
WINBASEAPI HANDLE WINAPI CreateThread(void *lpThreadAttributes, __SIZE_TYPE__ dwStackSize,
                                      LPTHREAD_START_ROUTINE lpStartAddress, void *lpParameter,
                                      DWORD dwCreationFlags, DWORD *lpThreadId);
WINBASEAPI HANDLE WINAPI CreateEventA(void *lpEventAttributes, BOOL bManualReset, BOOL bInitialState,
                                      const char *lpName);
WINBASEAPI BOOL WINAPI SetEvent(HANDLE hEvent);
WINBASEAPI BOOL WINAPI ResetEvent(HANDLE hEvent);
WINBASEAPI void WINAPI Sleep(DWORD dwMilliseconds);
#define WAIT_OBJECT_0 0
// an intrinsic (a locked XCHG)
extern "C" void *_InterlockedExchangePointer(void *volatile *target, void *value);
#define InterlockedExchangePointer _InterlockedExchangePointer
WINBASEAPI DWORD WINAPI WaitForSingleObject(HANDLE hHandle, DWORD dwMilliseconds);
WINBASEAPI DWORD WINAPI GetCurrentThreadId(void);
// a real import of the enhanced DLL (tools/recon/lib/kernel32.def): the render thread's wait (P0008)
WINBASEAPI DWORD WINAPI WaitForMultipleObjects(DWORD nCount, const HANDLE *lpHandles, BOOL bWaitAll,
                                               DWORD dwMilliseconds);
WINBASEAPI BOOL WINAPI CloseHandle(HANDLE hObject);
WINBASEAPI BOOL WINAPI SetThreadPriority(HANDLE hThread, int nPriority);
// key timing (enhanced/win32/win_keytime.cpp): SetWindowLongPtrA, GetMessageTime and SetProcessInformation are real
// imports of the enhanced DLL (tools/recon/lib/user32.def, kernel32.def)
WINUSERAPI __INTPTR_TYPE__ WINAPI SetWindowLongPtrA(HWND hWnd, int nIndex, __INTPTR_TYPE__ dwNewLong);
WINUSERAPI LRESULT WINAPI CallWindowProcA(WNDPROC lpPrevWndFunc, HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam);
WINUSERAPI LONG WINAPI GetMessageTime(void);
WINBASEAPI DWORD WINAPI GetTickCount(void);
WINBASEAPI HANDLE WINAPI GetCurrentProcess(void);
WINBASEAPI BOOL WINAPI SetProcessInformation(HANDLE hProcess, int ProcessInformationClass,
                                             void *ProcessInformation, DWORD ProcessInformationSize);
extern "C" __declspec(dllimport) DWORD WINAPI timeGetTime(void);

// <mmeapi.h>: the audio mixer API (winmm.dll), as win32/win_voice.cpp uses it. The SDK packs these structures to
// one byte (pshpack1.h).
typedef UINT MMRESULT;
typedef __UINTPTR_TYPE__ UINT_PTR;
typedef __UINTPTR_TYPE__ DWORD_PTR;
typedef unsigned short WORD;
typedef char CHAR;
typedef T6_WIN_LONG LONG;
typedef UINT MMVERSION;
struct HMIXER__ { int unused; };
typedef struct HMIXER__ *HMIXER, **LPHMIXER;
struct HMIXEROBJ__ { int unused; };
typedef struct HMIXEROBJ__ *HMIXEROBJ;

#define MMSYSERR_NOERROR 0
#define MAXPNAMELEN 32
#define MIXER_SHORT_NAME_CHARS 16
#define MIXER_LONG_NAME_CHARS 64
#define MIXERLINE_COMPONENTTYPE_DST_WAVEIN 7
#define MIXER_GETLINEINFOF_LINEID 0x00000002
#define MIXER_GETLINEINFOF_COMPONENTTYPE 0x00000003
#define MIXER_GETLINECONTROLSF_ONEBYTYPE 0x00000002
#define MIXER_GETCONTROLDETAILSF_VALUE 0x00000000
#define MIXER_SETCONTROLDETAILSF_VALUE 0x00000000
#define MIXERCONTROL_CONTROLTYPE_VOLUME 0x50030001
#define MIXERCONTROL_CONTROLTYPE_MUTE 0x20010002

#pragma pack(push, 1)
typedef struct tagMIXERCAPSA
{
	WORD wMid;
	WORD wPid;
	MMVERSION vDriverVersion;
	CHAR szPname[MAXPNAMELEN];
	DWORD fdwSupport;
	DWORD cDestinations;
} MIXERCAPSA, *LPMIXERCAPSA;

typedef struct tagMIXERLINEA
{
	DWORD cbStruct;
	DWORD dwDestination;
	DWORD dwSource;
	DWORD dwLineID;
	DWORD fdwLine;
	DWORD_PTR dwUser;
	DWORD dwComponentType;
	DWORD cChannels;
	DWORD cConnections;
	DWORD cControls;
	CHAR szShortName[MIXER_SHORT_NAME_CHARS];
	CHAR szName[MIXER_LONG_NAME_CHARS];
	struct
	{
		DWORD dwType;
		DWORD dwDeviceID;
		WORD wMid;
		WORD wPid;
		MMVERSION vDriverVersion;
		CHAR szPname[MAXPNAMELEN];
	} Target;
} MIXERLINEA, *LPMIXERLINEA;

typedef struct tagMIXERCONTROLA
{
	DWORD cbStruct;
	DWORD dwControlID;
	DWORD dwControlType;
	DWORD fdwControl;
	DWORD cMultipleItems;
	CHAR szShortName[MIXER_SHORT_NAME_CHARS];
	CHAR szName[MIXER_LONG_NAME_CHARS];
	union
	{
		struct
		{
			LONG lMinimum;
			LONG lMaximum;
		};
		struct
		{
			DWORD dwMinimum;
			DWORD dwMaximum;
		};
		DWORD dwReserved[6];
	} Bounds;
	union
	{
		DWORD cSteps;
		DWORD cbCustomData;
		DWORD dwReserved[6];
	} Metrics;
} MIXERCONTROLA, *LPMIXERCONTROLA;

typedef struct tagMIXERLINECONTROLSA
{
	DWORD cbStruct;
	DWORD dwLineID;
	union
	{
		DWORD dwControlID;
		DWORD dwControlType;
	};
	DWORD cControls;
	DWORD cbmxctrl;
	LPMIXERCONTROLA pamxctrl;
} MIXERLINECONTROLSA, *LPMIXERLINECONTROLSA;

typedef struct tMIXERCONTROLDETAILS
{
	DWORD cbStruct;
	DWORD dwControlID;
	DWORD cChannels;
	union
	{
		HWND hwndOwner;
		DWORD cMultipleItems;
	};
	DWORD cbDetails;
	void *paDetails;
} MIXERCONTROLDETAILS, *LPMIXERCONTROLDETAILS;

typedef struct tMIXERCONTROLDETAILS_UNSIGNED
{
	DWORD dwValue;
} MIXERCONTROLDETAILS_UNSIGNED;

typedef struct tMIXERCONTROLDETAILS_BOOLEAN
{
	LONG fValue;
} MIXERCONTROLDETAILS_BOOLEAN;
#pragma pack(pop)

#define WINMMAPI extern "C" __declspec(dllimport)

WINMMAPI UINT WINAPI mixerGetNumDevs(void);
WINMMAPI UINT WINAPI waveInGetNumDevs(void);
WINMMAPI MMRESULT WINAPI mixerGetDevCapsA(UINT_PTR uMxId, LPMIXERCAPSA pmxcaps, UINT cbmxcaps);
WINMMAPI MMRESULT WINAPI mixerOpen(LPHMIXER phmx, UINT uMxId, DWORD_PTR dwCallback, DWORD_PTR dwInstance,
                                   DWORD fdwOpen);
WINMMAPI MMRESULT WINAPI mixerClose(HMIXER hmx);
WINMMAPI MMRESULT WINAPI mixerGetLineInfoA(HMIXEROBJ hmxobj, LPMIXERLINEA pmxl, DWORD fdwInfo);
WINMMAPI MMRESULT WINAPI mixerGetLineControlsA(HMIXEROBJ hmxobj, LPMIXERLINECONTROLSA pmxlc, DWORD fdwControls);
WINMMAPI MMRESULT WINAPI mixerGetControlDetailsA(HMIXEROBJ hmxobj, LPMIXERCONTROLDETAILS pmxcd, DWORD fdwDetails);
WINMMAPI MMRESULT WINAPI mixerSetControlDetails(HMIXEROBJ hmxobj, LPMIXERCONTROLDETAILS pmxcd, DWORD fdwDetails);

WINUSERAPI HWND WINAPI GetDesktopWindow(void);

// Monitors (gfx_d3d/r_init.cpp: the native resolution)
struct HMONITOR__ { int unused; };
typedef struct HMONITOR__ *HMONITOR;
typedef struct tagMONITORINFO
{
	DWORD cbSize;
	RECT rcMonitor;
	RECT rcWork;
	DWORD dwFlags;
} MONITORINFO, *LPMONITORINFO;
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
WINUSERAPI int WINAPI GetSystemMetrics(int nIndex);
WINUSERAPI BOOL WINAPI GetMonitorInfoA(HMONITOR hMonitor, LPMONITORINFO lpmi);

typedef struct _GUID
{
	unsigned T6_WIN_LONG Data1;
	unsigned short Data2;
	unsigned short Data3;
	unsigned char Data4[8];
} GUID, IID;

// XInput (XINPUT1_3 on the server, XINPUT1_4 in the Store build; both import it by ordinal: 2 XInputGetState,
// 3 XInputSetState, 4 XInputGetCapabilities, which tools/build_recon.py maps to the names)
typedef struct _XINPUT_VIBRATION
{
	unsigned short wLeftMotorSpeed;
	unsigned short wRightMotorSpeed;
} XINPUT_VIBRATION;
extern "C" __declspec(dllimport) DWORD WINAPI XInputSetState(DWORD dwUserIndex, XINPUT_VIBRATION *pVibration);

// The precise frame wait (enhanced/qcommon/common.cpp): the performance counter and a high-resolution waitable timer
// (CreateWaitableTimerExW and SetWaitableTimer are real imports of the enhanced DLL: tools/recon/lib/kernel32.def)
typedef union _LARGE_INTEGER
{
	long long QuadPart;
} LARGE_INTEGER;
WINBASEAPI BOOL WINAPI QueryPerformanceCounter(LARGE_INTEGER *lpPerformanceCount);
WINBASEAPI BOOL WINAPI QueryPerformanceFrequency(LARGE_INTEGER *lpFrequency);
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#define TIMER_ALL_ACCESS 0x1F0003
WINBASEAPI HANDLE WINAPI CreateWaitableTimerExW(void *lpTimerAttributes, const wchar_t *lpTimerName, DWORD dwFlags,
                                               DWORD dwDesiredAccess);
WINBASEAPI BOOL WINAPI SetWaitableTimer(HANDLE hTimer, const LARGE_INTEGER *lpDueTime, LONG lPeriod,
                                        void *pfnCompletionRoutine, void *lpArgToCompletionRoutine, BOOL fResume);

// The window procedure (win32/win_wndproc_store.cpp)
typedef struct HICON__ *HCURSOR;
typedef struct tagMINMAXINFO
{
	POINT ptReserved;
	POINT ptMaxSize;
	POINT ptMaxPosition;
	POINT ptMinTrackSize;
	POINT ptMaxTrackSize;
} MINMAXINFO;
#define MAKEINTRESOURCEA(i) ((const char *)((unsigned long long)((unsigned short)(i))))
#define IDC_ARROW MAKEINTRESOURCEA(32512)
#define GWL_STYLE (-16)
#define HTCLIENT 1
#define WA_INACTIVE 0
#define SIZE_MINIMIZED 1
#define SC_SCREENSAVE 0xF140
#define VK_RETURN 0x0D
#define ENDSESSION_CLOSEAPP 0x00000001
#define BROADCAST_QUERY_DENY 0x424D5144
#define ES_DISPLAY_REQUIRED ((DWORD)0x00000002)
#define ES_CONTINUOUS ((DWORD)0x80000000)
#define NORMAL_PRIORITY_CLASS 0x00000020
#define IDLE_PRIORITY_CLASS 0x00000040
#define MONITOR_DEFAULTTONEAREST 0x00000002
#define NOTIFY_FOR_THIS_SESSION 0
#define WTS_SESSION_LOCK 0x7
#define WTS_SESSION_UNLOCK 0x8
#define MK_RBUTTON 0x0002
#define MK_MBUTTON 0x0010
#define MK_XBUTTON1 0x0020
#define MK_XBUTTON2 0x0040
#define WM_CREATE 0x0001
#define WM_DESTROY 0x0002
#define WM_MOVE 0x0003
#define WM_SIZE 0x0005
#define WM_ACTIVATE 0x0006
#define WM_SETFOCUS 0x0007
#define WM_KILLFOCUS 0x0008
#define WM_CLOSE 0x0010
#define WM_QUERYENDSESSION 0x0011
#define WM_ENDSESSION 0x0016
#define WM_SETCURSOR 0x0020
#define WM_GETMINMAXINFO 0x0024
#define WM_DISPLAYCHANGE 0x007E
#define WM_CHAR 0x0102
#define WM_SYSCOMMAND 0x0112
#define WM_MOUSEMOVE 0x0200
#define WM_LBUTTONUP 0x0202
#define WM_RBUTTONDOWN 0x0204
#define WM_RBUTTONUP 0x0205
#define WM_MBUTTONDOWN 0x0207
#define WM_MBUTTONUP 0x0208
#define WM_MOUSEWHEEL 0x020A
#define WM_XBUTTONDOWN 0x020B
#define WM_XBUTTONUP 0x020C
#define WM_POWERBROADCAST 0x0218
#define WM_WTSSESSION_CHANGE 0x02B1
WINUSERAPI BOOL WINAPI AdjustWindowRect(LPRECT lpRect, DWORD dwStyle, BOOL bMenu);
WINUSERAPI LONG WINAPI GetWindowLongA(HWND hWnd, int nIndex);
WINUSERAPI BOOL WINAPI GetClientRect(HWND hWnd, LPRECT lpRect);
WINUSERAPI BOOL WINAPI MoveWindow(HWND hWnd, int X, int Y, int nWidth, int nHeight, BOOL bRepaint);
WINUSERAPI HCURSOR WINAPI SetCursor(HCURSOR hCursor);
WINUSERAPI HCURSOR WINAPI LoadCursorA(HINSTANCE hInstance, const char *lpCursorName);
WINUSERAPI UINT WINAPI RegisterWindowMessageA(const char *lpString);
WINUSERAPI HMONITOR WINAPI MonitorFromWindow(HWND hwnd, DWORD dwFlags);
WINBASEAPI BOOL WINAPI SetPriorityClass(HANDLE hProcess, DWORD dwPriorityClass);
WINBASEAPI DWORD WINAPI SetThreadExecutionState(DWORD esFlags);
extern "C" __declspec(dllimport) BOOL WINAPI WTSRegisterSessionNotification(HWND hWnd, DWORD dwFlags);
extern "C" __declspec(dllimport) BOOL WINAPI WTSUnRegisterSessionNotification(HWND hWnd);

// The Vulkan renderer's device creation (enhanced/gfx_vk/r_init.cpp)
#define MEM_COMMIT 0x00001000
#define MEM_RESERVE 0x00002000
#define PAGE_READWRITE 0x04
WINBASEAPI HANDLE WINAPI GetProcessHeap();
WINBASEAPI void *WINAPI HeapAlloc(HANDLE heap, DWORD flags, __SIZE_TYPE__ size);
WINBASEAPI BOOL WINAPI HeapFree(HANDLE heap, DWORD flags, void *memory);
WINBASEAPI void *WINAPI VirtualAlloc(void *address, __SIZE_TYPE__ size, DWORD allocationType, DWORD protect);
typedef struct HDC__ *HDC;
typedef BOOL(WINAPI *MONITORENUMPROC)(HMONITOR, HDC, LPRECT, LPARAM);
WINUSERAPI BOOL WINAPI EnumDisplayMonitors(HDC hdc, const RECT *clip, MONITORENUMPROC callback, LPARAM data);

// The Vulkan renderer's gamma ramp in exclusive fullscreen (enhanced/gfx_vk/vk_win32.cpp)
WINUSERAPI HDC WINAPI GetDC(HWND hwnd);
WINUSERAPI int WINAPI ReleaseDC(HWND hwnd, HDC hdc);
extern "C" __declspec(dllimport) BOOL WINAPI SetDeviceGammaRamp(HDC hdc, void *ramp);
extern "C" __declspec(dllimport) BOOL WINAPI GetDeviceGammaRamp(HDC hdc, void *ramp);

// The Vulkan renderer's display mode in exclusive fullscreen (enhanced/gfx_vk/vk_win32.cpp)
typedef struct tagMONITORINFOEXA { MONITORINFO info; char szDevice[32]; } MONITORINFOEXA;
typedef struct _devicemodeA
{
    unsigned char dmDeviceName[32];
    WORD dmSpecVersion, dmDriverVersion, dmSize, dmDriverExtra;
    DWORD dmFields;
    unsigned char dmUnion1[16];   // the printer fields, or dmPosition / dmDisplayOrientation / dmDisplayFixedOutput
    short dmColor, dmDuplex, dmYResolution, dmTTOption, dmCollate;
    unsigned char dmFormName[32];
    WORD dmLogPixels;
    DWORD dmBitsPerPel, dmPelsWidth, dmPelsHeight, dmDisplayFlags, dmDisplayFrequency;
    DWORD dmICMMethod, dmICMIntent, dmMediaType, dmDitherType, dmReserved1, dmReserved2, dmPanningWidth, dmPanningHeight;
} DEVMODEA;
static_assert(sizeof(DEVMODEA) == 156, "DEVMODEA");
#define ENUM_CURRENT_SETTINGS ((DWORD)-1)
#define DM_PELSWIDTH 0x00080000L
#define DM_PELSHEIGHT 0x00100000L
#define CDS_FULLSCREEN 0x00000004
#define DISP_CHANGE_SUCCESSFUL 0
WINUSERAPI BOOL WINAPI EnumDisplaySettingsA(const char *device, DWORD mode, DEVMODEA *devMode);
WINUSERAPI LONG WINAPI ChangeDisplaySettingsExA(const char *device, DEVMODEA *devMode, HWND hwnd, DWORD flags, void *param);
#define SWP_NOMOVE 0x0002
#define SWP_NOZORDER 0x0004
#define SWP_NOACTIVATE 0x0010

// Memory status (Sys_FindInfo), message boxes, display devices and their modes (the renderer's mode lists)
typedef wchar_t WCHAR;
typedef unsigned __int64 SIZE_T;
typedef struct _LUID { DWORD LowPart; LONG HighPart; } LUID;
typedef struct _MEMORYSTATUS
{
	DWORD dwLength;
	DWORD dwMemoryLoad;
	SIZE_T dwTotalPhys;
	SIZE_T dwAvailPhys;
	SIZE_T dwTotalPageFile;
	SIZE_T dwAvailPageFile;
	SIZE_T dwTotalVirtual;
	SIZE_T dwAvailVirtual;
} MEMORYSTATUS;
static_assert(sizeof(MEMORYSTATUS) == 0x38, "MEMORYSTATUS");
typedef struct _MEMORYSTATUSEX
{
	DWORD dwLength;
	DWORD dwMemoryLoad;
	unsigned __int64 ullTotalPhys;
	unsigned __int64 ullAvailPhys;
	unsigned __int64 ullTotalPageFile;
	unsigned __int64 ullAvailPageFile;
	unsigned __int64 ullTotalVirtual;
	unsigned __int64 ullAvailVirtual;
	unsigned __int64 ullAvailExtendedVirtual;
} MEMORYSTATUSEX;
static_assert(sizeof(MEMORYSTATUSEX) == 0x40, "MEMORYSTATUSEX");
WINBASEAPI void WINAPI GlobalMemoryStatus(MEMORYSTATUS *buffer);
WINBASEAPI BOOL WINAPI DeleteFileA(const char *fileName);
WINUSERAPI HWND WINAPI GetActiveWindow(void);
WINUSERAPI int WINAPI MessageBoxA(HWND hwnd, const char *text, const char *caption, UINT type);
#define MB_YESNO 0x00000004
#define MB_ICONWARNING 0x00000030
#define IDYES 6
typedef struct _DISPLAY_DEVICEA
{
	DWORD cb;
	char DeviceName[32];
	char DeviceString[128];
	DWORD StateFlags;
	char DeviceID[128];
	char DeviceKey[128];
} DISPLAY_DEVICEA;
static_assert(sizeof(DISPLAY_DEVICEA) == 424, "DISPLAY_DEVICEA");
#define DISPLAY_DEVICE_ATTACHED_TO_DESKTOP 0x00000001
#define DISPLAY_DEVICE_PRIMARY_DEVICE 0x00000004
WINUSERAPI BOOL WINAPI EnumDisplayDevicesA(const char *device, DWORD devNum, DISPLAY_DEVICEA *displayDevice, DWORD flags);
WINUSERAPI BOOL WINAPI EnumDisplaySettingsExA(const char *device, DWORD modeNum, DEVMODEA *devMode, DWORD flags);
#ifndef ENUM_CURRENT_SETTINGS
#define ENUM_CURRENT_SETTINGS ((DWORD)-1)
#endif
#define SM_REMOTESESSION 0x1000
#define DM_INTERLACED 0x00000002
#define DM_DISPLAYFREQUENCY 0x00400000L
#define MONITOR_DEFAULTTOPRIMARY 0x00000001

// The display configuration (the Vulkan renderer's native mode: each monitor's preferred mode, enhanced/gfx_vk/vk_win32.cpp)
typedef unsigned int UINT32;
typedef struct DISPLAYCONFIG_RATIONAL { UINT32 Numerator, Denominator; } DISPLAYCONFIG_RATIONAL;
typedef struct DISPLAYCONFIG_PATH_SOURCE_INFO { LUID adapterId; UINT32 id, modeInfoIdx, statusFlags; } DISPLAYCONFIG_PATH_SOURCE_INFO;
typedef struct DISPLAYCONFIG_PATH_TARGET_INFO
{
	LUID adapterId;
	UINT32 id, modeInfoIdx, outputTechnology, rotation, scaling;
	DISPLAYCONFIG_RATIONAL refreshRate;
	UINT32 scanLineOrdering;
	BOOL targetAvailable;
	UINT32 statusFlags;
} DISPLAYCONFIG_PATH_TARGET_INFO;
typedef struct DISPLAYCONFIG_PATH_INFO
{
	DISPLAYCONFIG_PATH_SOURCE_INFO sourceInfo;
	DISPLAYCONFIG_PATH_TARGET_INFO targetInfo;
	UINT32 flags;
} DISPLAYCONFIG_PATH_INFO;
static_assert(sizeof(DISPLAYCONFIG_PATH_INFO) == 72, "DISPLAYCONFIG_PATH_INFO");
typedef struct DISPLAYCONFIG_VIDEO_SIGNAL_INFO
{
	unsigned __int64 pixelRate;
	DISPLAYCONFIG_RATIONAL hSyncFreq, vSyncFreq;
	UINT32 activeWidth, activeHeight, totalWidth, totalHeight;
	UINT32 videoStandard;  // a union with the additional signal info's bit fields
	UINT32 scanLineOrdering;
} DISPLAYCONFIG_VIDEO_SIGNAL_INFO;
static_assert(sizeof(DISPLAYCONFIG_VIDEO_SIGNAL_INFO) == 48, "DISPLAYCONFIG_VIDEO_SIGNAL_INFO");
typedef struct DISPLAYCONFIG_MODE_INFO
{
	UINT32 infoType, id;
	LUID adapterId;
	union { DISPLAYCONFIG_VIDEO_SIGNAL_INFO targetVideoSignalInfo; unsigned char raw[48]; } mode;  // target, source or desktop image
} DISPLAYCONFIG_MODE_INFO;
static_assert(sizeof(DISPLAYCONFIG_MODE_INFO) == 64, "DISPLAYCONFIG_MODE_INFO");
typedef struct DISPLAYCONFIG_DEVICE_INFO_HEADER { UINT32 type, size; LUID adapterId; UINT32 id; } DISPLAYCONFIG_DEVICE_INFO_HEADER;
typedef struct DISPLAYCONFIG_SOURCE_DEVICE_NAME
{
	DISPLAYCONFIG_DEVICE_INFO_HEADER header;
	WCHAR viewGdiDeviceName[32];
} DISPLAYCONFIG_SOURCE_DEVICE_NAME;
static_assert(sizeof(DISPLAYCONFIG_SOURCE_DEVICE_NAME) == 84, "DISPLAYCONFIG_SOURCE_DEVICE_NAME");
typedef struct DISPLAYCONFIG_TARGET_PREFERRED_MODE
{
	DISPLAYCONFIG_DEVICE_INFO_HEADER header;
	UINT32 width, height;
	struct { DISPLAYCONFIG_VIDEO_SIGNAL_INFO targetVideoSignalInfo; } targetMode;
} DISPLAYCONFIG_TARGET_PREFERRED_MODE;
static_assert(sizeof(DISPLAYCONFIG_TARGET_PREFERRED_MODE) == 80, "DISPLAYCONFIG_TARGET_PREFERRED_MODE");
#define QDC_ONLY_ACTIVE_PATHS 0x00000002
#define DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME 1
#define DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_PREFERRED_MODE 3
WINUSERAPI LONG WINAPI GetDisplayConfigBufferSizes(UINT32 flags, UINT32 *numPathArrayElements, UINT32 *numModeInfoArrayElements);
WINUSERAPI LONG WINAPI QueryDisplayConfig(UINT32 flags, UINT32 *numPathArrayElements, DISPLAYCONFIG_PATH_INFO *pathArray,
                                          UINT32 *numModeInfoArrayElements, DISPLAYCONFIG_MODE_INFO *modeInfoArray, void *currentTopologyId);
WINUSERAPI LONG WINAPI DisplayConfigGetDeviceInfo(DISPLAYCONFIG_DEVICE_INFO_HEADER *requestPacket);

// The Vulkan renderer's DPI awareness (enhanced/gfx_vk/r_init.cpp, B0132)
#define DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 ((HANDLE)(long long)-4)
WINUSERAPI BOOL WINAPI SetProcessDpiAwarenessContext(HANDLE value);
WINBASEAPI DWORD WINAPI GetLastError(void);
WINBASEAPI BOOL WINAPI SwitchToThread(void);
