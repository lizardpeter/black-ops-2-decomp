// game_mp/g_scr_main_mp.cpp: models, vehicle usability and hiding entities.
#ifdef T6_STORE
#include "game/g_script_args_store.h"
#include "game_mp/g_dobj_store.h"

void G_DObjUpdate(gentity_t *ent);
int DObjGetContents(const DObj *obj);
void DObjCalcBounds(DObj *obj, vec3_t &mins, vec3_t &maxs);
void SV_LinkEntity(gentity_t *ent);
void G_ClearGroundEntityRefs(gentity_t *ent);
void G_HideVehicle(gentity_t *ent);
int SV_DObjGetBoneIndex(const gentity_t *ent, unsigned tag);
void turret_RestoreDefaultDropPitch(gentity_t *ent);

// 00618570  game_mp/g_scr_main_mp.cpp:3531 (1402D45C0)
void SetModelInternal(gentity_t *ent, const char *name)
{
	ent->model = *name ? G_ModelIndex(name) : 0;
	G_DObjUpdate(ent);
	if (ent->s.eType == ET_SCRIPTMOVER || ent->s.eType == ET_PLANE)
	{
		if (DObj *obj = Com_GetServerDObj(ent->s.number))
		{
			ent->contents |= DObjGetContents(obj);
			DObjCalcBounds(obj, ent->mins, ent->maxs);
		}
	}
	SV_LinkEntity(ent);
}

// 006185E0  g_scr_main_mp.cpp:3551 (1402D4660)
void ScrCmd_SetModel(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	SetModelInternal(entity, Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
}

// 00618610  g_scr_main_mp.cpp:3574 (1402D46B0)
void ScrCmd_SetEnemyModel(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	entity->s.enemyModel = *name ? G_ModelIndex(name) : 0;
}

// 0062F7F0  g_scr_main_mp.cpp:3931 (1402D5250)
void ScrCmd_MakeUsable(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	entity->contents |= 0x200000;
	if (entity->s.eType == ET_VEHICLE)
	{
		// G_MakeVehicleUsable (0064FD60) fills missing entry and seat tags.
		entity->spawnflags |= 1;
		vehicle_t *vehicle = entity->vehicle;
		bool hasEntry = false;
		for (int index : vehicle->entryPoints)
			if (index >= 0)
				hasEntry = true;
		if (!hasEntry)
			vehicle->entryPoints[0] = SV_DObjGetBoneIndex(entity, scr_const.tag_origin);
		vehicle = entity->vehicle;
		if (vehicle->seats[0] < 0)
			vehicle->seats[0] = SV_DObjGetBoneIndex(entity, scr_const.tag_origin);
	}
	if (entity->s.eType == ET_SCRIPTMOVER && Scr_GetNumParam(SCRIPTINSTANCE_SERVER))
		entity->s.hardline.team = static_cast<unsigned char>(Scr_GetTeam(SCRIPTINSTANCE_SERVER, 0));
}

// 00619020  g_scr_main_mp.cpp:3992 (1402D53A0)
void ScrCmd_Hide(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	entity->s.lerp.eFlags |= 0x20;
	if (entity->client)
		entity->client->ps.eFlags |= 0x20;
	entity->s.clientMask[0] = -1;
	if (entity->s.eType == ET_VEHICLE)
		G_HideVehicle(entity);
	G_ClearGroundEntityRefs(entity);
}

// 0061E6E0  g_scr_main_mp.cpp:8312 (1402DE770)
void GScr_RestoreDefaultDropPitch(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	if (!entity->pTurretInfo)
		SCR_ERROR("entity is not a turret");
	turret_RestoreDefaultDropPitch(entity);
}
#endif
