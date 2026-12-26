// verify_cscr_vm_execute.py. Keep the real entry and exit code on each side. Simulate the interpreter
// popping its own frame and replacing the arguments with one result.
#include "clientscript/cscr_vm_internal_store.h"

#include <cstring>

#define MS __attribute__((ms_abi))
scrVarGlob_t gScrVarGlob[SCRIPT_INSTANCE_MAX];
scrVarPub_t gScrVarPub[SCRIPT_INSTANCE_MAX];
scrVmPub_t gScrVmPub[SCRIPT_INSTANCE_MAX];
scrVmGlob_t gScrVmGlob[SCRIPT_INSTANCE_MAX];
function_stack_t gFs[SCRIPT_INSTANCE_MAX];
int gThreadCount[SCRIPT_INSTANCE_MAX], g_script_error_level[SCRIPT_INSTANCE_MAX];

namespace
{
VariableValue stack[16];
function_frame_t frames[32];
unsigned char code[16];
scrVmPub_t *vm;
function_stack_t *fs;
int *count;
struct Result
{
	unsigned int clears, allocated, killed, freed, drops, values[16], instance, classId, entity, client;
	unsigned int returned, start, errors, frameCount, threads, params, marker, frame, temp, in, out, top;
	int errorLevel, finalCount, finalThreads;
	function_stack_t run, saved;
	function_frame_t before[2], after[32];
	VariableValue valuesLeft[16];
	ObjectVariableValue objects[12];
	scrVarPub_t var;
	char message[80];
};
static_assert(sizeof(Result) <= 4096);
Result *out;
}  // namespace

int Sys_Milliseconds() { return 4321; }
extern "C" MS int TimeHook() { return Sys_Milliseconds(); }
ObjectVariableValue *AllocVariable(scriptInstance_t inst, unsigned int &id)
{
	id = 3 + out->allocated++;
	return &out->objects[id];
}
unsigned int Scr_GetEntityId(scriptInstance_t inst, int num, unsigned int cls, LocalClientNum_t client)
{
	out->entity = num;
	out->classId = cls;
	out->client = client;
	return 2;
}
void Scr_ClearOutParams(scriptInstance_t i)
{
	++out->clears;
	vm[i].top -= vm[i].outparamcount;
	vm[i].outparamcount = 0;
}
void RemoveRefToValue(scriptInstance_t i, int type, unsigned int value)
{
	out->values[out->drops++] = type;
	out->values[out->drops++] = value;
}
void Scr_KillThread(scriptInstance_t i, unsigned int id) { out->killed = id; }
void Scr_FreeThread(scriptInstance_t i, unsigned short id) { out->freed = id; }
void RuntimeError(scriptInstance_t i, unsigned char *pos, unsigned int index, const char *msg, const char *dialog)
{
	++out->errors;
	out->instance = i;
	out->marker = (pos == code && !dialog);  // index slot reused for source lookup
	std::strcpy(out->message, msg);
}
unsigned int VM_Execute(scriptInstance_t i)
{
	out->instance = i;
	out->run = fs[i];
	out->frameCount = vm[i].function_count;
	out->threads = count[i];
	out->params = vm[i].inparamcount;
	out->marker = fs[i].startTop->type;
	out->before[0] = vm[i].function_frame[-1];
	out->before[1] = vm[i].function_frame[0];
	fs[i].startTop[1] = {VAR_STRING, {842}};
	fs[i] = {};
	count[i] = 123;
	--vm[i].function_count;
	--vm[i].function_frame;
	return 233;
}
extern "C" MS ObjectVariableValue *AllocHook(scriptInstance_t i, unsigned int &id) { return AllocVariable(i, id); }
extern "C" MS unsigned int EntityHook(scriptInstance_t i, int num, unsigned int cls, LocalClientNum_t c)
{
	return Scr_GetEntityId(i, num, cls, c);
}
extern "C" MS void ClearHook(scriptInstance_t i) { Scr_ClearOutParams(i); }
extern "C" MS void DropHook(scriptInstance_t i, int type, unsigned int v) { RemoveRefToValue(i, type, v); }
extern "C" MS void KillHook(scriptInstance_t i, unsigned int id) { Scr_KillThread(i, id); }
extern "C" MS void FreeHook(scriptInstance_t i, unsigned short id) { Scr_FreeThread(i, id); }
extern "C" MS void ErrorHook(scriptInstance_t i, unsigned char *p, unsigned int index, const char *m, const char *d)
{
	RuntimeError(i, p, index, m, d);
}
extern "C" MS unsigned int RunHook(scriptInstance_t i) { return VM_Execute(i); }

