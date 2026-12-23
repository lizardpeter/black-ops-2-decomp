// game_mp/g_trigger_mp.cpp, Store build: triggers as the map's entities spawn them. Each comment gives the server's
// address and the Store MP's.
#define T6_SOURCE "game_mp/g_trigger_mp.cpp"
#ifdef T6_STORE
#include "game/g_script.h"

void InitSentientTrigger(gentity_t *ent);
// name made up: sets spawnflag bits when the entity's "wait" is not positive (inline in the server's
// SP_trigger_multiple)
void SetTriggerOnceFlag(gentity_t *ent, int flag, SpawnVar *spawnVar);

enum { TRIGGER_CONTENTS = 0x405C0008 };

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
