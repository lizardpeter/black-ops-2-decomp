#pragma once
#include "game/g_script_args_store.h"

// game/g_main_common.cpp: the Store widens all ten callback pointers.
struct entityHandler_t
{
	unsigned char unknown0[0x20];
	void (*use)(gentity_t *, gentity_t *, gentity_t *);
	unsigned char unknown28[0x58 - 0x28];
};
static_assert(sizeof(entityHandler_t) == 0x58, "entityHandler_t");
static_assert(__builtin_offsetof(entityHandler_t, use) == 0x20, "entityHandler_t.use");
extern entityHandler_t entityHandlers[];

// name made up: the triggers a player can use, as the commands about them test
static inline bool IsUsableTrigger(const gentity_t *ent)
{
	return ent->classname == scr_const.trigger_use || ent->classname == scr_const.trigger_use_touch ||
	       ent->classname == scr_const.trigger_radius || ent->classname == scr_const.trigger_box ||
	       ent->classname == scr_const.trigger_radius_use;
}
// name made up: the error for another entity, with the five class names
static inline void UsableTriggerError(const char *format)
{
	SCR_ERROR(va(format, SL_ConvertToString(scr_const.trigger_use), SL_ConvertToString(scr_const.trigger_use_touch),
	             SL_ConvertToString(scr_const.trigger_radius), SL_ConvertToString(scr_const.trigger_box),
	             SL_ConvertToString(scr_const.trigger_radius_use)));
}
