// lui/lui_customelements.cpp (the Xbox 360 client's LUI_CustomElements.obj; the dedicated server has no LUI)
#define T6_SOURCE "lui/lui_customelements.cpp"
#ifdef T6_STORE
#include "lui/lui_customelements.h"

namespace LUI
{
// Store MP 1406F0A00, ZM 1406EDF90 (Xbox 360 82A910A8). setupImageViewer's element, laid out: a downloaded thumbnail
// (fileId type 2) that is ready is shown through the material named after the scratch image it was loaded into.
void LUIElement_ImageViewerLayout(LocalClientNum_t localClientNum, UIElement *element, UIElement *root, int width,
                                  int height, lua_State *luaVM)
{
	if (element->viewerType == 2 && UI_Screenshot_IsReady(2, element->viewerId))
	{
		float s0, t0, s1, t1;
		int slot;
		if (UI_Screenshot_GetImageAndParameters(localClientNum, 2, element->viewerId, &s0, &t0, &s1, &t1, &slot))
		{
			const char *const name = va("%s%d", "streaming_temp_image_", slot);
			Material *const material = *name ? Material_RegisterHandle(name, 3, true, -1) : rgp.defaultMaterial;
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
