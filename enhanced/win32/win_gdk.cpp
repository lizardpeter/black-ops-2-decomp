#ifdef T6_STORE
#include "enhanced/custom_games.h"
#include "enhanced/live_offline_name.h"
#include "enhanced/local_demonware.h"
#include "win32/win_gdk.h"
#include "qcommon/qcommon.h"
#ifdef T6_STORE_ZM
#include "universal/dvar.h"
#endif
#include <windows.h>
#include <string.h>

WINBASEAPI BOOL WINAPI GetModuleHandleExA(DWORD, const char *, HINSTANCE *);
WINBASEAPI DWORD WINAPI GetLastError();
WINBASEAPI DWORD WINAPI GetFileAttributesW(const wchar_t *);
WINBASEAPI BOOL WINAPI CreateDirectoryW(const wchar_t *, void *);
WINBASEAPI int WINAPI WideCharToMultiByte(UINT, DWORD, const wchar_t *, int, char *, int, const char *, BOOL *);

extern "C" HINSTANCE t6_gdk_module;
extern "C" unsigned long long s_gdkUserXuid;
extern "C" unsigned store_primaryDemonwareState;

long GdkUserCheckPrivilege(void *user, unsigned options, unsigned privilege, bool *hasPrivilege, unsigned *reason)
{
	IdentityAudit_Trace("XUserCheckPrivilege entered\n");
	// The offline player (no Xbox user) has the privileges the game asks for: multiplayer once the local lobby is
	// connected, and user-generated content (emblems, custom games, theater) and communications always. A real
	// user, or a check with options, is the GDK's.
	constexpr unsigned userGeneratedContent = 0xf7, communications = 0xfc, multiplayer = 0xfe;
	constexpr unsigned lobbyConnected = 6;
	const bool local = !user && !options;
	if (local && (privilege == userGeneratedContent || privilege == communications))
	{
		if (hasPrivilege)
			*hasPrivilege = true;
		if (reason)
			*reason = 0;
		IdentityAudit_Trace("XUserCheckPrivilege granted to the offline player\n");
		return 0;
	}
	if (!local || privilege != multiplayer || store_primaryDemonwareState != lobbyConnected)
		return GdkUserCheckPrivilegeImpl(user, options, privilege, hasPrivilege, reason);

#ifdef T6_STORE_ZM
	// The Zombies menu reads this publisher setting when building its map selection.
	static const dvar_t *showNewestLeaderboards;
	if (!showNewestLeaderboards)
		showNewestLeaderboards = _Dvar_RegisterBool("ui_showNewestLeaderboards", false, 0,
		                                          "Show the newest Zombies leaderboards");
#endif
	if (hasPrivilege)
		*hasPrivilege = true;
	if (reason)
		*reason = 0;
	IdentityAudit_Trace("XUserCheckPrivilege granted by local lobby\n");
	return 0;
}

#ifdef T6_STORE_ZM
void PMem_Enlarge();  // enhanced/universal/physicalmemory.cpp
#endif

extern "C" long InitializeApiImpl(unsigned long long, unsigned long long);
extern "C" long InitializeApiImplEx(unsigned long long, unsigned long long, unsigned long long);
extern "C" void UninitializeApiImpl();
extern "C" long QueryApiImpl(const void *, const void *, void **);
extern "C" void XErrorReport(unsigned, const char *);

// The game's table of the runtime's functions (src/win32/win_gdk.cpp), which GdkInitializeRuntime fills by export name
// where it is empty.
struct RuntimeFunctions
{
	unsigned char head[0x18];
	void *query, *initialize, *initializeEx, *report, *uninitialize;
};
static_assert(__builtin_offsetof(RuntimeFunctions, uninitialize) == 0x38);
extern "C" RuntimeFunctions t6_gdk_dispatch;

extern "C" long GdkLoadRuntime()
{
	if (t6_gdk_module)
		return 0;
	constexpr DWORD fromAddress = 4; // GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS
	if (!GetModuleHandleExA(fromAddress, reinterpret_cast<const char *>(&GdkLoadRuntime), &t6_gdk_module))
		return static_cast<long>(0x89240101u);
	// P0191: this renderer's own copies. The names can't pick between the renderers in one DLL.
	t6_gdk_dispatch.query = reinterpret_cast<void *>(&QueryApiImpl);
	t6_gdk_dispatch.initialize = reinterpret_cast<void *>(&InitializeApiImpl);
	t6_gdk_dispatch.initializeEx = reinterpret_cast<void *>(&InitializeApiImplEx);
	t6_gdk_dispatch.report = reinterpret_cast<void *>(&XErrorReport);
	t6_gdk_dispatch.uninitialize = reinterpret_cast<void *>(&UninitializeApiImpl);
#ifdef T6_STORE_ZM
	PMem_Enlarge();  // P0154: WinMain has just set the memory aside, and nothing has used it yet
#endif
	CustomGames_ReadStartupOptions();
	IdentityAudit_Trace("XGameRuntime resolved to enhanced DLL\n");
	return 0;
}