extern "C" void ExecuteRun(unsigned char *base, unsigned int *r, int op, int instance, int depth,
                            int nargs, int pending, Result *result)
{
	out = result;
	const auto i = (scriptInstance_t)instance;
	auto &g = (base ? (scrVarGlob_t *)(base + r[4]) : gScrVarGlob)[i];
	auto &v = (base ? (scrVarPub_t *)(base + r[5]) : gScrVarPub)[i];
	vm = base ? (scrVmPub_t *)(base + r[6]) : gScrVmPub;
	auto &glob = (base ? (scrVmGlob_t *)(base + r[7]) : gScrVmGlob)[i];
	fs = base ? (function_stack_t *)(base + r[8]) : gFs;
	count = base ? (int *)(base + r[9]) : gThreadCount;
	auto &level = (base ? (int *)(base + r[10]) : g_script_error_level)[i];
	if (base)
	{
		*(int *)(base + r[11]) = 1;
		*(int *)(base + r[12]) = 0;
	}
	ChildVariableValue entries[4]{};
	entries[3].type = VAR_VECTOR;
	entries[3].u.value = 91;
	g.objectVariableValue = out->objects;
	g.childVariableValue = entries;
	std::memset(out->objects, 0x41, sizeof(out->objects));
	std::memset(frames, 0xCC, sizeof(frames));
	std::memset(&v, 0, sizeof(v));
	v.tempVariable = 3;
	v.time = 77;
	v.levelId = 1;
	level = 7;
	glob.starttime = 98;
	fs[i] = {code + 1, stack + 4, 17, 2, stack};
	count[i] = 42;
	for (int j = 0; j < 16; ++j)
		stack[j] = {VAR_INTEGER + j % 2, {120 + j}};
	vm[i].function_count = depth;
	vm[i].function_frame = frames + depth;
	vm[i].inparamcount = pending + nargs;
	vm[i].outparamcount = 1;
	vm[i].top = stack + 9;
	using Handle = unsigned long long;
	const auto h = (Handle)code;
	const auto client = (LocalClientNum_t)1;
	if (base)
	{
		void *fn = base + r[op];
		if (op == 0)
			out->returned = ((unsigned int(MS *)(int, unsigned int, Handle, int))fn)(i, 53, h, nargs);
		if (op == 1)
			out->returned = ((unsigned short(MS *)(int, int, int, Handle, int, int))fn)(i, 590, 4, h, nargs, client);
		if (op == 2)
			((void(MS *)(int, Handle, int))fn)(i, h, nargs);
		if (op == 3)
			((void(MS *)(int, int))fn)(i, 1);
	}
	else
	{
		if (op == 0) out->returned = VM_Execute(i, 53, h, nargs);
		if (op == 1) out->returned = Scr_ExecEntThreadNum(i, 590, 4, h, nargs, client);
		if (op == 2) Scr_AddExecThread(i, h, nargs);
		if (op == 3) Scr_InitSystem(i, 1);
	}
	out->saved = fs[i];
	out->start = glob.starttime;
	out->frame = vm[i].function_frame - frames;
	out->temp = entries[3].type;
	out->in = vm[i].inparamcount;
	out->out = vm[i].outparamcount;
	out->top = vm[i].top - stack;
	out->errorLevel = level;
	out->finalCount = vm[i].function_count;
	out->finalThreads = count[i];
	out->var = v;
	std::memcpy(out->after, frames, sizeof(frames));
	std::memcpy(out->valuesLeft, stack, sizeof(stack));
}
