// qcommon/common.cpp, enhanced: the developer console takes keys again (P0026).
//
// The Store's Com_EventLoop (14039BC20, which inlines CL_CharEvent) with the console's input put back where the
// Store removed it, as the server does it (004FFE20 CL_KeyEvent, 00501520 CL_CharEvent):
// - The console key: the Store's CL_KeyEvent (1401A70B0) only toggles the output window, with Shift, where the
//   server toggles the console (Con_ToggleConsole; with Shift, opening it first if closed, then the output, and here
//   closing it when it is open with its output showing, B0133). Where
//   its CL_KeyEvent reached that point (a first press of ` or ~, down, and not stopped by sv_disableClientConsole
//   outside a local server), the Store's toggle is undone and the server's done.
// - Console_Key: where the server calls it (down, the console's catcher on, not the console key or Escape, no
//   location selection, and the key not taken by the scoreboard), the Store's CL_KeyEvent returns instead.
// - Typed characters for the console's line: the server's (backspace first cancels a completion shown, otherwise
//   deletes; a change lets completions cycle again), where the Store's only cancels a completion on backspace and
//   never deletes.
// - What a client still sends a server that is shutting down (P0196, B0878): dropped here, while no server runs, by the
//   Store's own Com_ServerPacketEvent, whose caller (SV_RunEventLoop) only calls it while one does.
// The console's dvars are registered before the first event (Con_RegisterDvars_Enhanced). Everything else is the
// Store's. Store build only.
#ifdef T6_STORE
#define T6_SOURCE "qcommon/common.cpp"

#include "client/cl_console.h"
#include "client/client.h"
#include "qcommon/qcommon.h"
#include "ui/ui.h"
#include "universal/dvar.h"

#include <stdlib.h>

struct sysEvent_t
{
	int evTime;
	int evType;  // SE_NONE, SE_KEY, SE_CHAR, SE_CONSOLE
	int evValue;
	int evValue2;
	int evPtrLength;
	void *evPtr;
};
static_assert(sizeof(sysEvent_t) == 0x20, "sysEvent_t (x64)");

sysEvent_t Sys_GetEvent();
void Com_ClientPacketEvent();
void Com_ServerPacketEvent();
void CL_KeyEvent(LocalClientNum_t localClientNum, int key, int down, unsigned int time);
void UI_KeyEvent(LocalClientNum_t localClientNum, int key, int down);
void store_LUI_CharEvent(LocalClientNum_t localClientNum, int key);   // 1406ADF10
extern bool store_142121300;                                          // LUI takes characters
extern int store_chatPlacementSplit;                                  // 141EF91E4: nonzero picks no view
extern int store_chatPlacementView;                                   // 141EF91EC
extern ScreenPlacement scrPlaceView[];                                // 140E63390, 0x7C apart
extern int store_140E61798;                                           // the local client's connection state
extern "C" int store_uiRefresh_menuType;                              // 14212560C: the scoreboard shows at 8 to 10
extern Console con __asm__("t6s@client/cl_console.cpp@@con");
extern const dvar_t *sv_running;
extern const dvar_t *sv_disableClientConsole;
extern LocalClientNum_t primaryLocalClient;

bool Field_CharEvent(LocalClientNum_t localClientNum, const ScreenPlacement *scrPlace, field_t *edit, int ch);
void Console_Key(LocalClientNum_t localClientNum, int key);
void CL_ConsoleCharEvent(LocalClientNum_t localClientNum, int key);
bool Con_CancelAutoComplete();
bool Con_IsActive(LocalClientNum_t localClientNum);
void Con_ToggleConsole();
void Con_ToggleConsoleOutput();
void Con_RegisterDvars_Enhanced();
extern field_t g_consoleField;

enum
{
	K_ESCAPE = 27,
	K_SHIFT = 0xA0,
	KEYCATCH_LOCATION_SELECTION_ENHANCED = 4,  // the location selection's catcher (not named in client.h yet)
	KEYCATCH_LUI_ENHANCED = 0x10,              // LUI's
};

// The Store's inlined Dvar_GetBool (a bool dvar's byte, otherwise its string through atoi; no dvar: false)
static bool StoreDvarBool(const dvar_t *dvar)
{
	if (!dvar)
		return false;
	if (dvar->type == DVAR_TYPE_BOOL)
		return dvar->current.enabled;
	return atoi(dvar->current.string) != 0;
}

