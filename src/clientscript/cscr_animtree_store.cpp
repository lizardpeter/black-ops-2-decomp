// clientscript/cscr_animtree.cpp, Store build: the animations scripts name. Each comment gives the server's address and the
// Store MP's.
#define T6_SOURCE "clientscript/cscr_animtree.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_internal_store.h"

unsigned int Scr_UsingTreeInternal(scriptInstance_t inst, const char *filename, unsigned int *index, int user);
void Scr_EmitAnimationInternal(scriptInstance_t inst, unsigned char *pos, unsigned int animName, unsigned int names);

// 0081E480  clientscript/cscr_animtree.cpp:1760 (140504380): asks for an animation of a tree by name; where it is kept is
// filled in once the tree is loaded. The Store calls it only for the server's.
void Scr_FindAnim(scriptInstance_t inst, const char *filename, const char *animName, scr_anim_s *anim, int user)
{
	unsigned int index = inst;  // its home on the stack, where the register's argument was
	unsigned int name = SL_GetLowercaseStringOfSize(animName, 0, static_cast<unsigned int>(strlen(animName)) + 1);
	unsigned int names = Scr_UsingTreeInternal(SCRIPTINSTANCE_SERVER, filename, &index, user);
	Scr_EmitAnimationInternal(SCRIPTINSTANCE_SERVER, reinterpret_cast<unsigned char *>(anim), name, names);
	SL_RemoveRefToString(name);
}
#endif
