// enhanced/include/enhanced/hdr.h: the HDR picture (P0194, docs/hdr.md), for every renderer. enhanced/gfx_d3d/hdr.cpp has
// what they share; enhanced/gfx_vk/hdr_frame.cpp (Vulkan and Direct3D 12) and enhanced/gfx_d3d/hdr_frame.cpp
// (Direct3D 11) have the frame's image and the pass that shows it.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <windows.h>

struct GfxImage;

struct HdrDisplay
{
	bool on;        // the display is in HDR now (Windows' "Use HDR", or a display that is always in it)
	float peak;     // the brightest it says it gets, in nits; 0 when it doesn't say
	float white;    // Windows' brightness for ordinary content on it, in nits; 0 when Windows doesn't say
};

// The picture is HDR: settled as the swap chain is made, and the same until the renderer ends. The shaders and the
// targets are made for it then, so a renderer without it does nothing differently.
extern bool g_hdr;

// Before the swap chain: whether to ask for an HDR one for `monitor` (r_hdr is on and the display is in HDR). Then what
// came of it.
bool Hdr_Wanted(HMONITOR monitor);
void Hdr_Settled(bool on);
// The display's peak and white again (a new resolution or monitor)
void Hdr_ReadDisplay(HMONITOR monitor);
// The display's peak in nits: r_hdrPeak, or the display's own
float Hdr_Peak();

// The zone's pixel shader `program`, or the one that takes its place: the last pass over the scene keeps what is brighter
// than white. `size` is changed with it.
const void *Hdr_PixelShader(const void *program, unsigned int *size);

// hdr.hlsl's constants for the pass that shows the frame: white, peak, and the brightness setting's step
void Hdr_ShowConstants(float constants[4]);

// The formats of the targets the scene is drawn into: 16 bits a channel where the game has 8
enum : unsigned int { HDR_SCENE_FORMAT = 11, HDR_FRAME_FORMAT = 10 };  // R16G16B16A16_UNORM, R16G16B16A16_FLOAT
inline unsigned int Hdr_SceneFormat(unsigned int format) { return g_hdr ? static_cast<unsigned int>(HDR_SCENE_FORMAT) : format; }

// R_Resolve's destination. The scene and the finished frame are different formats, so the game's one image for copies of
// both ($resolved_scene, targets 6 and 7) is two: this puts the one for what is copied in its place.
GfxImage *Hdr_ResolveDestination(GfxImage *image, bool frame);
void Hdr_UseFrameCopy();  // the frame's in its place now, for a copy made without R_Resolve
// The second of the two, made at the frame's size with the other targets (null: gone with them)
void Hdr_SetFrameCopy(GfxImage *image);

// hdr_frame.cpp: the frame's image, 16-bit floating point, which stands in for the back buffer (target 2)
void Hdr_MakeFrame();
void Hdr_ReleaseFrame();
void Hdr_ShowFrame();  // onto the back buffer, before it is presented
