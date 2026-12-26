// verify_cscr_vm_dvars.py. Resolve one synthetic dvar by hash or script string, then compare the
// result bits and the reference, conversion and error calls. Native input uses the Windows ABI.
#include "clientscript/cscr_internal_store.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#define MS __attribute__((ms_abi))

scrVmPub_t gScrVmPub[SCRIPT_INSTANCE_MAX];
scrMemTreePub_t scrMemTreePub;
const char *var_typename[16]{};

int Scr_IsTrue(scriptInstance_t inst, VariableValue *value);
void Scr_GetDvarInt(scriptInstance_t inst, VariableValue *value);
void Scr_GetDvarFloat(scriptInstance_t inst, VariableValue *value);
void Scr_GetDvarColorRed(scriptInstance_t inst, VariableValue *value);
void Scr_GetDvarColorGreen(scriptInstance_t inst, VariableValue *value);
void Scr_GetDvarColorBlue(scriptInstance_t inst, VariableValue *value);
void Scr_GetDvarColorAlpha(scriptInstance_t inst, VariableValue *value);

namespace
{
struct Result
{
	VariableValue value;
	unsigned int truth, hash, byName, format, parsed, dropType, dropId, errors, terminal;
	char message[80];
};
Result *out;
dvar_t item;
char pool[128];
}  // namespace

dvar_t *Dvar_FindMalleableVar(long hash)
{
	out->hash = hash;
	return item.type ? &item : nullptr;
}
dvar_t *Dvar_FindMalleableVar(const char *name)
{
	out->byName = !std::strcmp(name, "sample") ? 1 : 2;
	return item.type ? &item : nullptr;
}
const char *Dvar_ValueToString(const dvar_t *dvar, DvarValue value)
{
	out->format = dvar == &item && !std::memcmp(&value, &item.current, sizeof(value)) ? 1 : 2;
	return " -17.125";
}
void Dvar_StringToColor(const char *text, unsigned char *color)
{
	out->parsed = !std::strcmp(text, "42.875");
	color[0] = 34;
	color[1] = 68;
	color[2] = 102;
	color[3] = 136;
}
void RemoveRefToValue(scriptInstance_t inst, int type, unsigned int value)
{
	out->dropType = type;
	out->dropId = value;
}
void Scr_SetErrorMessage(scriptInstance_t inst, const char *error) { std::strcpy(out->message, error); }
void Scr_ErrorInternal(scriptInstance_t inst) { ++out->errors; }
char *va(const char *format, ...)
{
	static char msg[80];
	va_list ap;
	va_start(ap, format);
	std::vsnprintf(msg, sizeof(msg), format, ap);
	va_end(ap);
	return msg;
}

extern "C" MS dvar_t *HashHook(int hash) { return Dvar_FindMalleableVar((long)hash); }
extern "C" MS dvar_t *NameHook(const char *name) { return Dvar_FindMalleableVar(name); }
extern "C" MS const char *TextHook(const dvar_t *d, const DvarValue *value) { return Dvar_ValueToString(d, *value); }
extern "C" MS void ColorHook(const char *text, unsigned char *color) { Dvar_StringToColor(text, color); }
extern "C" MS void DropHook(scriptInstance_t i, int type, unsigned int id) { RemoveRefToValue(i, type, id); }
extern "C" MS void MessageHook(scriptInstance_t i, const char *error) { Scr_SetErrorMessage(i, error); }
extern "C" MS void ErrorHook(scriptInstance_t i) { Scr_ErrorInternal(i); }
extern "C" MS char *FormatHook(const char *fmt, const char *name) { return va(fmt, name); }
extern "C" MS int AtoiHook(const char *s) { return std::atoi(s); }
extern "C" MS double AtofHook(const char *s) { return std::atof(s); }

extern "C" void DvarRun(unsigned char *base, unsigned int *rva, int op, int instance, int kind,
                        unsigned int payload, int type, Result *result)
{
	out = result;
	item = {};
	item.type = (dvarType_t)type;
	switch (type)
	{
	case DVAR_TYPE_INT:
	case DVAR_TYPE_ENUM: item.current.integer = -73; break;
	case DVAR_TYPE_FLOAT: item.current.value = -7.75f; break;
	case DVAR_TYPE_BOOL: item.current.enabled = true; break;
	case DVAR_TYPE_COLOR: item.current.unsignedInt = 0xFE810400; break;
	default: item.current.string = "42.875"; break;
	}
	std::strcpy(pool + 2 * 24 + 4, "sample");
	scriptInstance_t inst = (scriptInstance_t)instance;
	(base ? (scrMemTreePub_t *)(base + rva[7]) : &scrMemTreePub)->mt_buffer = pool;
	auto &vm = (base ? (scrVmPub_t *)(base + rva[8]) : gScrVmPub)[inst];
	vm.terminal_error = true;
	(base ? (const char **)(base + rva[9]) : var_typename)[kind] = "testtype";
	out->value.type = kind;
	out->value.u.pointerValue = payload;
	if (!op)
	{
		using Test = int(MS *)(scriptInstance_t, VariableValue *);
		out->truth = base ? ((Test)(base + rva[op]))(inst, &out->value) : Scr_IsTrue(inst, &out->value);
	}
	else if (base)
		((void(MS *)(scriptInstance_t, VariableValue *))(base + rva[op]))(inst, &out->value);
	else
	{
		void (*functions[])(scriptInstance_t, VariableValue *) = {
			Scr_GetDvarInt, Scr_GetDvarFloat, Scr_GetDvarColorRed, Scr_GetDvarColorGreen,
			Scr_GetDvarColorBlue, Scr_GetDvarColorAlpha};
		functions[op - 1](inst, &out->value);
	}
	out->terminal = vm.terminal_error;
}
