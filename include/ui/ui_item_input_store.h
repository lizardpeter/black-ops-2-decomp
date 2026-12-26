#pragma once
#ifdef T6_STORE
#include "client/keycodes.h"
#include "universal/q_shared.h"
#include "universal/dvar.h"
#include "ui/ui_shared.h"

const char *GamerProfile_GetVariableAsString(const char *name, ControllerIndex_t controllerIndex);
bool GamerProfile_SetVariableFromString_Internal(const char *name, ControllerIndex_t controllerIndex, int index,
                                                 const char *value);
#ifdef T6_STORE_SP
const dvar_t *Dvar_SetFromStringByNameFromSource(const char *name, const char *value, DvarSetSource source, unsigned flags);
#else
const dvar_t *_Dvar_RegisterString(const char *name, const char *value, unsigned flags);
void Dvar_SetFromStringFromSource(const dvar_t *dvar, const char *value, DvarSetSource source);
#endif

// keyNum_t values from the server PDB.
enum
{
	K_DPAD_LEFT = 22, K_DPAD_RIGHT,
	K_APAD_LEFT = 30, K_APAD_RIGHT,
	K_MOUSE1 = 200, K_MOUSE2, K_MOUSE3,
};

// 00723340  ui/ui_shared.cpp (inlined)
static inline bool Item_ShouldHandleKey(UiContext *dc, itemDef_s *item, int key)
{
	const int mask = WINDOW_VISIBLE | WINDOW_HAS_FOCUS;
	if ((item->window.dynamicFlags[dc->contextIndex] & mask) != mask)
		return false;
	if (key == K_MOUSE1 || key == K_MOUSE2 || key == K_MOUSE3)
		return dc->isCursorVisible && Rect_ContainsPoint(dc->contextIndex, &item->window.rect, dc->cursor.x, dc->cursor.y);
	return true;
}

static inline void Item_SetDvar(const char *name, const char *value)
{
#ifdef T6_STORE_SP
	Dvar_SetFromStringByNameFromSource(name, value, DVAR_SOURCE_INTERNAL, DVAR_EXTERNAL);
#else
	if (const dvar_t *dvar = Dvar_FindVar(name))
		Dvar_SetFromStringFromSource(dvar, value, DVAR_SOURCE_INTERNAL);
	else
		_Dvar_RegisterString(name, value, DVAR_EXTERNAL);
#endif
}
#endif
