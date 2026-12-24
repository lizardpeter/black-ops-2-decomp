// Finds the file of the typeface the game's text is drawn in, Agency FB Bold (P0121). The build puts it next to
// the enhanced DLL (assets/fonts); without it there, the computer's own is taken, which Microsoft Office installs.
// font_outlines.cpp checks that it is the right font and does without it otherwise.
#ifdef T6_STORE
#include "enhanced/enhanced_files.h"
#include "enhanced/font_file.h"

#include <stdlib.h>
#include <windows.h>

// what tools/recon/include/windows.h doesn't declare
constexpr DWORD genericRead = 0x80000000, openExisting = 3;
WINBASEAPI BOOL WINAPI ReadFile(HANDLE, void *, DWORD, DWORD *, void *);
WINBASEAPI BOOL WINAPI GetFileSizeEx(HANDLE, LARGE_INTEGER *);
WINBASEAPI DWORD WINAPI GetEnvironmentVariableW(const wchar_t *, wchar_t *, DWORD);

namespace {
const wchar_t FILE_NAME[] = L"AGENCYB.TTF";
const unsigned MOST_BYTES = 8u << 20, PATH_ROOM = 520, NAME_ROOM = 64;

void Append(wchar_t *path, unsigned length, const wchar_t *text)
{
	do
		path[length++] = *text;
	while (*text++);
}

unsigned char *ReadWhole(const wchar_t *path, unsigned *size)
{
	HANDLE file = CreateFileW(path, genericRead, FILE_SHARE_READ, nullptr, openExisting, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE)
		return nullptr;
	unsigned char *bytes = nullptr;
	LARGE_INTEGER length;
	if (GetFileSizeEx(file, &length) && length.QuadPart > 0 && length.QuadPart <= (long long)MOST_BYTES)
		bytes = (unsigned char *)malloc((size_t)length.QuadPart);
	DWORD got = 0;
	if (bytes && (!ReadFile(file, bytes, (DWORD)length.QuadPart, &got, nullptr) || got != (DWORD)length.QuadPart))
	{
		free(bytes);
		bytes = nullptr;
	}
	CloseHandle(file);
	*size = bytes ? got : 0;
	return bytes;
}
}

// Next to the enhanced DLL, in Windows' fonts, then in the user's own
unsigned char *ReadTypefaceFile(unsigned *size)
{
	*size = 0;
	wchar_t path[PATH_ROOM + NAME_ROOM];
	for (int place = 0; place < 3; ++place)
	{
		const wchar_t *const folder = place == 0 ? L"" : place == 1 ? L"\\Fonts\\" : L"\\Microsoft\\Windows\\Fonts\\";
		unsigned length = place == 0 ? GetModuleFileNameW(GetModuleHandleW(T6_ENHANCED_DLL), path, PATH_ROOM)
		                             : GetEnvironmentVariableW(place == 1 ? L"WINDIR" : L"LOCALAPPDATA", path, PATH_ROOM);
		if (!length || length >= PATH_ROOM)
			continue;
		if (place == 0)
			while (length && path[length - 1] != L'\\' && path[length - 1] != L'/')
				--length;
		Append(path, length, folder);
		while (path[length])
			++length;
		Append(path, length, FILE_NAME);
		if (unsigned char *const bytes = ReadWhole(path, size))
			return bytes;
	}
	return nullptr;
}
#endif
