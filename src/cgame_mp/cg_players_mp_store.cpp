// cgame_mp/cg_players_mp.cpp, Store build: the other players. Each comment gives the server's address and line
// and the Store MP's address.
#ifdef T6_STORE
#include "cgame/cg_script_store.h"

bool BG_WeaponHasPerk(Weapon weapon, unsigned int perkIndex);  // bg_perks.cpp

// 0047E010  cgame_mp/cg_players_mp.cpp:2316 (14011F540): the player's own perks, or those of the weapon he is seen with
bool CG_ClientHasPerk(LocalClientNum_t localClientNum, ClientNum_t clientNum, unsigned int perkIndex)
{
	const clientInfo_t &ci = cgArray->bgs.clientinfo[clientNum];
	if (ci.infoValid && ci.perks[static_cast<int>(perkIndex) >> 5] >> (perkIndex & 31) & 1)
		return true;
	const centity_t *cent = CG_GetEntity(localClientNum, clientNum);
	if (cent->packed_bits[0] & NEXT_VALID)
		return BG_WeaponHasPerk(cent->nextState.weapon, perkIndex);
	return false;
}
#endif