extern "C" char t6_store_save_path[260];
// src: Store MP 140789A60, ZM 1407875A0 GdkUserGetGamertag (XUserGetGamertag's dispatch). Enhanced (P0035, B0136): the
// offline player (no Xbox user) has a gamertag, its name setting (P0025), so everything that asks the GDK for one
// gets it: Com_Init's copy into controller 0's live user record, and the party's, which the lobby lists. The GDK
// fails for a null user and the original left the caller's buffer empty: the lobby showed no name. A real user's is
// the GDK's.
long GdkUserGetGamertag(void *user, unsigned component, unsigned long long size, char *gamertag,
                        unsigned long long *used)
{
	if (user)
		return GdkUserGetGamertagImpl(user, component, size, gamertag, used);
	if (!gamertag || !size)
		return static_cast<long>(0x80070057u);  // E_INVALIDARG, as the GDK answers a buffer it can't write
	const char *name = OfflinePlayerName();
	unsigned long long n = 0;
	while (name[n] && n + 1 < size)
	{
		gamertag[n] = name[n];
		++n;
	}
	gamertag[n] = 0;
	if (used)
		*used = n + 1;
	return 0;
}

extern "C" unsigned char t6_store_save_ready;

extern "C" long InitializeApiImpl(unsigned long long, unsigned long long)
{
	IdentityAudit_Trace("XGameRuntime initialization handled locally\n");
	if (t6_store_save_ready)
		return 0;

	// The original GDK startup normally schedules an asynchronous save-path callback.
	// Initialize its result directly for a local run, before the filesystem consumes it.
	const long result = GdkSavePath(nullptr, sizeof(t6_store_save_path), t6_store_save_path);
	if (result >= 0)
	{
		t6_store_save_ready = 1;
		// P0135 (B0172): the player's XUID is its account's user ID, from the local Demonware service (which keeps
		// the account in the save folder, hence after the save path). The Store stores the XUID only in its Xbox
		// sign-in completion (MP 14034EB80, ZM 14034F330), from GdkUserGetId once XUserAddResult succeeds; with no
		// Xbox user that never happens and it stayed 0, so the client never listed the player's fileshare files
		// (LiveFileshare_UpdateSlots skips XUID 0) and Custom Games' Save, the File Manager and Theater found nothing.
		s_gdkUserXuid = LocalDemonware_AccountUserId();
	}
	return result;
}

extern "C" long InitializeApiImplEx(unsigned long long version, unsigned long long sdk, unsigned long long)
{
	return InitializeApiImpl(version, sdk);
}

extern "C" void UninitializeApiImpl() {}
extern "C" void XErrorReport(unsigned int, const char *) {}
extern "C" long QueryApiImpl(const void *classId, const void *, void **result)
{
	if (!result)
		return static_cast<long>(0x80004003u); // E_POINTER
	if (IdentityAudit_IsEnabled())
	{
		// The Store client's XUser wrappers query this GDK class before calling a method.
		constexpr unsigned char userClass[] =
			{0x77, 0xd1, 0xac, 0x01, 0xf9, 0x91, 0x63, 0x47, 0xa3, 0x8e, 0xcc, 0xbb, 0x55, 0xce, 0x32, 0xe0};
		IdentityAudit_Trace(classId && !memcmp(classId, userClass, sizeof(userClass))
			? "GDK XUser interface query rejected locally (E_NOINTERFACE)\n"
			: "GDK interface query rejected locally (E_NOINTERFACE)\n");
	}
	*result = nullptr;
	return static_cast<long>(0x80004002u); // E_NOINTERFACE
}

// GDK save path wrapper used by the startup callback at 14034ECC0.
extern "C" long GdkSavePath(void *, __SIZE_TYPE__ capacity, char *path)
{
	constexpr long failure = static_cast<long>(0x80004005u); // E_FAIL
	if (!path || !capacity || capacity > 0x7FFFFFFFu)
		return static_cast<long>(0x80070057u); // E_INVALIDARG
	path[0] = '\0';
	// Everything the game writes stays in its own folder: <game folder>\save (the game's user data, and the local
	// Demonware's profile files under it)
	wchar_t local[260];
	constexpr wchar_t folder[] = L"save";
	DWORD length = GetModuleFileNameW(nullptr, local, sizeof(local) / sizeof(*local));
	if (!length || length >= sizeof(local) / sizeof(*local))
		return failure;
	while (length && local[length - 1] != '\\')
		--length;
	if (!length || length + sizeof(folder) / sizeof(*folder) > sizeof(local) / sizeof(*local))
		return failure;
	for (unsigned i = 0; i < sizeof(folder) / sizeof(*folder); ++i)
		local[length + i] = folder[i];
	if (!CreateDirectoryW(local, nullptr))
	{
		if (GetLastError() != 183) // ERROR_ALREADY_EXISTS
			return failure;
		const DWORD attributes = GetFileAttributesW(local);
		if (attributes == 0xFFFFFFFFu || !(attributes & 0x10)) // FILE_ATTRIBUTE_DIRECTORY
			return failure;
	}
	if (!WideCharToMultiByte(65001, 0, local, -1, path, static_cast<int>(capacity), nullptr, nullptr))
	{
		path[0] = '\0';
		return failure;
	}
	return 0;
}

extern "C" int Sys_ReportUnhandledException(void *)
{
	Com_Error(ERR_FATAL, "Unhandled exception caught\n");
	return 1;
}
#endif
