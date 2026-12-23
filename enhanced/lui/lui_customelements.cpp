// Enhanced lui/lui_customelements.cpp (P0160, B0232): a downloaded picture shows in Zombies' menus too.
//
// A thumbnail (the message of the day's picture, a screenshot's) is loaded into one of 32 scratch images, and drawn
// with the material of the same name. Multiplayer loads those materials at the start (code_post_gfx_mp.ff), but
// Zombies has them in common_zm.ff, which only a match loads: before one, the menus found no such material and drew the
// default one, a checkerboard. ui_cursor, which both games load at the start, is the same material with another
// picture (technique set, state bits, sampler, sort key), so a copy of it with the scratch image stands in when the
// named one isn't there to show it.
#define T6_SOURCE "lui/lui_customelements.cpp"
#ifdef T6_STORE
#include "lui/lui_customelements.h"

static Material s_pictureMaterials[32];
static MaterialTextureDef s_pictureTextures[32];

// The scratch image's stand-in material; null if ui_cursor isn't as expected
static Material *PictureMaterial(GfxImage *image, int slot)
{
	const Material *const base = Material_RegisterHandle("ui_cursor", 3, true, -1);
	if ((unsigned)slot >= 32 || !base || base->textureCount != 1 || !base->textureTable || base->constantCount)
		return nullptr;
	Material &material = s_pictureMaterials[slot];
	if (material.techniqueSet != base->techniqueSet || s_pictureTextures[slot].image != image)
	{
		s_pictureTextures[slot] = *base->textureTable;
		s_pictureTextures[slot].image = image;
		material = *base;
		material.textureTable = &s_pictureTextures[slot];
	}
	return &material;
}

namespace LUI
{
// src: Store MP 1406F0A00, ZM 1406EDF90 (Xbox 360 82A910A8). setupImageViewer's element, laid out: a downloaded thumbnail
// (fileId type 2) that is ready is shown through the material named after the scratch image it was loaded into.
void LUIElement_ImageViewerLayout(LocalClientNum_t localClientNum, UIElement *element, UIElement *root, int width,
                                  int height, lua_State *luaVM)
{
	if (element->viewerType == 2 && UI_Screenshot_IsReady(2, element->viewerId))
	{
		float s0, t0, s1, t1;
		int slot;
		if (GfxImage *const image = UI_Screenshot_GetImageAndParameters(localClientNum, 2, element->viewerId, &s0, &t0, &s1, &t1, &slot))
		{
			const char *const name = va("%s%d", "streaming_temp_image_", slot);
			Material *material = *name ? Material_RegisterHandle(name, 3, true, -1) : rgp.defaultMaterial;
			if (!material || !material->textureCount || !material->textureTable || material->textureTable->image != image)
			{
				if (Material *const picture = PictureMaterial(image, slot))
					material = picture;
			}
			if (material)
			{
				element->flags &= ~2u;
				element->material = material;
			}
		}
	}
	LUIElement_DefaultLayout(localClientNum, element, root, width, height, luaVM);
}
}  // namespace LUI
#endif
