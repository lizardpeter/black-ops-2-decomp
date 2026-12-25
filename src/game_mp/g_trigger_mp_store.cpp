// game_mp/g_trigger_mp.cpp, Store build: triggers as the map's entities spawn them. Each comment gives the server's
// address and the Store MP's.
#define T6_SOURCE "game_mp/g_trigger_mp.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_internal_store.h"
#include "game/g_script.h"
#include "game_mp/g_spawn_mp_store.h"

void SP_trigger_box(gentity_t *ent, SpawnVar *spawnVar);

enum { TRIGGER_CONTENTS = 0x405C0008 };

// 0063FDC0  game_mp/g_trigger_mp.cpp:69 (140306190): what a trigger touches, from its spawnflags
void InitSentientTrigger(gentity_t *self)
{
	const int spawnflags = self->spawnflags;
	self->contents = 0;
	if (!(spawnflags & 8))
		self->contents = 0x40000000;
	if (spawnflags & 1)
		self->contents |= 0x40000;
	if (spawnflags & 2)
		self->contents |= 0x80000;
	if (spawnflags & 4)
		self->contents |= 0x100000;
	if (spawnflags & 0x10)
		self->contents |= 8;
}

// name made up: sets spawnflag bits when the entity's "wait" is there and not positive (inline in the server's
// SP_trigger_multiple) (1403060D0)
void SetTriggerOnceFlag(gentity_t *ent, int flag, SpawnVar *spawnVar)
{
	float wait;
	if (spawnVar && G_SpawnFloat(spawnVar, "wait", "", &wait) && wait <= 0.0f)
		ent->spawnflags |= flag;
}

// 0063FEF0  game_mp/g_trigger_mp.cpp:135 (1403062C0)
void init_trigger_radius(gentity_t *ent, float radius, float height)
{
	ent->mins = {{-radius, -radius, 0.0f}};
	ent->maxs = {{radius, radius, height}};
	ent->r.svFlags = 0x21;
	InitSentientTrigger(ent);
	ent->contents |= 0x200000;
	ent->trigger.singleUserEntIndex = ENTITYNUM_NONE;
	ent->s.otherEntityNum = ENTITYNUM_NONE;
	ent->trigger.perk = 0x3F;
	ent->s.secondBcAlias = 0;  // un3.hintString
	ent->s.scale = 0xFF;
}

// InitTrigger's first half, which every brush trigger starts with
static bool SetTriggerModel(gentity_t *ent, int contents)
{
	if (!SV_SetBrushModel(ent))
	{
		G_FreeEntity(ent);
		return false;
	}
	ent->contents = contents;
	ent->r.svFlags = 1;
	ent->s.lerp.eFlags |= 1;
	if (!ent->model)
		ent->s.lerp.eFlags |= 0x20;
	return true;
}

// 0063FE70  game_mp/g_trigger_mp.cpp:109 (140306240)
void SP_trigger_multiple(gentity_t *ent, SpawnVar *spawnVar)
{
	if (ent->spawnflags & 0x80)
	{
		G_FreeEntity(ent);
		return;
	}
	ent->handler = 4;
	SetTriggerOnceFlag(ent, 0x40, spawnVar);
	if (SetTriggerModel(ent, TRIGGER_CONTENTS))
	{
		InitSentientTrigger(ent);
		SV_LinkEntity(ent);
	}
}

// 0063FF80  game_mp/g_trigger_mp.cpp:161 (140306350)
void SP_trigger_radius(gentity_t *ent, SpawnVar *spawnVar)
{
	float radius;
	float height;
	if (spawnVar)
	{
		if (!G_SpawnFloat(spawnVar, "radius", "", &radius))
			Com_Error(ERR_DROP, "radius not specified for trigger_radius at (%g %g %g)", ent->currentOrigin.x,
			          ent->currentOrigin.y, ent->currentOrigin.z);
		if (!G_SpawnFloat(spawnVar, "height", "", &height))
			Com_Error(ERR_DROP, "height not specified for trigger_radius at (%g %g %g)", ent->currentOrigin.x,
			          ent->currentOrigin.y, ent->currentOrigin.z);
	}
	else
	{
		if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) < 5)
			SCR_ERROR("USAGE: spawn( \"trigger_radius\", <origin>, <spawnflags>, <radius>, <height> )");
		radius = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 3);
		height = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 4);
	}
	init_trigger_radius(ent, radius, height);
	ent->handler = 4;
	SetTriggerOnceFlag(ent, 0x40, spawnVar);
	SV_LinkEntity(ent);
}

// 00640510  game_mp/g_trigger_mp.cpp:280 (1403069A0)
void SP_trigger_box_use(gentity_t *ent, SpawnVar *spawnVar)
{
	SP_trigger_box(ent, spawnVar);
	SL_RemoveRefToString(ent->classname);
	ent->classname = scr_const.trigger_box;
	SL_AddRefToString(scr_const.trigger_box);
	ent->handler = 0x16;
}

