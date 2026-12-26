#pragma once
// Shared input hooks for slider and choice replays, compiled into separate probe libraries.
#include "ui/ui_item_input_store.h"
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#define MS __attribute__((ms_abi))
ClientGameState clientGameStates[MAX_LOCAL_CLIENTS];
namespace
{
struct State
{
	UiContext dc;
	itemDef_s item;
	textDef_s text;
	focusItemDef_s focus;
	multiDef_s multi;
	editFieldDef_s edit;
	float thumb;
	rectDef_s hitRect;
	enumDvarDef_s enumeration;
	dvar_t var, domain;
	const char *value;
	int inside, exists, hasDomain, index, result, used;
	char formatted[64], written[64];
	struct Call
	{
		int op, arg, extra;
	} calls[16];
};
State s, expected;

int MS Contains(UIContextIndex_t index, const rectDef_s *rect, float x, float y)
{
	if (x != s.dc.cursor.x || y != s.dc.cursor.y)
		std::abort();
	s.hitRect = *rect;
	s.calls[s.used++] = {1, index, rect == &s.item.window.rect};
	return s.inside;
}
int MS Index(itemDef_s *item)
{
	s.calls[s.used++] = {2, item == &s.item, 0};
	return s.index;
}
dvar_t *MS Find(const char *name)
{
	bool domain = name == s.enumeration.enumDvarName;
	s.calls[s.used++] = {3, domain, name == s.item.dvar};
	return domain ? (s.hasDomain ? &s.domain : nullptr) : (s.exists ? &s.var : nullptr);
}
const char *MS Value(const dvar_t *var, const DvarValue *value)
{
	s.calls[s.used++] = {4, var == &s.var, value->integer};
	return s.value;
}
void MS Set(const dvar_t *dvar, const char *value, DvarSetSource source)
{
	s.calls[s.used++] = {5, dvar == &s.var, source};
	std::snprintf(s.written, sizeof(s.written), "%s", value);
}
const dvar_t *MS Register(const char *name, const char *value, unsigned flags)
{
	s.calls[s.used++] = {6, name == s.item.dvar, (int)flags};
	std::snprintf(s.written, sizeof(s.written), "%s", value);
	return &s.var;
}
const dvar_t *MS ByName(const char *name, const char *value, DvarSetSource source)
{
	s.calls[s.used++] = {7, name == s.item.dvar, source};
	std::snprintf(s.written, sizeof(s.written), "%s", value);
	return &s.var;
}
const char *MS Profile(const char *name, ControllerIndex_t controller)
{
	s.calls[s.used++] = {8, name == s.item.profileVar, controller};
	return s.value;
}
bool MS WriteProfile(const char *name, ControllerIndex_t controller, int index, const char *value)
{
	if (name != s.item.profileVar)
		std::abort();
	s.calls[s.used++] = {9, controller, index};
	std::snprintf(s.written, sizeof(s.written), "%s", value);
	return false;
}
char *MS Format(const char *fmt, ...)
{
	__builtin_ms_va_list ap;
	__builtin_ms_va_start(ap, fmt);
	if (!std::strcmp(fmt, "%g"))
		std::snprintf(s.formatted, sizeof(s.formatted), "%g", __builtin_va_arg(ap, double));
	else if (!std::strcmp(fmt, "%i"))
		std::snprintf(s.formatted, sizeof(s.formatted), "%i", __builtin_va_arg(ap, int));
	else
		std::abort();
	__builtin_ms_va_end(ap);
	return s.formatted;
}
int MS Integer(const char *value) { return std::atoi(value); }
double MS Number(const char *value) { return std::atof(value); }
}

int Rect_ContainsPoint(UIContextIndex_t i, const rectDef_s *r, float x, float y) { return Contains(i, r, x, y); }
int Item_DvarEnum_EnumIndex(itemDef_s *item) { return Index(item); }
dvar_t *Dvar_FindMalleableVar(const char *name) { return Find(name); }
const char *Dvar_ValueToString(const dvar_t *dvar, DvarValue value) { return Value(dvar, &value); }
void Dvar_SetFromStringFromSource(const dvar_t *d, const char *v, DvarSetSource source) { Set(d, v, source); }
const dvar_t *_Dvar_RegisterString(const char *n, const char *v, unsigned flags) { return Register(n, v, flags); }
const dvar_t *Dvar_SetFromStringByNameFromSource(const char *n, const char *v, DvarSetSource source, unsigned)
{
	return ByName(n, v, source);
}
const char *GamerProfile_GetVariableAsString(const char *n, ControllerIndex_t c) { return Profile(n, c); }
bool GamerProfile_SetVariableFromString_Internal(const char *n, ControllerIndex_t c, int i, const char *v)
{
	return WriteProfile(n, c, i, v);
}
char *va(const char *format, ...)
{
	va_list ap;
	va_start(ap, format);
	std::vsnprintf(s.formatted, sizeof(s.formatted), format, ap);
	va_end(ap);
	return s.formatted;
}

extern "C" void *ChoiceHook(int i)
{
	void *hooks[] = {(void *)Contains, (void *)Index, (void *)Find, (void *)Value, (void *)Set, (void *)Register,
	                 (void *)ByName, (void *)Profile, (void *)WriteProfile, (void *)Format, (void *)Integer, (void *)Number};
	return hooks[i];
}
