// bgame/bg_clientfields.cpp: the Store combines the version checks and allocation in one registration entry.
#ifdef T6_STORE
#include <string.h>

#include "bgame/bg_animation_store.h"
#include "bgame/bg_clientfields_store.h"
#include "clientscript/cscr_internal_store.h"

void *Hunk_AllocAlign(int size, int alignment);

// 0040F160  BG_RegisterClientFieldInternal, bgame/bg_clientfields.cpp:562 (1400B2BE0)
clientField_t *BG_RegisterClientField(int system, const char *name, int version, unsigned numBits, unsigned fieldType,
                                      unsigned long long callback, int splitscreenHostOnly, int callbacksForZero)
{
	const unsigned magnitude = version < 0 ? 0u - static_cast<unsigned>(version) : static_cast<unsigned>(version);
	if (bgs->clientFields->bRegistrationFinished == 1)
	{
		Com_Error(ERR_DROP, "Attempt to register Client Field %s post finalization of Client Field registration period failed.",
		          name);
		return nullptr;
	}

	clientField_s *field = BG_GetClientField(system, name);
	if (field && !bgs->clientFieldAPI.AllowVersionReRegistration())
	{
		Com_Error(ERR_DROP,
		          "Attempt to register ClientField %s failed.  Client Field set '%s' either already contains a field "
		          "called %s, or a hash collision has occurred.",
		          name, BG_GetClientFieldSetName(system), name);
		return nullptr;
	}
	if (!bgs->clientFieldAPI.ServerVersionAllowsRegistration(magnitude))
		return nullptr;
	if (field && !bgs->clientFieldAPI.FieldVersionAllowsRegistration(field, magnitude))
		return nullptr;
	if (!numBits || numBits > 32)
		return nullptr;

	if (!field)
	{
		clientFieldSet_s &set = bgs->clientFields->clientFieldSets[system];
		// B1008: the Store raises the server's per-set limit from 128 to 160.
		if (set.numFields >= 160)
		{
			Com_Error(ERR_DROP, "Failed to alloc client field %s:%s - MAX_CLIENTFIELD_FIELDS_IN_SET exceeded.",
			          BG_GetClientFieldSetName(system), name);
			return nullptr;
		}
		field = static_cast<clientField_s *>(Hunk_AllocAlign(sizeof(clientField_s), 32));
		if (!field)
		{
			Com_Error(ERR_DROP, "Failed to alloc client field %s:%s", BG_GetClientFieldSetName(system), name);
			return nullptr;
		}
		set.pFields[set.numFields++] = field;
	}

	// B1009: re-registration overwrites the old name without releasing its retained string reference.
	memset(field, 0, sizeof(*field));
	field->nameHash = static_cast<unsigned short>(SL_GetString(name));
	field->fieldType = fieldType;
	field->scriptCallbackFunc = callback;
	field->bSplitscreenHostOnly = splitscreenHostOnly;
	field->bCallbacksFor0WhenNew = callbacksForZero;
	field->discardOnFinalize = version < 0;
	field->numBits = numBits;
	field->version = magnitude;
	if (bgs->clientFields->highestVersionUsed < magnitude)
		bgs->clientFields->highestVersionUsed = magnitude;
	return reinterpret_cast<clientField_t *>(field);
}
#endif