// 00640560  game_mp/g_trigger_mp.cpp:297 (140306A40): as tall as the map
void SP_trigger_disk(gentity_t *ent, SpawnVar *spawnVar)
{
	float radius;
	if (!G_SpawnFloat(spawnVar, "radius", "", &radius))
		Com_Error(ERR_DROP, "radius not specified for trigger_radius at (%g %g %g)", ent->currentOrigin.x,
		          ent->currentOrigin.y, ent->currentOrigin.z);
	if (ent->spawnflags & 0x80)
	{
		G_FreeEntity(ent);
		return;
	}
	radius += 64.0f;
	ent->handler = 4;
	ent->mins = {{-radius, -radius, -100000.0f}};
	ent->maxs = {{radius, radius, 100000.0f}};
	ent->r.svFlags = 0x41;
	SetTriggerOnceFlag(ent, 0x40, spawnVar);
	InitSentientTrigger(ent);
	SV_LinkEntity(ent);
}

// 006407C0  game_mp/g_trigger_mp.cpp:395 (140306CB0): the server reads the unused "sound" key too
void SP_trigger_hurt(gentity_t *ent, SpawnVar *)
{
	if (!SetTriggerModel(ent, TRIGGER_CONTENTS))
		return;
	if (!ent->damage)
		ent->damage = 5;
	ent->handler = ent->spawnflags & 1 ? 5 : 6;
}

// 00640830  game_mp/g_trigger_mp.cpp:424 (140306D30)
void SP_trigger_once(gentity_t *ent, SpawnVar *)
{
	if (ent->spawnflags & 0x80)
	{
		G_FreeEntity(ent);
		return;
	}
	ent->handler = 4;
	ent->spawnflags |= 0x40;
	if (SetTriggerModel(ent, TRIGGER_CONTENTS))
	{
		InitSentientTrigger(ent);
		SV_LinkEntity(ent);
	}
}

// 00640A40  game_mp/g_trigger_mp.cpp:629 (140307020)
void SP_trigger_damage(gentity_t *ent, SpawnVar *spawnVar)
{
	if (spawnVar && spawnVar->spawnVarsValid)
	{
		G_SpawnInt(spawnVar, "accumulate", "0", &ent->trigger.accumulate);
		G_SpawnInt(spawnVar, "threshold", "0", &ent->trigger.threshold);
	}
	else
	{
		if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) < 5)
			SCR_ERROR("USAGE: spawn( \"trigger_damage\", <origin>, <spawnflags>, <radius>, <height> )");
		const float radius = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 3);
		const float height = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 4);
		ent->mins = {{-radius, -radius, 0.0f}};
		ent->maxs = {{radius, radius, height}};
	}
	ent->health = 32000;
	ent->takedamage = 1;
	ent->handler = 7;
	SetTriggerOnceFlag(ent, 0x200, spawnVar);
	if (spawnVar && spawnVar->spawnVarsValid)
	{
		if (!SV_SetBrushModel(ent))
		{
			G_FreeEntity(ent);
			return;
		}
		ent->r.svFlags = 1;
	}
	else
		ent->r.svFlags = 0x21;
	ent->contents = TRIGGER_CONTENTS;
	ent->s.lerp.eFlags |= 1;
	if (!ent->model)
		ent->s.lerp.eFlags |= 0x20;
	SV_LinkEntity(ent);
}

// 006411C0  game_mp/g_trigger_mp.cpp:829 (140307850)
void SP_trigger_lookat(gentity_t *ent, SpawnVar *)
{
	if (SetTriggerModel(ent, 0x20000000))
		SV_LinkEntity(ent);
}

// (1403078E0)
void SP_trigger_ik_playerclip_terrain(gentity_t *ent, SpawnVar *)
{
	ent->handler = 0x1D;
	if (SetTriggerModel(ent, TRIGGER_CONTENTS))
		SV_LinkEntity(ent);
}

// 005EECF0  game_mp/g_misc_mp.cpp:228 (1402A1CF0)
void SP_info_volume(gentity_t *ent, SpawnVar *)
{
	if (!SV_SetBrushModel(ent))
	{
		G_FreeEntity(ent);
		return;
	}
	ent->s.lerp.eFlags |= 1;
	ent->contents = 0;
	ent->r.svFlags = 1;
	SV_LinkEntity(ent);
}

// game/g_scr_mover.cpp (1402F7850)
void SP_script_origin(gentity_t *ent, SpawnVar *)
{
	ent->s.lerp.eFlags |= 0x10;
	ent->s.eType = ET_SCRIPTMOVER;
	ent->handler = 8;
	ent->r.svFlags = 0;
	ent->s.lerp.pos.trBase = ent->currentOrigin;
	ent->s.lerp.pos.trType = 0;
	ent->s.lerp.apos.trBase = ent->currentAngles;
	ent->flags |= 0x1000;
	ent->s.lerp.apos.trType = 0;
	ent->contents = 0;
	SV_LinkEntity(ent);
	ent->r.svFlags |= 1;
}
#endif
