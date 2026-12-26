// tests/loader/renderer_choice_test.c: which renderer the loader starts (runtime/loader/xinput_proxy.c, P0191), with
// the files next to it kept in memory.
//
//     clang -std=c11 -fms-extensions -fshort-wchar -Wno-ignored-attributes -Iruntime/loader tests/loader/renderer_choice_test.c -o t && ./t
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define __stdcall
#define __declspec(x)
#include "../../runtime/loader/xinput_proxy.c"

static char s_config[512], s_starting[8];
static int s_hasConfig, s_hasStarting, campaign;

static int Ends(const WCHAR *path, const char *end)
{
	size_t n = 0, e = strlen(end);
	while (path[n])
		++n;
	for (size_t i = 0; i < e; ++i)
		if (n < e || path[n - e + i] != (WCHAR)end[i])
			return 0;
	return 1;
}

HANDLE CreateFileW(const WCHAR *name, DWORD access, DWORD share, void *security, DWORD disposition, DWORD flags, HANDLE templ)
{
	const int starting = Ends(name, campaign ? "\\t6_enhanced_sp.starting" : "\\t6_enhanced_zm.starting");
	assert(starting || Ends(name, campaign ? "\\t6_enhanced_sp.cfg" : "\\t6_enhanced_zm.cfg"));
	if (access == GENERIC_WRITE)
	{
		assert(starting && disposition == CREATE_ALWAYS);
		s_hasStarting = 1;
		memset(s_starting, 0, sizeof(s_starting));
	}
	else if (!(starting ? s_hasStarting : s_hasConfig))
		return INVALID_HANDLE_VALUE;
	return starting ? s_starting : s_config;
}
BOOL ReadFile(HANDLE file, void *data, DWORD size, DWORD *got, void *overlapped)
{
	*got = (DWORD)strlen(file);
	assert(*got < size);
	memcpy(data, file, *got);
	return 1;
}
BOOL WriteFile(HANDLE file, const void *data, DWORD size, DWORD *written, void *overlapped)
{
	assert(file == s_starting && size == 1);
	memcpy(file, data, size);
	*written = size;
	return 1;
}
BOOL CloseHandle(HANDLE handle) { return 1; }
// not reached
HMODULE LoadLibraryW(const WCHAR *name) { return 0; }
FARPROC GetProcAddress(HMODULE module, const char *name) { return 0; }
HMODULE GetModuleHandleW(const WCHAR *name) { return 0; }
DWORD GetModuleFileNameW(HMODULE module, WCHAR *path, DWORD size) { return 0; }
DWORD GetSystemDirectoryW(WCHAR *path, DWORD size) { return 0; }
BOOL VirtualProtect(void *address, SIZE_T size, DWORD protect, DWORD *old) { return 0; }
HANDLE GetCurrentProcess(void) { return 0; }
BOOL TerminateProcess(HANDLE process, DWORD exitCode) { return 0; }
void OutputDebugStringA(const char *text) {}
BOOL FlushInstructionCache(HANDLE process, const void *address, SIZE_T size) { return 0; }
BOOL DisableThreadLibraryCalls(HMODULE module) { return 0; }
DWORD GetFileAttributesW(const WCHAR *name) { return 0; }
DWORD GetLastError(void) { return 0; }

static int Start(const char *config, const char *starting, DWORD available)
{
	WCHAR path[MAX_PATH + 32] = u"C:\\game\\";
	s_hasConfig = config != 0;
	s_hasStarting = starting != 0;
	strcpy(s_config, config ? config : "");
	strcpy(s_starting, starting ? starting : "");
	const int chosen = ChooseRenderer(path, 8, campaign ? "t6_enhanced_sp.dll" : "t6_enhanced_zm.dll", available, campaign);
	// what is started is marked, so that a start that fails is known next time
	assert(s_hasStarting && s_starting[0] == '0' + chosen && !s_starting[1]);
	return chosen;
}

int main(void)
{
	enum { DX11 = 1, VK = 2, DX12 = 4, ALL = 7 };
	assert(Start(0, 0, ALL) == 0);
	assert(Start("// settings\r\nseta cg_fovScale \"1\"\r\n", 0, ALL) == 0);
	assert(Start("seta r_renderer \"1\"\r\n", 0, ALL) == 1);
	assert(Start("// settings\r\nseta cg_fovScale \"1\"\r\nseta r_renderer \"2\"\r\nseta x \"1\"\r\n", 0, ALL) == 2);
	// not a line of its own, cut short, or not a renderer
	assert(Start("// seta r_renderer \"1\"\r\n", 0, ALL) == 0);
	assert(Start("seta r_renderer \"", 0, ALL) == 0);
	assert(Start("seta r_renderer \"9\"\r\n", 0, ALL) == 0);
	// one the DLL hasn't
	assert(Start("seta r_renderer \"2\"\r\n", 0, DX11 | VK) == 0);
	assert(Start(0, 0, VK) == 1);
	// one that did not get to draw last time gives way to another, and is tried when there is no other
	assert(Start("seta r_renderer \"1\"\r\n", "1", ALL) == 0);
	assert(Start(0, "0", ALL) == 1);
	assert(Start(0, "0", DX11 | DX12) == 2);
	assert(Start("seta r_renderer \"1\"\r\n", "1", VK) == 1);
	assert(Start("seta r_renderer \"1\"\r\n", "0", ALL) == 1);
	assert(Start("seta r_renderer \"2\"\r\n", "2", DX11 | VK) == 0);
	campaign = 1;
	assert(Start(0, 0, ALL) == 1);
	assert(Start("seta r_renderer \"0\"\r\n", 0, ALL) == 0);
	assert(Start("seta r_renderer \"2\"\r\n", 0, ALL) == 2);
	assert(Start("seta r_renderer \"2\"\r\n", "2", ALL) == 1);
	assert(Start(0, "1", ALL) == 0);
	assert(Start(0, "1", VK | DX12) == 2);
	assert(Start(0, "1", VK) == 1);
	assert(Start(0, "2", DX12) == 2);
	assert(Start("seta r_renderer \"9\"\r\n", "1", VK) == 1);
	puts("the loader's choice of renderer: ok");
	return 0;
}
