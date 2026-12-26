// verify_cscr_main.py. Compare field bytes, stack writes and the arguments to the typed VM helpers.
#include "clientscript/cscr_main_store.h"
#include "clientscript/cscr_stringlist.h"
#include "universal/q_shared.h"
#include "xanim/xmodel_store.h"

#include <cstring>

#define MS __attribute__((ms_abi))

scrVmPub_t gScrVmPub[SCRIPT_INSTANCE_MAX];

namespace
{
struct Result
{
	unsigned int top, in, out, reads, index, reader, setter, clears, stringId;
	VariableValue stack[4];
	vec3_t vector;
	char text[32];
	unsigned char bytes[40];
};
Result *out;
scrVmPub_t *vm;
int argument;

void Read(scriptInstance_t inst, unsigned int index)
{
	++out->reads;
	out->reader = inst;
	out->index = index;
}
}  // namespace

int Scr_GetInt(scriptInstance_t inst, unsigned int index)
{
	Read(inst, index);
	return argument;
}
float Scr_GetFloat(scriptInstance_t inst, unsigned int index)
{
	Read(inst, index);
	return -3.25f;
}
unsigned int Scr_GetConstString(scriptInstance_t inst, unsigned int index)
{
	Read(inst, index);
	return 0x4321;
}
void Scr_GetVector(scriptInstance_t inst, unsigned int index, vec3_t &value)
{
	Read(inst, index);
	value.x = 0.25f;
	value.y = -1.5f;
	value.z = 16;
}
void Scr_SetString(unsigned short *to, unsigned int from)
{
	out->setter = from + 1;
	*to = (unsigned short)from;
}
void Scr_ClearOutParams(scriptInstance_t inst)
{
	++out->clears;
	vm[inst].top -= vm[inst].outparamcount;
	vm[inst].outparamcount = 0;
}
static VariableValue *Push(scriptInstance_t inst, int type)
{
	Scr_ClearOutParams(inst);
	++vm[inst].inparamcount;
	VariableValue *v = ++vm[inst].top;
	v->type = type;
	return v;
}
void Scr_AddInt(scriptInstance_t inst, int value)
{
	Push(inst, VAR_INTEGER)->u.intValue = value;
}
void Scr_AddConstString(scriptInstance_t inst, unsigned int value)
{
	Push(inst, VAR_STRING)->u.stringValue = value;
}
unsigned int SL_GetStringOfSize(const char *text, unsigned int user, unsigned int len)
{
	std::memcpy(out->text, text, len);
	out->stringId = 0x5678 + user + len;
	return out->stringId;
}
void Scr_AddString(scriptInstance_t inst, const char *value)
{
	Push(inst, VAR_STRING)->u.stringValue = SL_GetStringOfSize(value, 0, std::strlen(value) + 1);
}
void Scr_AddVector(scriptInstance_t inst, const vec3_t &value)
{
	Push(inst, VAR_VECTOR)->u.pointerValue = 934;
	out->vector = value;
}

extern "C" MS int IntHook(scriptInstance_t i, unsigned int n) { return Scr_GetInt(i, n); }
extern "C" MS float FloatHook(scriptInstance_t i, unsigned int n) { return Scr_GetFloat(i, n); }
extern "C" MS unsigned int ConstHook(scriptInstance_t i, unsigned int n) { return Scr_GetConstString(i, n); }
extern "C" MS void VectorHook(scriptInstance_t i, unsigned int n, vec3_t &v) { Scr_GetVector(i, n, v); }
extern "C" MS void SetHook(unsigned short *to, unsigned int id) { Scr_SetString(to, id); }
extern "C" MS void ClearHook(scriptInstance_t i) { Scr_ClearOutParams(i); }
extern "C" MS void AddIntHook(scriptInstance_t i, int value) { Scr_AddInt(i, value); }
extern "C" MS void AddConstHook(scriptInstance_t i, unsigned int id) { Scr_AddConstString(i, id); }
extern "C" MS void AddStringHook(scriptInstance_t i, const char *value) { Scr_AddString(i, value); }
extern "C" MS void AddVectorHook(scriptInstance_t i, const vec3_t &v) { Scr_AddVector(i, v); }
extern "C" MS unsigned int InternHook(const char *s, unsigned int u, unsigned int len)
{
	return SL_GetStringOfSize(s, u, len);
}

extern "C" void FieldRun(void *fn, scrVmPub_t *pub, int op, int instance, int kind, int mode, Result *result)
{
	static XModel model{};
	static FxEffectDef effect{"fx/field"};
	model.name = "model/field";
	out = result;
	vm = pub ? pub : gScrVmPub;
	auto inst = (scriptInstance_t)instance;
	auto type = (fieldtype_t)kind;
	scrVmPub_t &state = vm[inst];
	state.top = out->stack + 1;
	state.maxstack = out->stack + 3;
	state.top->type = mode == 1 ? VAR_UNDEFINED : VAR_INTEGER;
	state.inparamcount = 0;
	state.outparamcount = mode == 2 ? 0 : 1;
	argument = mode == 1 ? 0 : 0x1234C39A;
	const unsigned int mask = mode == 1 ? 0x100 : 0x10004;
	const int ofs = 8;
	alignas(8) unsigned char bytes[40];
	std::memset(bytes, 0xCE, sizeof(bytes));
	if (!op)
	{
		if (type == F_XMODEL)
			*(XModel **)(bytes + ofs) = mode ? nullptr : &model;
		else if (type == F_FX)
			*(FxEffectDef **)(bytes + ofs) = mode ? nullptr : &effect;
		else if (type == F_LSTRING)
			*(const char **)(bytes + ofs) = "field text";
		else if (type == F_STRING && mode)
			*(unsigned short *)(bytes + ofs) = 0;
		else if (type == F_VECTOR || type == F_VECTORHACK || type == F_FLOAT)
		{
			auto &v = *(vec3_t *)(bytes + ofs);
			v.x = 1.5f;
			v.y = 2;
			v.z = -4;
		}
	}
	if (fn)
		((void(MS *)(scriptInstance_t, unsigned char *, fieldtype_t, int, unsigned int))fn)(inst, bytes, type, ofs, mask);
	else if (op)
		Scr_SetGenericField(inst, bytes, type, ofs, mask);
	else
		Scr_GetGenericField(inst, bytes, type, ofs, mask);
	out->top = state.top - out->stack;
	out->in = state.inparamcount;
	out->out = state.outparamcount;
	std::memcpy(out->bytes, bytes, sizeof(bytes));
}
