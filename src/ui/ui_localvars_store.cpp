// ui/ui_localvars.cpp, Store build: the menus' own variables, a hash table of 256. Each comment gives the server's
// address and the Store MP's.
#define T6_SOURCE "ui/ui_localvars.cpp"
#ifdef T6_STORE
#include "universal/q_shared.h"
#include "ui/ui_shared.h"
#include "universal/com_memory.h"

// 0070E460  ui/ui_localvars.cpp:57 (1403F9930): where that name is, or the free entry for it. With none free it is the
// one the search began with, another variable's.
bool UILocalVar_FindLocation(UILocalVarContext *context, const char *name, unsigned int *hash)
{
	unsigned int sum = 0;
	for (int i = 0; name[i]; ++i)
		sum += (i + 119) * name[i];
	const unsigned int start = ((sum >> 8) + sum) & 0xFF;
	unsigned int i = start;
	do
	{
		if (!context->table[i].name)
			break;
		if (!I_strcmp(context->table[i].name, name))
		{
			*hash = i;
			return true;
		}
		i = (i + 1) & 0xFF;
	} while (i != start);
	*hash = i;
	return false;
}

// 0070E540  ui/ui_localvars.cpp:93 (1403F99F0)
const UILocalVar *UILocalVar_FindOrCreate(UILocalVarContext *context, const char *name)
{
	unsigned int hash;
	const bool found = UILocalVar_FindLocation(context, name, &hash);
	UILocalVar *var = &context->table[hash];
	if (found)
		return var;
	var->name = CopyString(name);
	var->type = UILOCALVAR_INT;
	var->u.integer = 0;
	return var;
}

// 0070E8B0  ui/ui_localvars.cpp:223 (1403F9A90)
void UILocalVar_SetString(const UILocalVar *var, const char *s)
{
	UILocalVar *v = const_cast<UILocalVar *>(var);
	if (v->type == UILOCALVAR_STRING)
		FreeString(v->u.string);
	v->type = UILOCALVAR_STRING;
	v->u.string = CopyString(s);
}
#endif
