// cgame_mp/cg_animscripted_mp.cpp, Store build: the client's own entities linked to others. Each comment gives the server's address and line
// and the Store MP's address.
#ifdef T6_STORE
#include "cgame/cg_script_store.h"
#include "clientscript/cscr_internal_store.h"

void CG_FakeEntityLink(LocalClientNum_t localClientNum, centity_t *cent, int parentEntNum, int tagName);
enum { LINK_INFO_SIZE = 0x48 };

// 0041C700  cgame_mp/cg_animscripted_mp.cpp:287 (1400BE770; MT_Free inlined). The server's takes only the entity and lets go
// of a parent that is gone; the Store's is told the parent, ENTITYNUM_NONE for none.
void CG_UpdateFakeEntityLink(LocalClientNum_t localClientNum, centity_t *cent, int parentEntNum, int tagName)
{
	if (parentEntNum != ENTITYNUM_NONE)
	{
		CG_FakeEntityLink(localClientNum, cent, parentEntNum, tagName);
		return;
	}
	if (cent->linkInfo)
	{
		MT_FreeIndex(static_cast<unsigned int>(reinterpret_cast<RefVector *>(cent->linkInfo) - store_memTreeNodes), LINK_INFO_SIZE);
		cent->linkInfo = nullptr;
	}
}
#endif
