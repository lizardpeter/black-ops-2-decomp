// The HUD shows grenades and equipment as pictures of 32x32 texels, while the game has the same pictures at 128x128 in
// code_post_gfx_mp, which is always loaded (P0123). It shows some of the large ones too, at a third of their size, and
// they have no smaller levels, so their edges are jagged: they are given them. The scorestreaks' ks_menu_*_64 and _256 are not listed: those are
// different pictures, grey ones and coloured ones.
#ifdef T6_STORE
#include "enhanced/icon_originals.h"

#include <string.h>

namespace {
const char *const g_icons[ICON_COUNT][2] = {
	{"grenadeicon_32", "grenadeicon"},
	{"hud_bounce_betty_32", "hud_bounce_betty"},
	{"hud_claymore_32", "hud_claymore"},
	{"hud_empgrenade_32", "hud_empgrenade"},
	{"hud_hatchet_32", "hud_hatchet"},
	{"hud_proximitymine_32", "hud_proximitymine"},
	{"hud_satchelcharge_32", "hud_satchelcharge"},
	{"hud_sensor_grenade_32", "hud_sensor_grenade"},
	{"hud_sticky_grenade_32", "hud_sticky_grenade"},
	{"hud_trophy_system_32", "hud_trophy_system"},
	{"hud_uav_radio_32", "hud_uav_radio"},
	{"hud_us_flashgrenade_32", "hud_us_flashgrenade"},
	{"hud_us_stungrenade_32", "hud_us_stungrenade"},
	{"menu_mp_lobby_locked", "menu_mp_lobby_locked_big"},
	{"purchase_token_64", "purchase_token_128"},
	{nullptr, "hud_us_grenade"},
	{nullptr, "hud_us_smokegrenade"},
	{nullptr, "hud_tact_insert"},
	{nullptr, "hud_tact_insert_128"},
};

void Colours(const unsigned char *block, bool threeAllowed, unsigned char (*to)[4])
{
	const unsigned c0 = block[0] | (unsigned)block[1] << 8, c1 = block[2] | (unsigned)block[3] << 8;
	for (int i = 0; i < 2; ++i)
	{
		const unsigned c = i ? c1 : c0, r = c >> 11, g = c >> 5 & 63, b = c & 31;
		to[i][0] = (unsigned char)(r << 3 | r >> 2);
		to[i][1] = (unsigned char)(g << 2 | g >> 4);
		to[i][2] = (unsigned char)(b << 3 | b >> 2);
		to[i][3] = 255;
	}
	const bool three = threeAllowed && c0 <= c1;
	for (int k = 0; k < 3; ++k)
	{
		const int a = to[0][k], b = to[1][k];
		to[2][k] = (unsigned char)(three ? (a + b) / 2 : (2 * a + b) / 3);
		to[3][k] = (unsigned char)(three ? 0 : (a + 2 * b) / 3);
	}
	to[2][3] = 255;
	to[3][3] = three ? 0 : 255;
}
}

int IconNamed(const char *imageName, bool large)
{
	for (int i = 0; imageName && i < ICON_COUNT; ++i)
		if (g_icons[i][large] && !strcmp(g_icons[i][large], imageName))
			return i;
	return -1;
}

const char *SmallIconName(int icon) { return g_icons[icon][0]; }

bool DecodeBlocks(const unsigned char *blocks, unsigned rowPitch, int w, int h, unsigned format, unsigned char *out)
{
	const bool alpha = format == 77;
	if ((format != 71 && !alpha) || w <= 0 || h <= 0 || w % 4 || h % 4 || rowPitch < (unsigned)w / 4 * (alpha ? 16 : 8))
		return false;
	for (int y = 0; y < h; y += 4)
		for (int x = 0; x < w; x += 4)
		{
			const unsigned char *block = blocks + (unsigned)y / 4 * rowPitch + x / 4 * (alpha ? 16 : 8);
			unsigned char levels[8], colours[4][4];
			unsigned long long which = 0;
			if (alpha)
			{
				const int a = levels[0] = block[0], b = levels[1] = block[1];
				for (int i = 2; i < 8; ++i)
					levels[i] = (unsigned char)(a > b ? ((8 - i) * a + (i - 1) * b) / 7 : i < 6 ? ((6 - i) * a + (i - 1) * b) / 5 : i == 6 ? 0 : 255);
				for (int i = 0; i < 6; ++i)
					which |= (unsigned long long)block[2 + i] << (8 * i);
				block += 8;
			}
			Colours(block, !alpha, colours);
			for (int i = 0; i < 16; ++i)
			{
				unsigned char *const to = out + 4 * ((y + i / 4) * w + x + i % 4);
				memcpy(to, colours[block[4 + i / 4] >> (i % 4 * 2) & 3], 4);
				if (alpha)
					to[3] = levels[which >> (3 * i) & 7];
			}
		}
	return true;
}
#endif
