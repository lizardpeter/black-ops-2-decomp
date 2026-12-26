// clientscript/cscr_variable.cpp: the script VM's variable pools, in the Store revision's layout (Scr_InitVariables,
// MP 14050C200 and ZM 14050D390; AllocChildVariable MP 14050C440; the child free path MP 14050CA40). The Store widened
// child variable indices to 32 bits (0x1C-byte entries, 32-bit links, a 0x20000-bucket hash) and gives every
// instance 0x8000 objects and 0x40000 children; objects keep 16-bit links.
#pragma once

enum scriptInstance_t
{
	SCRIPTINSTANCE_SERVER = 0,
	SCRIPTINSTANCE_CLIENT = 1,
	SCRIPT_INSTANCE_MAX = 2,
};

enum
{
	VAR_FREE = 0x17,  // a pool entry's type while it is on the free list
	STORE_VARIABLELIST_PARENT_SIZE = 0x8000,
	STORE_VARIABLELIST_CHILD_SIZE = 0x40000,
	STORE_VARIABLELIST_CHILD_BUCKETS = 0x20000,
};

struct ObjectVariableValue
{
	union
	{
		struct
		{
			unsigned short prev;
			unsigned short next;
		} f;
	} u;
	struct
	{
		unsigned int typeAndData;
	} w;
};
static_assert(sizeof(ObjectVariableValue) == 8, "ObjectVariableValue");

struct ObjectVariableChildren
{
	unsigned int firstChild;
	unsigned int lastChild;
};
static_assert(sizeof(ObjectVariableChildren) == 8, "ObjectVariableChildren");

struct ChildVariableValue
{
	union
	{
		struct
		{
			unsigned int prev;
			unsigned int next;
		} f;
		unsigned int value;      // a string, object, vector or function handle, an int or a float
	} u;
	unsigned int next;           // the hash bucket's chain
	unsigned char type;
	unsigned char name_lo;
	unsigned char unknownE[2];
	unsigned int k;              // the bucket match keys
	unsigned int nextSibling;
	unsigned int prevSibling;
};
static_assert(sizeof(ChildVariableValue) == 0x1C, "ChildVariableValue");
static_assert(__builtin_offsetof(ChildVariableValue, type) == 0xC, "ChildVariableValue.type");
static_assert(__builtin_offsetof(ChildVariableValue, nextSibling) == 0x14, "ChildVariableValue.nextSibling");

struct scrVarGlob_t
{
	ObjectVariableValue *objectVariableValue;
	unsigned char unknown8[0x80 - 0x8];
	ObjectVariableChildren *objectVariableChildren;
	unsigned char unknown88[0x100 - 0x88];
	unsigned int *childVariableBucket;
	unsigned char unknown108[0x180 - 0x108];
	ChildVariableValue *childVariableValue;
	unsigned char unknown188[0x200 - 0x188];
};
static_assert(sizeof(scrVarGlob_t) == 0x200, "scrVarGlob_t");
static_assert(__builtin_offsetof(scrVarGlob_t, childVariableValue) == 0x180, "scrVarGlob_t.childVariableValue");

// The fields are at the x64 offsets layout_x64 predicts from the server PDB.
struct scrVarPub_t
{
	const char *fieldBuffer;
	bool developer;
	bool developer_script;
	bool evaluate;
	const char *error_message;
	int error_index;
	unsigned int time;
	unsigned int timeArrayId;  // 0 until the instance's scripts are loaded (CG_DeployServerCommand 140155C50 tests [1])
	unsigned int pauseArrayId;
	unsigned int levelId;
	unsigned int gameId;
	unsigned int animId;
	unsigned int freeEntList;
	unsigned int tempVariable;
	bool bInited;
	unsigned short savecount;
	unsigned int checksum;
	unsigned int entId;         // what Scr_GetVariableFieldIndex found no variable for: an entity
	unsigned int entFieldName;  // and the field's name
	unsigned char unknown50[0x68 - 0x50];
	unsigned short *saveIdMap;
	unsigned short *saveIdMapRev;
};
static_assert(sizeof(scrVarPub_t) == 0x78, "scrVarPub_t");
static_assert(__builtin_offsetof(scrVarPub_t, saveIdMap) == 0x68, "scrVarPub_t.saveIdMap");
static_assert(__builtin_offsetof(scrVarPub_t, error_message) == 0x10, "scrVarPub_t.error_message");
static_assert(__builtin_offsetof(scrVarPub_t, entId) == 0x44, "scrVarPub_t.entId");  // 14050D236
static_assert(__builtin_offsetof(scrVarPub_t, bInited) == 0x3C, "scrVarPub_t.bInited");
static_assert(__builtin_offsetof(scrVarPub_t, timeArrayId) == 0x20, "scrVarPub_t.timeArrayId");

extern scrVarGlob_t gScrVarGlob[SCRIPT_INSTANCE_MAX];
extern scrVarPub_t gScrVarPub[SCRIPT_INSTANCE_MAX];

// name made up: the Store's allocator for the script variable pools (MP 14050C180, ZM 14050D310), where the server
// calls _PMem_AllocNamed on gScriptVarsAlloc
void *Scr_AllocVariablePool(unsigned int size, unsigned int alignment);

void Scr_InitVariables(scriptInstance_t inst);
