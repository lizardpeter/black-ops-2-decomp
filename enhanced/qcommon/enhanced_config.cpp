// enhanced/qcommon/enhanced_config.cpp: archived settings kept in t6_enhanced.cfg (Zombies: t6_enhanced_zm.cfg) (P0023;
// B0051).
//
// The Store build keeps settings in two places only: the graphics options in the hardware profile
// (hardwareprofiles\hardware_mp.chp, Zombies' hardware_zm.chp, the members of ddl/profile_hardware.ddl, each named after its dvar) and the gamer
// profile's own fields. Anything else marked DVAR_ARCHIVE is written nowhere (only the writeconfig command writes
// seta lines), so a setting such as m_sens, com_menuMaxFps or cg_fovScale is lost when the game closes. Here:
// - at startup, with the other startup configs (Com_ExecStartupConfigs, enhanced/qcommon/common.cpp), the file is run
//   as config text, once, before the hardware profile is applied;
// - after that, when an archived dvar has changed (the engine's own g_dvar_modifiedFlags & DVAR_ARCHIVE, which every
//   set ORs the dvar's flags into and the client's Com_Init clears once initialised), the frame writes the file again
//   if its text changed: a seta line for each archived dvar whose value isn't its default, sorted by name. The hardware
//   profile's members are left to it, and a value equal to its default isn't written, so a later change of default
//   (the enhanced build's, for example) isn't pinned by an old copy of it.
// The file sits next to the enhanced DLL (enhanced/include/enhanced/enhanced_files.h) and is written whole through a
// temporary file.
#if defined(T6_STORE)
#define T6_SOURCE "qcommon/common.cpp"

#include "enhanced/enhanced_config.h"
#include "enhanced/enhanced_files.h"

#include "qcommon/qcommon.h"
#include "universal/dvar.h"
#include "universal/q_shared.h"

#include <windows.h>

#include <cstring>

// what tools/recon/include/windows.h doesn't declare
constexpr DWORD genericRead = 0x80000000, openExisting = 3, replaceExisting = 1, writeThrough = 8;
WINBASEAPI BOOL WINAPI ReadFile(HANDLE, void *, DWORD, DWORD *, void *);
WINBASEAPI BOOL WINAPI MoveFileExW(const wchar_t *, const wchar_t *, DWORD);
WINBASEAPI BOOL WINAPI DeleteFileW(const wchar_t *);

extern unsigned int g_dvar_modifiedFlags;
const char *HardwareProfile_GetValueAsString(const char *name);  // 140498EE0: NULL unless a hardware profile member

