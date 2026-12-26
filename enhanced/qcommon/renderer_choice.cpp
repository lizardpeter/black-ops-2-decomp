// enhanced/qcommon/renderer_choice.cpp: the choice of renderer (P0191). Names made up.
//
// One enhanced DLL holds each renderer's build of the enhanced code (tools/link_renderers.py). The loader writes one
// renderer's redirects before the game runs (runtime/loader/xinput_proxy.c), so the game never asks which it is: this
// file only keeps the setting and tells the menu about it. A change takes effect when the game starts again.
//
// - r_renderer: the renderer to start with (kept in t6_enhanced.cfg, where the loader reads it);
// - r_renderers: the numbers of the renderers this DLL has, for the menu; empty in a build with one renderer;
// - r_rendererRunning: the one running.
//
// The loader leaves a file, t6_enhanced.starting, that goes once frames are drawn. One still there at the next start
// means the renderer never got that far, and the loader takes another; the setting then follows to the one that works.
#if defined(T6_STORE)
#include "enhanced/enhanced_files.h"
#include "enhanced/renderer_choice.h"
#include "universal/dvar.h"
#include <windows.h>

#if defined(T6_D3D12)
enum { RUNNING = RENDERER_D3D12 };
#elif defined(T6_VULKAN)
enum { RUNNING = RENDERER_VULKAN };
#else
enum { RUNNING = RENDERER_D3D11 };
#endif

WINBASEAPI BOOL WINAPI DeleteFileW(const wchar_t *name);
const dvar_t *_Dvar_RegisterString(const char *dvarName, const char *value, unsigned int flags);

namespace
{
enum { FRAMES_TO_TRUST = 30 };

struct Choice
{
	const dvar_t *renderer;
	unsigned available;
	int frames;
} choice;

// t6_enhanced.starting, next to the DLL
bool StartingPath(wchar_t (&path)[520])
{
	const DWORD length = GetModuleFileNameW(GetModuleHandleW(T6_ENHANCED_DLL), path, 500);
	if (!length || length >= 500)
		return false;
	DWORD dot = length;
	while (dot && path[dot] != L'.')
		dot--;
	const wchar_t *extension = L".starting";
	do
		path[dot++] = *extension;
	while (*extension++);
	return true;
}
}  // namespace

void Renderer_RegisterChoice()
{
	if (choice.renderer)
		return;
	const HMODULE dll = GetModuleHandleW(T6_ENHANCED_DLL);
	const unsigned *available = dll ? reinterpret_cast<const unsigned *>(GetProcAddress(dll, "t6_renderers")) : nullptr;
	choice.available = available ? *available : 0;
	static char listed[8], running[2] = {static_cast<char>('0' + RUNNING), 0};
	int n = 0;
	for (int id = 0; id < 3; id++)
	{
		if (choice.available >> id & 1)
		{
			if (n)
				listed[n++] = ' ';
			listed[n++] = static_cast<char>('0' + id);
		}
	}
	listed[n] = 0;
	// The config writer omits default values. Keep this in sync with the loader.
#ifdef T6_STORE_SP
	const int initial = RENDERER_VULKAN;
#else
	const int initial = RENDERER_D3D11;
#endif
	choice.renderer = _Dvar_RegisterInt("r_renderer", initial, 0, 2, 1,
	                                    "Renderer the game starts with: 0 Direct3D 11, 1 Vulkan, 2 Direct3D 12. Takes effect "
	                                    "when the game starts again");
	_Dvar_RegisterString("r_renderers", listed, 0x40);
	_Dvar_RegisterString("r_rendererRunning", running, 0x40);
}

void Renderer_FrameDone()
{
	if (choice.frames > FRAMES_TO_TRUST || !choice.renderer || !choice.available || ++choice.frames <= FRAMES_TO_TRUST)
		return;
	wchar_t path[520];
	if (StartingPath(path))
		DeleteFileW(path);
	if (Dvar_GetInt(choice.renderer) != RUNNING)
		Dvar_SetInt(choice.renderer, RUNNING);  // the loader passed over the one that was set
}
#endif