// What the Store's CL_KeyEvent did with a key it was given while the client's catchers were keyCatchers, now that
// it has returned: the server's console handling where the Store removed it.
static void Con_KeyEvent_Enhanced(int key, int down, int keyCatchers)
{
	const KeyState *keys = playerKeys[0].keys;
	if (key == '`' || key == '~')
	{
		if (!down || keys[key].repeats != 1)
			return;
		if (!(keyCatchers & KEYCATCH_CONSOLE) && !StoreDvarBool(sv_running) && StoreDvarBool(sv_disableClientConsole))
			return;
		if (keys[K_SHIFT].down)
		{
			con.outputVisible = !con.outputVisible;  // the Store's toggle, undone
			const bool open = Con_IsActive(LOCAL_CLIENT_0);
			if (open && con.outputVisible)
			{
				// B0133: an open console showing its output closes, so the same key (~ is Shift+` on most keyboards)
				// opens and closes it; the server only ever toggled the output window with Shift, leaving the console
				// open until ` was pressed without it
				Con_ToggleConsole();
				return;
			}
			if (!open)
				Con_ToggleConsole();
			Con_ToggleConsoleOutput();
		}
		else
		{
			Con_ToggleConsole();
		}
		return;
	}
	if (!down || key == K_ESCAPE || !(keyCatchers & KEYCATCH_CONSOLE) || (keyCatchers & KEYCATCH_LOCATION_SELECTION_ENHANCED))
		return;
	// keys the scoreboard takes while it's shown (the pad's buttons) stay its own
	if ((clientUIActives[0].flags & 0x20) && (unsigned)(store_uiRefresh_menuType - 8) <= 2 && store_140E61798 > 9 &&
	    (key == 1 || key == 3 || key == 4 || key == 0x14 || key == 0x15))
		return;
	Console_Key(LOCAL_CLIENT_0, key);
}

// 14039BC20: the Store's, with the console's input (above)
void Com_EventLoop()
{
	Con_RegisterDvars_Enhanced();
	LocalClientNum_t localClientNum = primaryLocalClient;
	for (;;)
	{
		const sysEvent_t ev = Sys_GetEvent();
		switch (ev.evType)
		{
		case 0:
			// P0196: on the thread that starts servers, so none can start meanwhile and take them for its own
			if (!StoreDvarBool(sv_running))
				Com_ServerPacketEvent();
			Com_ClientPacketEvent();
			return;
		case 1:
		{
			localClientNum = LOCAL_CLIENT_0;
			const int keyCatchers = clientUIActives[0].keyCatchers;
			CL_KeyEvent(LOCAL_CLIENT_0, ev.evValue, ev.evValue2, ev.evTime);
			Con_KeyEvent_Enhanced(ev.evValue, ev.evValue2, keyCatchers);
			break;
		}
		case 2:
		{
			const int key = ev.evValue;
			if (key == '`' || key == '~')
				break;
			int keyCatchers = clientUIActives[0].keyCatchers;
			if (keyCatchers & KEYCATCH_CONSOLE)
			{
				if (key != 8 || !Con_CancelAutoComplete())  // the server's
					CL_ConsoleCharEvent(LOCAL_CLIENT_0, key);
				break;
			}
			if (keyCatchers & KEYCATCH_MESSAGE)
			{
				const int view = store_chatPlacementSplit ? -1 : store_chatPlacementView;
				Field_CharEvent(LOCAL_CLIENT_0, &scrPlaceView[view], &playerKeys[0].chatField, key);
				break;
			}
			if ((keyCatchers & KEYCATCH_LUI_ENHANCED) && store_142121300)
			{
				store_LUI_CharEvent(LOCAL_CLIENT_0, key | 0x400);
				keyCatchers = clientUIActives[0].keyCatchers;
			}
			if (keyCatchers & KEYCATCH_UI)
			{
				UI_KeyEvent(LOCAL_CLIENT_0, key | 0x400, 1);
				break;
			}
			if (store_140E61798 == 0)
				CL_ConsoleCharEvent(LOCAL_CLIENT_0, key);  // the server's (the Store's sets the same flag inline)
			break;
		}
		case 3:
			Cbuf_AddText(localClientNum, (const char *)ev.evPtr);
			free(ev.evPtr);
			Cbuf_AddText(localClientNum, "\n");
			break;
		default:
			Com_Error(ERR_FATAL, "\x15" "Com_EventLoop: bad event type %i", ev.evType);
			break;
		}
	}
}
#endif
