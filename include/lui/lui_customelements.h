// LUI's custom elements (lui/lui_customelements.cpp), Store build.
#pragma once
#include <stddef.h>

#include "gfx_d3d/r_store_local.h"

#include "qcommon/qcommon.h"
struct lua_State;

namespace LUI
{
// A LUI element, as far as the image viewer's layout reads it (the names are made up)
struct UIElement
{
	Material *material;
	unsigned char pad08[0xC];
	unsigned int flags;  // 14: bit 1 is cleared once there is a material
	unsigned char pad18[0x98];
	unsigned long long viewerId;  // B0: setupImageViewer's file ID,
	unsigned char padB8[8];
	int viewerType;  // C0: and its type (2: a thumbnail)
};
static_assert(offsetof(UIElement, flags) == 0x14 && offsetof(UIElement, viewerId) == 0xB0 &&
              offsetof(UIElement, viewerType) == 0xC0, "Store UIElement");

void LUIElement_DefaultLayout(LocalClientNum_t localClientNum, UIElement *element, UIElement *root, int width,
                              int height, lua_State *luaVM);  // Store MP 1406A9120, ZM 1406A6810
}

bool UI_Screenshot_IsReady(int type, unsigned long long id);  // Store MP 140415910, ZM 140416C70
// Store MP 140413830, ZM 140414B50: the picture, its corners' texture coordinates and its scratch image's number
GfxImage *UI_Screenshot_GetImageAndParameters(LocalClientNum_t localClientNum, int type, unsigned long long id, float *s0,
                                              float *t0, float *s1, float *t1, int *slot);
Material *Material_RegisterHandle(const char *name, int imageTrack, bool errorIfMissing, int waitTime);
