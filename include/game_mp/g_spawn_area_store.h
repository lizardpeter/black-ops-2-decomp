#pragma once
#include "game/g_script.h"

// qcommon/cm_world.cpp: arguments passed by the inlined CM_AreaEntities.
struct areaParms_t
{
	const vec3_t *mins;
	const vec3_t *maxs;
	int *list;
	int count;
	int maxcount;
	int contentmask;
};
static_assert(__builtin_offsetof(areaParms_t, list) == 0x10, "areaParms_t.list");
static_assert(__builtin_offsetof(areaParms_t, count) == 0x18, "areaParms_t.count");
static_assert(__builtin_offsetof(areaParms_t, contentmask) == 0x20, "areaParms_t.contentmask");
void CM_AreaEntities_r(unsigned nodeIndex, areaParms_t *ap);