namespace
{
constexpr unsigned TEXT_SIZE = 256 * 1024;  // a seta line is at most a name and a value; 0x1000 dvars fit
char s_text[TEXT_SIZE];                     // the text being built
char s_written[TEXT_SIZE];                  // the file's text as last read or written
unsigned s_writtenLength;
bool s_pathFailed;
wchar_t s_path[600];

// t6_enhanced.cfg next to t6_enhanced.dll
const wchar_t *ConfigPath()
{
	if (s_path[0] || s_pathFailed)
		return s_path[0] ? s_path : nullptr;
	DWORD n = GetModuleFileNameW(GetModuleHandleW(T6_ENHANCED_DLL), s_path, 520);
	if (!n || n >= 520)
	{
		s_path[0] = 0;
		s_pathFailed = true;
		return nullptr;
	}
	while (n && s_path[n - 1] != L'\\' && s_path[n - 1] != L'/')
		n--;
	const wchar_t *name = T6_ENHANCED_CFG;
	for (int i = 0; name[i]; i++)
		s_path[n++] = name[i];
	s_path[n] = 0;
	return s_path;
}

// The dvars' read lock (Sys_LockRead: readers wait while a writer holds or wants the lock)
void LockRead()
{
	for (;;)
	{
		InterlockedIncrement(&g_dvarCritSect.readCount);
		if (!g_dvarCritSect.writeCount)
			return;
		InterlockedDecrement(&g_dvarCritSect.readCount);
		while (g_dvarCritSect.writeCount)
			Sleep(0);
	}
}

void UnlockRead() { InterlockedDecrement(&g_dvarCritSect.readCount); }

struct Text
{
	unsigned length;
	bool full;
	void Add(const char *s)
	{
		const unsigned n = (unsigned)strlen(s);
		if (full || length + n >= TEXT_SIZE)
		{
			full = true;
			return;
		}
		memcpy(s_text + length, s, n);
		length += n;
	}
};

// s_text: a header, then a seta line for each archived dvar whose value isn't its default, by name; false when it
// doesn't fit (then nothing is written)
bool BuildConfigText(unsigned *length)
{
	static const dvar_t *archived[0x1000];
	int count = 0;
	LockRead();
	for (int i = 0; i < g_dvarCount && count < 0x1000; i++)
	{
		const dvar_t *dvar = s_sortedDvars[i];
		if (!dvar || !(dvar->flags & DVAR_ARCHIVE) || !dvar->name || !I_stricmp(dvar->name, "cl_cdkey"))
			continue;
		if (Dvar_ValuesEqual(dvar->type, dvar->latched, dvar->reset))
			continue;
		// by name (insertion: a few hundred at most)
		int at = count++;
		while (at && I_stricmp(archived[at - 1]->name, dvar->name) > 0)
		{
			archived[at] = archived[at - 1];
			at--;
		}
		archived[at] = dvar;
	}
	Text text = {};
#ifdef T6_STORE_ZM
	text.Add("// t6_enhanced: settings the game doesn't save itself, written when one changes. The graphics options "
	         "are kept in hardwareprofiles\\hardware_zm.chp.\r\n");
#elif defined(T6_STORE_SP)
	text.Add("// t6_enhanced: settings the game doesn't save itself, written when one changes. The graphics options "
	         "are kept in hardwareprofiles\\hardware.chp.\r\n");
#else
	text.Add("// t6_enhanced: settings the game doesn't save itself, written when one changes. The graphics options "
	         "are kept in hardwareprofiles\\hardware_mp.chp.\r\n");
#endif
	for (int i = 0; i < count; i++)
	{
		// the hardware profile keeps its own (and is applied after this file)
		if (HardwareProfile_GetValueAsString(archived[i]->name))
			continue;
		text.Add("seta ");
		text.Add(archived[i]->name);
		text.Add(" \"");
		text.Add(Dvar_ValueToString(archived[i], archived[i]->latched));
		text.Add("\"\r\n");
	}
	UnlockRead();
	*length = text.length;
	return !text.full;
}
}  // namespace

void EnhancedConfig_AddToBuffer(LocalClientNum_t localClientNum)
{
	const wchar_t *path = ConfigPath();
	if (!path)
		return;
	HANDLE f = CreateFileW(path, genericRead, FILE_SHARE_READ, 0, openExisting, FILE_ATTRIBUTE_NORMAL, 0);
	if (f == INVALID_HANDLE_VALUE)
		return;
	DWORD got = 0;
	const bool ok = ReadFile(f, s_written, TEXT_SIZE - 2, &got, 0);
	CloseHandle(f);
	if (!ok)
		return;
	s_writtenLength = got;
	s_written[got] = '\n';  // the last line ends even without a newline
	s_written[got + 1] = 0;
	Cbuf_AddText(localClientNum, s_written);
}

void EnhancedConfig_WriteIfChanged()
{
	if (!(g_dvar_modifiedFlags & DVAR_ARCHIVE))
		return;
	g_dvar_modifiedFlags &= ~DVAR_ARCHIVE;
	const wchar_t *path = ConfigPath();
	unsigned length;
	if (!path || !BuildConfigText(&length))
		return;
	if (length == s_writtenLength && !memcmp(s_text, s_written, length))
		return;
	wchar_t temp[620];
	int n = 0;
	for (; path[n]; n++)
		temp[n] = path[n];
	for (const wchar_t *ext = L".tmp"; *ext; ext++)
		temp[n++] = *ext;
	temp[n] = 0;
	HANDLE f = CreateFileW(temp, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
	if (f == INVALID_HANDLE_VALUE)
		return;
	DWORD written = 0;
	const bool ok = WriteFile(f, s_text, length, &written, 0) && written == length;
	CloseHandle(f);
	if (ok && MoveFileExW(temp, path, replaceExisting | writeThrough))
	{
		memcpy(s_written, s_text, length);
		s_writtenLength = length;
	}
	else
		DeleteFileW(temp);
}
#endif
