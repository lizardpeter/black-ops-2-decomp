// verify_cscr_variable_class.py. Preserve the real table's pointer identity and record both field
// operations before observing their effects on a wide child id.
#include "clientscript/cscr_internal_store.h"
#include "qcommon/qcommon.h"

#include <csetjmp>
#include <cstring>

#define MS __attribute__((ms_abi))

scrVarGlob_t gScrVarGlob[SCRIPT_INSTANCE_MAX];
scrVarPub_t gScrVarPub[SCRIPT_INSTANCE_MAX];
scr_classStruct_t *gScrClassMap[SCRIPT_INSTANCE_MAX];
const char *gCanonicalStringTable[0x34BC];
unsigned int gCanonicalStringTableCount;

void Scr_RemoveClassMap(scriptInstance_t inst, unsigned int classnum);
void Scr_AddClassField(scriptInstance_t inst, unsigned int classnum, const char *name, unsigned int offset);
int Scr_GetOffset(scriptInstance_t inst, unsigned int classnum, const char *name);

namespace
{
constexpr unsigned int child = 65550, classnum = 3;
unsigned int buckets[STORE_VARIABLELIST_CHILD_BUCKETS];
ChildVariableValue entries[child + 1];
scr_classStruct_t classes[classnum + 1];
std::jmp_buf trap;
struct Result
{
	unsigned int count, stored, value, entryType, entryValue, instance, parent, key, bucket, k;
	unsigned int firstFree, secondFree, id, entArrayId, error;
};
Result *out;
bool found;
}  // namespace

void Com_Error(errorParm_t code, const char *fmt, ...)
{
	out->error = code == ERR_FATAL && !std::strcmp(fmt, "Exceeded canonical string table limits\n") ? 1 : 2;
	std::longjmp(trap, 1);
}

void Scr_FreeThread(scriptInstance_t inst, unsigned short id)
{
	out->instance = inst;
	(out->firstFree ? out->secondFree : out->firstFree) = id;
}

unsigned int FindVariable(scriptInstance_t inst, unsigned int parentId, unsigned int name)
{
	out->instance = inst;
	out->parent = parentId;
	out->key = name;
	return found ? child : 0;
}

unsigned int GetNewVariableIndexInternal2(scriptInstance_t inst, unsigned int parentId, unsigned int name,
                                          unsigned int *bucket, unsigned int k)
{
	FindVariable(inst, parentId, name);
	out->bucket = bucket - buckets;
	out->k = k;
	return child;
}

extern "C" MS void ErrorHook(errorParm_t code, const char *fmt) { Com_Error(code, fmt); }
extern "C" MS void FreeHook(scriptInstance_t inst, unsigned short id) { Scr_FreeThread(inst, id); }
extern "C" MS unsigned int FindHook(scriptInstance_t inst, unsigned int parentId, unsigned int name)
{
	return FindVariable(inst, parentId, name);
}
extern "C" MS unsigned int NewHook(scriptInstance_t inst, unsigned int parentId, unsigned int name,
                                   unsigned int *bucket, unsigned int k)
{
	return GetNewVariableIndexInternal2(inst, parentId, name, bucket, k);
}

extern "C" void ClassRun(unsigned char *base, unsigned int *rva, int op, int instance, int flags,
                         unsigned int count, unsigned int offset, Result *result)
{
	static const char field[] = "field";
	static const char equal[] = "field";
	const char **table = base ? (const char **)(base + rva[3]) : gCanonicalStringTable;
	unsigned int &size = base ? *(unsigned int *)(base + rva[4]) : gCanonicalStringTableCount;
	scrVarGlob_t &glob = (base ? (scrVarGlob_t *)(base + rva[5]) : gScrVarGlob)[instance];
	scrVarPub_t &pub = (base ? (scrVarPub_t *)(base + rva[6]) : gScrVarPub)[instance];
	(base ? (scr_classStruct_t **)(base + rva[7]) : gScrClassMap)[instance] = classes;
	glob.childVariableValue = entries;
	glob.childVariableBucket = buckets;
	entries[child].u.value = 0xFEDCBA98;
	entries[child].type = 0xCA;
	pub.bInited = flags & 1;
	classes[classnum].id = (flags & 2) ? 837 : 0;
	classes[classnum].entArrayId = (flags & 4) ? 955 : 0;
	out = result;
	found = flags & 8;
	size = count;
	for (unsigned int i = 0; i < count; ++i)
		table[i] = "Field";
	if (flags & 16)
		table[count - 1] = equal;
	if (!setjmp(trap))
	{
		scriptInstance_t inst = (scriptInstance_t)instance;
		if (op == 0)
		{
			if (base)
				((void(MS *)(scriptInstance_t, unsigned int))(base + rva[0]))(inst, classnum);
			else
				Scr_RemoveClassMap(inst, classnum);
		}
		else if (op == 1)
		{
			if (base)
				((void(MS *)(scriptInstance_t, unsigned int, const char *, unsigned int))(base + rva[1]))(
					inst, classnum, field, offset);
			else
				Scr_AddClassField(inst, classnum, field, offset);
		}
		else
		{
			using Get = int(MS *)(scriptInstance_t, unsigned int, const char *);
			out->value = base ? ((Get)(base + rva[2]))(inst, classnum, field) : Scr_GetOffset(inst, classnum, field);
		}
	}
	out->entryType = entries[child].type;
	out->entryValue = entries[child].u.value;
	out->count = size;
	out->stored = table[size - 1] == field;
	out->id = classes[classnum].id;
	out->entArrayId = classes[classnum].entArrayId;
}
