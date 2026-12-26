// verify_cscr_variable_keys.py. Use a real 32-bit child id and model VM pushes at Scr_AddArray.
// Capture the order, reference and error side effects as well as each decoded key.
#include "clientscript/cscr_array_store.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

#define MS __attribute__((ms_abi))

scrVarGlob_t gScrVarGlob[SCRIPT_INSTANCE_MAX];
scrVarPub_t gScrVarPub[SCRIPT_INSTANCE_MAX];
scrVmPub_t gScrVmPub[SCRIPT_INSTANCE_MAX];
scrMemTreePub_t scrMemTreePub;
const char *var_typename[16]{};

namespace
{
constexpr unsigned int ids[] = {12, 66000, 31};
constexpr unsigned int parent = 7;
ChildVariableValue entries[66001];
ObjectVariableChildren children[8];
alignas(8) char pool[24 * 32];
scrVmPub_t *vm;
unsigned int found;
struct Result
{
	unsigned int returned, lookup, object, key, refType, refValue, clears, makes, adds, top, count;
	unsigned int stringRefs, errorIndex, errors, terminal;
	VariableValue values[4], stack[5];
	char message[80];
};
Result *out;
}  // namespace

unsigned int FindVariable(scriptInstance_t inst, unsigned int parentId, unsigned int name)
{
	out->lookup = inst + 1;
	out->object = parentId;
	out->key = name;
	return found;
}
void Scr_ClearOutParams(scriptInstance_t inst)
{
	++out->clears;
	vm[inst].outparamcount = 0;
}
void AddRefToValue(scriptInstance_t inst, int type, unsigned int value)
{
	out->refType = type;
	out->refValue = value;
}
void Scr_AddInt(scriptInstance_t inst, int value)
{
	Scr_ClearOutParams(inst);
	++vm[inst].inparamcount;
	auto *top = ++vm[inst].top;
	top->type = VAR_INTEGER;
	top->u.intValue = value;
}
void Scr_AddConstString(scriptInstance_t inst, unsigned int value)
{
	Scr_AddInt(inst, value);
	vm[inst].top->type = VAR_STRING;
	SL_AddRefToString(value);
}
void Scr_MakeArray(scriptInstance_t inst) { ++out->makes; }
void Scr_AddArray(scriptInstance_t inst)
{
	auto &v = vm[inst];
	out->values[out->adds++] = *v.top;
	if (v.inparamcount)
	{
		--v.top;
		--v.inparamcount;
	}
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
extern "C" MS unsigned int FindHook(scriptInstance_t i, unsigned int p, unsigned int n) { return FindVariable(i, p, n); }
extern "C" MS void ClearHook(scriptInstance_t i) { Scr_ClearOutParams(i); }
extern "C" MS void RefHook(scriptInstance_t i, int type, unsigned int id) { AddRefToValue(i, type, id); }
extern "C" MS void MakeHook(scriptInstance_t i) { Scr_MakeArray(i); }
extern "C" MS void AddHook(scriptInstance_t i) { Scr_AddArray(i); }
extern "C" MS void MessageHook(scriptInstance_t i, const char *error) { Scr_SetErrorMessage(i, error); }
extern "C" MS void ErrorHook(scriptInstance_t i) { Scr_ErrorInternal(i); }
extern "C" MS char *FormatHook(const char *fmt, __UINTPTR_TYPE__ arg)
{
	return fmt[0] == '%' ? va(fmt, (const char *)arg) : va(fmt, (int)arg);
}

extern "C" void KeyRun(unsigned char *base, unsigned int *rva, int op, int instance, int selected,
                       int kind, int payload, unsigned int first, Result *result)
{
	out = result;
	scriptInstance_t inst = (scriptInstance_t)instance;
	auto &g = (base ? (scrVarGlob_t *)(base + rva[6]) : gScrVarGlob)[inst];
	auto &v = (base ? (scrVarPub_t *)(base + rva[7]) : gScrVarPub)[inst];
	vm = base ? (scrVmPub_t *)(base + rva[8]) : gScrVmPub;
	(base ? (scrMemTreePub_t *)(base + rva[9]) : &scrMemTreePub)->mt_buffer = pool;
	(base ? (const char **)(base + rva[10]) : var_typename)[VAR_FLOAT] = "float";
	std::memset(pool, 0, sizeof(pool));
	g.childVariableValue = entries;
	g.objectVariableChildren = children;
	v.error_index = 0;
	vm[inst].inparamcount = 0;
	vm[inst].outparamcount = 1;
	vm[inst].top = out->stack;
	vm[inst].maxstack = out->stack + 4;
	vm[inst].terminal_error = true;
	found = selected < 0 ? 0 : ids[selected];
	children[parent] = selected == -2 ? ObjectVariableChildren{} : ObjectVariableChildren{ids[0], ids[2]};
	const unsigned int names[] = {first, 0x800003, 0x7FFFFC};
	for (int i = 0; i < 3; ++i)
	{
		auto &entry = entries[ids[i]];
		entry.prevSibling = i == 0 ? 0 : ids[i - 1];
		entry.nextSibling = i == 2 ? 0 : ids[i + 1];
		entry.k = parent << 16 | names[i] >> 8;
		entry.name_lo = (unsigned char)names[i];
	}
	VariableValue input{};
	input.type = kind;
	input.u.intValue = payload;
	if (base)
	{
		void *fn = base + rva[op];
		if (op == 0)
			out->returned = ((unsigned int(MS *)(scriptInstance_t, unsigned int, VariableValue *))fn)(inst, parent, &input);
		else if (op == 3 || op == 5)
			((void(MS *)(scriptInstance_t, unsigned int, VariableValue *))fn)(inst, parent, &input);
		else
			((void(MS *)(scriptInstance_t, unsigned int))fn)(inst, parent);
	}
	else
	{
		switch (op)
		{
		case 0: out->returned = Scr_FindArrayIndex2(inst, parent, &input); break;
		case 1: Scr_AddArrayKeys(inst, parent); break;
		case 2: Scr_AddFirstArrayKey(inst, parent); break;
		case 3: Scr_AddNextArrayKey(inst, parent, &input); break;
		case 4: Scr_AddLastArrayKey(inst, parent); break;
		case 5: Scr_AddPrevArrayKey(inst, parent, &input); break;
		}
	}
	out->stringRefs = ((RefString *)(pool + 24 * 11))->u.data;
	out->top = vm[inst].top - out->stack;
	out->count = vm[inst].inparamcount;
	out->errorIndex = v.error_index;
	out->terminal = vm[inst].terminal_error;
}
