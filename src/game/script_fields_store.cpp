// game/actor_fields.cpp and vehicle_fields.cpp, Store build: what scripts set on an actor or a vehicle as a field. Each
// comment gives the server's address and the Store MP's.
#define T6_SOURCE "game/actor_fields.cpp"
#ifdef T6_STORE
#include "game/actor_store.h"
#include "game/g_script.h"
#include "game/script_fields_store.h"

void G_DObjUpdate(gentity_t *ent);

enum { NUM_AI_SPECIES = 4, AI_SPECIES_DOG = 1, FL_800 = 0x800 };
extern const unsigned short *const g_AISpeciesNames[NUM_AI_SPECIES];

// name made up: a field's place in the object it belongs to, by the offset its table entry gives
static float *FieldFloat(void *object, const ScriptField *field)
{
	return reinterpret_cast<float *>(static_cast<unsigned char *>(object) + field->ofs);
}

// name made up: the argument between 0 and 1; the last of the two errors is reported for anything else that isn't
// above 1, not a number included
static float GetClampedFloat(const ScriptField *field, const char *above, const char *below)
{
	const float value = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	if (value > 1.0f)
	{
		SCR_ERROR(va(above, field->name, value));
		return 1.0f;
	}
	if (value >= 0.0f)
		return value;
	SCR_ERROR(va(below, field->name, value));
	return 0.0f;
}

// 00874130  game/actor_fields.cpp:452 (140534D30)
void ActorScr_Clamp_0_1(actor_t *pSelf, const actor_fields_s *pField)
{
	*FieldFloat(pSelf, pField) = GetClampedFloat(pField, "actor field %s clamped from %g to 1\n",
	                                             "actor field %s clamped from %g to 0\n");
}

// 005B09E0  game/vehicle_fields.cpp:501 (14025D7F0)
void VehicleScr_Clamp_0_1(gentity_t *pSelf, const vehicle_fields_s *pField)
{
	vehicle_t *vehicle = pSelf->vehicle;
	*FieldFloat(vehicle, pField) = GetClampedFloat(pField, "vehicle field %s clamped from %g to 1\n",
	                                               "vehicle field %s clamped from %g to 0\n");
}

// 00873EB0  game/actor_fields.cpp:366 (140534B70)
void ActorScr_SetSpecies(actor_t *pSelf, const actor_fields_s *)
{
	StoreActor *self = reinterpret_cast<StoreActor *>(pSelf);
	const unsigned int name = Scr_GetConstString(SCRIPTINSTANCE_SERVER, 0);
	for (int species = 0; species < NUM_AI_SPECIES; ++species)
	{
		if (name == *g_AISpeciesNames[species])
		{
			self->species = species;
			self->ent->s.lerp.u.actorSpecies.species = species & 0xFF;
			if (self->ent->s.lerp.u.actorSpecies.species == AI_SPECIES_DOG)
				self->ent->flags |= FL_800;
			G_DObjUpdate(self->ent);
			return;
		}
	}
	SCR_ERROR(va("unknown type '%s', should be human, dog, bigdog, zombie, zombie_dog\n", SL_ConvertToString(name)));
}

// 00874700  game/actor_fields.cpp:733 (140535190)
void ActorScr_SetCombatMode(actor_t *pSelf, const actor_fields_s *)
{
	StoreActor *self = reinterpret_cast<StoreActor *>(pSelf);
	const unsigned int mode = Scr_GetConstString(SCRIPTINSTANCE_SERVER, 0);
	if (mode == scr_const.cover)
		self->combatMode = AI_COMBAT_COVER;
	else if (mode == scr_const.no_cover)
		self->combatMode = AI_COMBAT_NO_COVER;
	else if (mode == scr_const.only_cover)
		self->combatMode = AI_COMBAT_COVER_ONLY;
	else if (mode == scr_const.ambush)
		self->combatMode = AI_COMBAT_AMBUSH;
	else if (mode == scr_const.ambush_nodes_only)
		self->combatMode = AI_COMBAT_AMBUSH_NODES_ONLY;
	else if (mode == scr_const.exposed_nodes_only)
		self->combatMode = AI_COMBAT_EXPOSED_NODES_ONLY;
	else if (mode == scr_const.any_exposed_nodes_only)
		self->combatMode = AI_COMBAT_ANY_EXPOSED_NODES_ONLY;
	else
		SCR_ERROR(va("unknown combat mode '%s', should be cover, no_cover, ambush_nodes_only, ambush, exposed_nodes_only "
		             "or any_exposed_nodes_only\n",
		             SL_ConvertToString(mode)));
	self->doingAmbush = self->combatMode == AI_COMBAT_AMBUSH || self->combatMode == AI_COMBAT_AMBUSH_NODES_ONLY;
}
#endif
