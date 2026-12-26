// Script function tests run both implementations with their own VM, level and entity array.
// Capture argument order, returned values and the first error, including its parameter number.
#pragma once
#include "game/g_script.h"
#include <csetjmp>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#define MS __attribute__((ms_abi))

scrMemTreePub_t scrMemTreePub;
level_locals_t level;
gentity_t g_entities[MAX_GENTITIES];
scrVarPub_t gScrVarPub[SCRIPT_INSTANCE_MAX];
scrVmPub_t gScrVmPub[SCRIPT_INSTANCE_MAX];

struct ScriptArgs
{
	int integers[8];
	int teams[8];
	unsigned strings[8];
	float numbers[8];
	vec3_t vector;
	scr_entref_t entity;
	unsigned count;
};
struct ScriptResult
{
	unsigned long long reads;
	VariableValue values[8];
	unsigned count;
	int depth;
	bool terminal;
	int parameter;
	int error;
	char message[192];
};
static ScriptArgs args;
static ScriptResult result;
static jmp_buf onError;

static void ReadArgument(scriptInstance_t inst, unsigned index, unsigned kind)
{
	result.reads = result.reads * 257 + 128 * inst + index * 8 + kind;
}
int Scr_GetInt(scriptInstance_t inst, unsigned index)
{
	ReadArgument(inst, index, 1);
	return args.integers[index];
}
float Scr_GetFloat(scriptInstance_t inst, unsigned index)
{
	ReadArgument(inst, index, 2);
	return args.numbers[index];
}
void Scr_GetVector(scriptInstance_t inst, unsigned index, vec3_t &vector)
{
	ReadArgument(inst, index, 3);
	vector = args.vector;
}
int Scr_GetTeam(scriptInstance_t inst, unsigned index)
{
	ReadArgument(inst, index, 4);
	return args.teams[index];
}
scr_entref_t Scr_GetEntityRef(scriptInstance_t inst, unsigned index)
{
	ReadArgument(inst, index, 5);
	return args.entity;
}
unsigned int Scr_GetConstString(scriptInstance_t inst, unsigned index)
{
	ReadArgument(inst, index, 7);
	return args.strings[index];
}
void Scr_ClearOutParams(scriptInstance_t inst)
{
	ReadArgument(inst, 0, 6);
}
void Scr_AddInt(scriptInstance_t inst, int value)
{
	Scr_ClearOutParams(inst);
	auto &vm = gScrVmPub[inst];
	++vm.inparamcount;
	++vm.top;
	vm.top->type = VAR_INTEGER;
	vm.top->u.intValue = value;
}
char *va(const char *format, ...)
{
	static char buffer[192];
	va_list ap;
	va_start(ap, format);
	vsnprintf(buffer, sizeof(buffer), format, ap);
	va_end(ap);
	return buffer;
}
void Scr_SetErrorMessage(scriptInstance_t inst, const char *message)
{
	snprintf(result.message, sizeof(result.message), "%d %s", inst, message);
}
void Scr_ErrorInternal(scriptInstance_t inst)
{
	result.error = 1 + inst;
	longjmp(onError, 1);
}

extern "C" MS int Integer(scriptInstance_t inst, unsigned i) { return Scr_GetInt(inst, i); }
extern "C" MS float Number(scriptInstance_t inst, unsigned i) { return Scr_GetFloat(inst, i); }
extern "C" MS void Vector(scriptInstance_t inst, unsigned i, vec3_t &v) { Scr_GetVector(inst, i, v); }
extern "C" MS int Team(scriptInstance_t inst, unsigned i) { return Scr_GetTeam(inst, i); }
extern "C" MS scr_entref_t Reference(scriptInstance_t inst, unsigned i) { return Scr_GetEntityRef(inst, i); }
extern "C" MS unsigned String(scriptInstance_t inst, unsigned i) { return Scr_GetConstString(inst, i); }
extern "C" MS void Clear(scriptInstance_t inst) { Scr_ClearOutParams(inst); }
extern "C" MS void Message(scriptInstance_t inst, const char *text) { Scr_SetErrorMessage(inst, text); }
extern "C" MS void Error(scriptInstance_t inst) { Scr_ErrorInternal(inst); }

struct ScriptContext
{
	level_locals_t *game;
	gentity_t *entities;
	scrVmPub_t *vm;
	scrVarPub_t *vars;
};

static ScriptContext Context(unsigned char *image, const unsigned *offsets)
{
	if (!image)
		return {&level, g_entities, gScrVmPub, gScrVarPub};
	return {reinterpret_cast<level_locals_t *>(image + offsets[0]), reinterpret_cast<gentity_t *>(image + offsets[1]),
	        reinterpret_cast<scrVmPub_t *>(image + offsets[2]), reinterpret_cast<scrVarPub_t *>(image + offsets[3])};
}

template<typename... Params>
static void RunScript(ScriptContext context, void (*method)(Params...), unsigned char *original, Params... params)
{
	result = {};
	auto &vm = *context.vm;
	vm.top = vm.stack;
	vm.maxstack = vm.stack + 2047;
	vm.inparamcount = 0;
	vm.outparamcount = args.count;
	vm.terminal_error = true;
	context.vars->error_index = 0;
	memset(vm.stack + 1, 0, sizeof(result.values));
	if (!setjmp(onError))
	{
		if (original)
			reinterpret_cast<void (MS *)(Params...)>(original)(params...);
		else
			method(params...);
	}
	result.parameter = context.vars->error_index;
	result.terminal = vm.terminal_error;
	result.count = vm.inparamcount;
	result.depth = static_cast<int>(vm.top - vm.stack);
	memcpy(result.values, vm.stack + 1, sizeof(result.values));
}
