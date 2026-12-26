// game_mp/g_scr_main_mp.cpp (Store builds): loadout checks for multiplayer script commands
#ifdef T6_STORE
#include "server/server.h"
#include "universal/dvar.h"

extern const dvar_t *tu12_validate_bonus_cards_on_server;
bool ItemRestricted(int clientNum, int itemIndex);
static_assert(__builtin_offsetof(client_t, bonusCardsActive) == 0x4C9B8, "client_t.bonusCardsActive");

// 1402E7B40. Without the TU12 check even a missing item (-1) passes, as in the earlier GScr_GetLoadoutPerks.
bool IsBonusCardItemActive(int clientNum, int itemIndex, int loadoutClass, int bonusCard)
{
	if (!tu12_validate_bonus_cards_on_server || !Dvar_GetBool(tu12_validate_bonus_cards_on_server))
		return itemIndex == -1 || !ItemRestricted(clientNum, itemIndex);

	return itemIndex != -1 && !ItemRestricted(clientNum, itemIndex) && loadoutClass < 10 && bonusCard < 8 &&
	       (svs.clients[clientNum].bonusCardsActive[loadoutClass] & (1 << bonusCard)) != 0;
}
#endif
