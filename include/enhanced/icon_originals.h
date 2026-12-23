// enhanced/gfx_d3d/icon_originals.cpp: the HUD's and menus' small icons and the larger pictures of the same things (P0123).
#pragma once

const int ICON_COUNT = 19;
int IconNamed(const char *imageName, bool large);  // which icon's small or large picture this image is, or -1
const char *SmallIconName(int icon);

// A BC1 or BC3 picture (DXGI_FORMAT 71, 77) as RGBA bytes, rows top down; `rowPitch` is a row of blocks'. False for
// another format, or a size that isn't whole blocks.
bool DecodeBlocks(const unsigned char *blocks, unsigned rowPitch, int w, int h, unsigned format, unsigned char *out);
