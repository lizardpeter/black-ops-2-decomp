// verify_cscr_stringlist_users.py. Check the entire text submitted to the table and record the order
// of interning and releases. Simulate promotion by SL_FreeString during the shutdown scan.
#include "clientscript/cscr_internal_store.h"
#include "clientscript/cscr_stringtable_store.h"

#include <cctype>
#include <csetjmp>
#include <cstdarg>
#include <cstdio>
#include <cstring>

#define MS __attribute__((ms_abi))

scrMemTreePub_t scrMemTreePub;
scrStringGlob_t gScrStringGlob;
unsigned int SL_GetLowercaseStringOfSize(const char *str, unsigned int user, unsigned int len);
unsigned int SL_ConvertToLowercase(unsigned int id);
void Scr_SetStringLiveUpdateSafe(unsigned short *to, const char *value);
void SL_ShutdownSystem(unsigned int user);
unsigned int Scr_CreateCanonicalFilename(const char *filename);

namespace
{
alignas(8) char pool[10240];
HashEntry table[0xC000];
void *lock;
scrStringGlob_t *glob;
std::jmp_buf trap;
struct Result
{
	unsigned int id, user, length, count, calls[6], refs[4], entered, left, error;
	char text[8192];
};
Result *out;
RefString *Ref(unsigned int id) { return (RefString *)(pool + 24 * id); }

void Seed(unsigned int id, const char *value, unsigned int user, unsigned int refs)
{
	RefString *r = Ref(id);
	r->u.s.refCount = refs;
	r->u.s.user = user;
	r->u.s.byteLen = std::strlen(value) + 1;
	std::memcpy(r->str, value, std::strlen(value) + 1);
}
}  // namespace

void Sys_EnterCriticalSection(CriticalSection section) { out->entered += section == CRITSECT_SCRIPT_STRING; }
void Sys_LeaveCriticalSection(CriticalSection section) { out->left += section == CRITSECT_SCRIPT_STRING; }
unsigned int SL_GetStringOfSize(const char *str, unsigned int user, unsigned int len)
{
	out->calls[out->count++] = 0x10000;
	out->length = len;
	out->user = user;
	std::memcpy(out->text, str, len);
	return 37;
}
void SL_FreeString(unsigned int id, RefString *ref, unsigned int len)
{
	out->calls[out->count++] = id | (len << 16);
	if (id == 1 && glob->hashTable[10].u.str == 1)
	{
		glob->hashTable[10].u.str = 2;
		glob->nextFreeEntry = &glob->hashTable[10];
	}
}
void Com_Error(errorParm_t code, const char *fmt, ...)
{
	out->error = code;
	va_list ap;
	va_start(ap, fmt);
	std::vsnprintf(out->text, sizeof(out->text), fmt, ap);
	va_end(ap);
	std::longjmp(trap, 1);
}
extern "C" MS void EnterHook(void *p) { out->entered += p == lock; }
extern "C" MS void LeaveHook(void *p) { out->left += p == lock; }
extern "C" MS int LowerHook(int c) { return std::tolower(c); }
extern "C" MS void ErrorHook(errorParm_t code, const char *fmt, const char *s, int n) { Com_Error(code, fmt, s, n); }
extern "C" MS unsigned int GetHook(const char *s, unsigned int u, unsigned int n) { return SL_GetStringOfSize(s, u, n); }
extern "C" MS void FreeHook(unsigned int id, RefString *ref, unsigned int len) { SL_FreeString(id, ref, len); }

extern "C" void UserRun(unsigned char *base, unsigned int *rva, int op, const char *text, const char *old,
                        unsigned int user, unsigned int refs, Result *result)
{
	out = result;
	lock = base ? base + rva[7] : nullptr;
	(base ? (scrMemTreePub_t *)(base + rva[5]) : &scrMemTreePub)->mt_buffer = pool;
	glob = base ? (scrStringGlob_t *)(base + rva[6]) : &gScrStringGlob;
	glob->hashTable = table;
	glob->nextFreeEntry = nullptr;
	std::memset(pool, 0, sizeof(pool));
	std::memset(table, 0, sizeof(table));
	if (old)
		Seed(1, old, user, refs);
	if (op == 3)
	{
		Seed(1, "one", 2, refs);
		Seed(2, "two", 2, 1);
		Seed(3, "three", 6, 2);
		Seed(4, "last", 4, 1);
		table[10] = {HASH_STAT_HEAD | 10, {1}};
		table[12] = {HASH_STAT_MOVABLE | 11, {3}};
		table[0xBFFF] = {HASH_STAT_HEAD | 0xBFFF, {4}};
	}
	void *fn = base ? base + rva[op] : nullptr;
	if (!setjmp(trap))
	{
		switch (op)
		{
		case 0:
		{
			unsigned int n = std::strlen(text) + 1;
			out->id = fn ? ((unsigned int(MS *)(const char *, unsigned int, unsigned int))fn)(text, user, n)
			             : SL_GetLowercaseStringOfSize(text, user, n);
			break;
		}
		case 1:
			out->id = fn ? ((unsigned int(MS *)(unsigned int))fn)(1) : SL_ConvertToLowercase(1);
			break;
		case 2:
		{
			unsigned short id = old ? 1 : 0;
			if (fn)
				((void(MS *)(unsigned short *, const char *))fn)(&id, text);
			else
				Scr_SetStringLiveUpdateSafe(&id, text);
			out->id = id;
			break;
		}
		case 3:
			if (fn)
				((void(MS *)(unsigned int))fn)(user);
			else
				SL_ShutdownSystem(user);
			break;
		case 4:
			out->id = fn ? ((unsigned int(MS *)(const char *))fn)(text) : Scr_CreateCanonicalFilename(text);
			break;
		}
	}
	for (int i = 0; i < 4; ++i)
		out->refs[i] = Ref(i + 1)->u.data;
}
