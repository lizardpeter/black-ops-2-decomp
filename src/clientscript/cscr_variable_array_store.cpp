// clientscript/cscr_variable.cpp: materialize the array held by a variable, Store release.
#define T6_SOURCE "clientscript/cscr_variable.cpp"
#ifdef T6_STORE
#include "clientscript/cscr_threads_store.h"

// 0083BF50  clientscript/cscr_variable.cpp:3156 (14050D750)
unsigned int GetArray(scriptInstance_t inst, unsigned int id)
{
	ChildVariableValue *entry = &gScrVarGlob[inst].childVariableValue[id];
	if (entry->type == VAR_UNDEFINED)
	{
		unsigned int arrayId;
		entry->type = VAR_POINTER;
		ObjectVariableValue *array = AllocVariable(inst, arrayId);
		array->u.f.prev = array->u.f.next = 0;
		array->w.typeAndData = VAR_ARRAY;
		entry->u.value = arrayId;
	}
	return entry->u.value;
}
#endif
