#ifdef T6_STORE
#include "win32/win_gdk.h"

// Transfer ownership of the newly returned GDK user handle.
extern "C" void **BdSetGdkAuthUser(void **slot, void *user)
{
	// B0933: even a replacement with the same handle closes the old one.
	if (*slot)
		GdkUserCloseHandle(*slot);
	*slot = user;
	return slot;
}
#endif
