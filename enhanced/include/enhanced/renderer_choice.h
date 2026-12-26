// The renderer the game runs with (P0191; enhanced/qcommon/renderer_choice.cpp).
#pragma once

enum RendererId
{
	RENDERER_D3D11 = 0,
	RENDERER_VULKAN = 1,
	RENDERER_D3D12 = 2,
};

// r_renderer and what the menu reads: at startup, before t6_enhanced.cfg runs.
void Renderer_RegisterChoice();
// Once a frame on the main thread.
void Renderer_FrameDone();
