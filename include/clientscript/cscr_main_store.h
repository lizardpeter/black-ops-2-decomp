// clientscript/cscr_main.cpp, Store script field access. Values from the server's fieldtype_t.
#pragma once
#ifdef T6_STORE
#include "clientscript/cscr_vm.h"

enum fieldtype_t : int
{
	F_INT = 0,
	F_SHORT = 1,
	F_BYTE = 2,
	F_FLOAT = 3,
	F_LSTRING = 4,
	F_STRING = 5,
	F_VECTOR = 6,
	F_VECTORHACK = 15,
	F_XMODEL = 18,
	F_BITFLAG = 19,
	F_FX = 20,
};

// Only the name at the head of the effect definition is read here.
struct FxEffectDef
{
	const char *name;
};
static_assert(__builtin_offsetof(FxEffectDef, name) == 0, "FxEffectDef.name");

void Scr_GetGenericField(scriptInstance_t inst, unsigned char *b, fieldtype_t type, int ofs, unsigned int whichbits);
void Scr_SetGenericField(scriptInstance_t inst, unsigned char *b, fieldtype_t type, int ofs, unsigned int whichbits);
#endif
