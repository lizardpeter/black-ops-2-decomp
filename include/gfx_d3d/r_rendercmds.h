// gfx_d3d/r_rendercmds.cpp: the front end's hand-off of a frame to the back end.
#pragma once

struct ID3D11Buffer;

// A dynamic vertex buffer and how much of it the frame used (0x10 bytes on x86, 0x18 on x64)
struct GfxVertexBufferState
{
	volatile int used;
	int total;
	ID3D11Buffer *buffer;
	unsigned char *verts;
};

struct GfxBackEndData;

#ifdef T6_STORE
extern GfxBackEndData *frontEndDataOut;
void R_ToggleSmpFrame();
void R_UpdateSkinCacheUsage();
void R_ToggleSmpFrameCmd(unsigned int type);
bool R_HandedHiResTile();  // enhanced/gfx_d3d/r_rendercmds.cpp (P0113)
#endif
