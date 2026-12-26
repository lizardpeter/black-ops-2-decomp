// clientscript/cscr_vm.cpp: the script VM's state and the functions script commands read arguments and return values
// through, in the Store revision. A value is 8 bytes there: vectors and function pointers are 32-bit handles.
#pragma once

#include "clientscript/cscr_variable.h"
#include "qcommon/qcommon.h"

enum
{
	VAR_UNDEFINED = 0,
	VAR_POINTER = 1,
	VAR_STRING = 2,
	VAR_ISTRING = 3,
	VAR_VECTOR = 4,
	VAR_FLOAT = 6,
	VAR_INTEGER = 7,
	VAR_ANIMATION = 0xC,
	VAR_ENTITY = 0x14,  // an object's type, as VAR_ARRAY
	VAR_ARRAY = 0x15,
	VAR_MASK = 0x7F,    // the type bits of ObjectVariableValue's typeAndData
};

// What an entity command is called on: an entity (class 0), a hud element (1), a path node (2), ...
struct scr_entref_t
{
	unsigned short entnum;
	unsigned short classnum;
	int client;
};
static_assert(sizeof(scr_entref_t) == 8, "scr_entref_t");

struct VariableValue
{
	int type;
	union
	{
		int intValue;
		float floatValue;
		unsigned int stringValue;
		unsigned int pointerValue;
	} u;
};
static_assert(sizeof(VariableValue) == 8, "VariableValue (Store)");

struct function_stack_t
{
	unsigned char *pos;
	VariableValue *top;
	unsigned int localId;
	unsigned int localVarCount;
	VariableValue *startTop;
};
static_assert(sizeof(function_stack_t) == 0x20, "function_stack_t (x64)");
struct function_frame_t
{
	function_stack_t fs;
};

struct scrVmPub_t
{
	unsigned int *localVars;
	VariableValue *maxstack;
	int function_count;
	function_frame_t *function_frame;
	VariableValue *top;
	bool debugCode;
	bool abort_on_error;
	bool terminal_error;
	bool block_execution;
	unsigned int inparamcount;
	unsigned int outparamcount;
	unsigned char unknown34[4];
	function_frame_t function_frame_start[32];
	VariableValue stack[2048];
	void (*notifyListeners[1])(unsigned int ownerId, unsigned int stringValue);
};
static_assert(sizeof(scrVmPub_t) == 0x4440, "scrVmPub_t (Store)");
static_assert(__builtin_offsetof(scrVmPub_t, top) == 0x20, "scrVmPub_t.top");
static_assert(__builtin_offsetof(scrVmPub_t, inparamcount) == 0x2C, "scrVmPub_t.inparamcount");
static_assert(__builtin_offsetof(scrVmPub_t, function_frame_start) == 0x38, "scrVmPub_t.function_frame_start");
static_assert(__builtin_offsetof(scrVmPub_t, stack) == 0x438, "scrVmPub_t.stack");
static_assert(__builtin_offsetof(scrVmPub_t, notifyListeners) == 0x4438, "scrVmPub_t.notifyListeners");
extern scrVmPub_t gScrVmPub[SCRIPT_INSTANCE_MAX];
extern const char *var_typename[];

void Scr_ClearOutParams(scriptInstance_t inst);
void Scr_ErrorInternal(scriptInstance_t inst);
// name made up: the Store keeps this part of Scr_Error out of line
void Scr_SetErrorMessage(scriptInstance_t inst, const char *error);
bool Scr_CastString(scriptInstance_t inst, VariableValue *value);  // clientscript/cscr_variable.cpp
unsigned int GetNewVariableIndexInternal2(scriptInstance_t inst, unsigned int parentId, unsigned int name,
                                          unsigned int *bucket, unsigned int k);
ObjectVariableValue *AllocVariable(scriptInstance_t inst, unsigned int &id);
// name made up: the buffer Scr_SetErrorMessage copies into
extern char scr_errorMessage[0x400];
enum { MAX_ARRAYINDEX = 0x800000 };  // array keys are biased by it, so negative ones stay in 24 bits

scr_entref_t Scr_GetEntityRef(scriptInstance_t inst, unsigned int index);
unsigned int Scr_GetConstLowercaseString(scriptInstance_t inst, unsigned int index);
void Scr_GetVector(scriptInstance_t inst, unsigned int index, union vec3_t &value);
void Scr_AddVector(scriptInstance_t inst, const union vec3_t &value);
void Scr_AddTeam(scriptInstance_t inst, int team);
void Scr_SetString(unsigned short *to, unsigned int from);
unsigned int Scr_GetEntityId(scriptInstance_t inst, int entnum, unsigned int classnum,
                             LocalClientNum_t localClientNum);
int Scr_IsSystemActive(scriptInstance_t inst, unsigned char sys);
int Scr_GetInt(scriptInstance_t inst, unsigned int index);
float Scr_GetFloat(scriptInstance_t inst, unsigned int index);
unsigned int Scr_GetConstString(scriptInstance_t inst, unsigned int index);
unsigned int Scr_GetConstIString(scriptInstance_t inst, unsigned int index);
unsigned int Scr_GetObject(scriptInstance_t inst, unsigned int index);
const char *Scr_GetTypeName(scriptInstance_t inst, unsigned int index);
int Scr_GetPointerType(scriptInstance_t inst, unsigned int index);
int Scr_GetTeam(scriptInstance_t inst, unsigned int index);
void Scr_AddInt(scriptInstance_t inst, int value);
void Scr_AddObject(scriptInstance_t inst, unsigned int id);
void Scr_AddString(scriptInstance_t inst, const char *value);
void Scr_AddIString(scriptInstance_t inst, const char *value);
void Scr_AddConstString(scriptInstance_t inst, unsigned int value);
void Scr_MakeArray(scriptInstance_t inst);
void Scr_AddArray(scriptInstance_t inst);
void Scr_AddArrayStringIndexed(scriptInstance_t inst, unsigned int stringValue);

// 00847F70  clientscript/cscr_vm.cpp (inlined everywhere in the Store)
inline void Scr_Error(scriptInstance_t inst, const char *error, bool force_terminal = false)
{
	Scr_SetErrorMessage(inst, error);
	gScrVmPub[inst].terminal_error = force_terminal;
	Scr_ErrorInternal(inst);
}
// 00848060  (inlined): an error about one argument
inline void Scr_ParamError(scriptInstance_t inst, unsigned int index, const char *error)
{
	gScrVarPub[inst].error_index = index + 1;
	Scr_Error(inst, error);
}
// 008480F0  clientscript/cscr_vm.cpp (inlined): an error about what the command was called on
inline void Scr_ObjectError(scriptInstance_t inst, const char *error)
{
	gScrVarPub[inst].error_index = -1;
	Scr_Error(inst, error);
}
// 00847880, 00847920  clientscript/cscr_vm.cpp (inlined in the Store)
inline void Scr_AddBool(scriptInstance_t inst, int value)
{
	Scr_AddInt(inst, value);
}
inline void Scr_AddFloat(scriptInstance_t inst, float value)
{
	Scr_AddInt(inst, 0);
	gScrVmPub[inst].top->type = VAR_FLOAT;
	gScrVmPub[inst].top->u.floatValue = value;
}
// 00847860  (inlined)
inline unsigned int Scr_GetNumParam(scriptInstance_t inst)
{
	return gScrVmPub[inst].outparamcount;
}
