// CG_SoundGetUseCount and the inlined sound entity checks shared by play and update commands.
#pragma once
#ifdef T6_STORE
#include "sound/snd_playback_store.h"
#include "cgame/cg_sound_spatial_store.h"
#include "client/client.h"

#ifdef T6_STORE_SP
// Client flags are still the first word in Campaign, but 1404F6C66 uses a 24-byte stride.
struct clientUIActive_sp_t
{
	int flags;
	unsigned char unknown4[0x18 - 4];
};
static_assert(sizeof(clientUIActive_sp_t) == 0x18, "Campaign client UI state");
extern bitarray<512> cg_fakeEntitiesInuseBitArray_sp[1];
#else
static_assert(__builtin_offsetof(centity_t, nextState.lerp.useCount) == 0x26C, "sound entity use count");
#endif

// CG_SoundGetUseCount (004B67D0) is inlined, and in Campaign so is CG_SoundEntInUse (004B8620).
inline bool SoundEntityIsCurrent(SndEntHandle ent)
{
	const int index = ent.handle & 0xFFF;
	if ((ent.handle & (1 << 19)) || index == 0xFFF)
		return false;
	const auto client = static_cast<LocalClientNum_t>((ent.handle >> 17) & 3);
#ifdef T6_STORE_SP
	const auto *clients = reinterpret_cast<const clientUIActive_sp_t *>(clientUIActives);
	if (!(clients[client].flags & 0x20))
		return false;
	const centity_sp_t &cent = cg_entitiesArray_sp[client][index];
	// B0751: as in MP, the first fake entity skips the allocation check.
	if (index > MAX_GENTITIES &&
	    ((cent.packed_bits[1] & 1) || !cg_fakeEntitiesInuseBitArray_sp[client].testBit(index - MAX_GENTITIES)))
		return false;
	const int useCount = cent.useCount;
#else
	if (!(clientUIActives[client].flags & 0x20) || !CG_SoundEntInUse(ent))
		return false;
	const int useCount = CG_GetEntity(client, index)->nextState.lerp.useCount;
#endif
	return ((useCount ^ (ent.handle >> 12)) & 0x1F) == 0;
}

#endif
