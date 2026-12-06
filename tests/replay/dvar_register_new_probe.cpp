// Replay probe: universal/dvar.cpp's Dvar_RegisterNew against the Store MP and ZM originals. The original runs on
// the image's own globals, the reconstruction on the ones defined here; both intern strings through one fake
// SL_GetStringOfSize into one string buffer, so interned pointers compare directly, and pool pointers compare as
// indexes. verify_dvar_register_new.py.
#include "qcommon/qcommon.h"
#include "clientscript/cscr_memorytree.h"
#include "universal/dvar.h"

#include <windows.h>

#include <cctype>
#include <csetjmp>
#include <cstdint>
#include <cstddef>
#include <cstring>

#define MS __attribute__((ms_abi))
using U = std::uint64_t;

FastCriticalSection g_dvarCritSect;
dvar_t s_dvarPool[0x1000];
dvar_t *s_sortedDvars[0x1000];
dvar_t *s_dvarHashTable[0x400];
int g_dvarCount;
bool s_areDvarsSorted;
scrMemTreePub_t scrMemTreePub;

namespace
{
char strings[0x10000];
unsigned slMod;  // 0: every string is id 0 (no string)
unsigned errors, sleeps;
std::jmp_buf errorJump;
bool jumpOnError;
FastCriticalSection *activeLock;  // the side being run: Sleep lets one reader go

// Where each side's state lives
struct State
{
	FastCriticalSection *lock;
	dvar_t *pool;
	dvar_t **sorted;
	dvar_t **hash;
	int *count;
	bool *sortedFlag;
	scrMemTreePub_t *tree;
};
State Mine()
{
	return {&g_dvarCritSect, s_dvarPool, s_sortedDvars, s_dvarHashTable, &g_dvarCount, &s_areDvarsSorted,
	        &scrMemTreePub};
}
// The build's addresses (RVAs): g_dvarCritSect, s_dvarPool, s_sortedDvars, s_dvarHashTable, g_dvarCount,
// s_areDvarsSorted, scrMemTreePub, Dvar_RegisterNew
U rva[8];
State Image(unsigned char *b)
{
	return {(FastCriticalSection *)(b + rva[0]), (dvar_t *)(b + rva[1]), (dvar_t **)(b + rva[2]), (dvar_t **)(b + rva[3]),
	        (int *)(b + rva[4]), (bool *)(b + rva[5]), (scrMemTreePub_t *)(b + rva[6])};
}

U Index(const State &s, const dvar_t *d)
{
	if (!d)
		return ~0ull;
	return (U)(d - s.pool) | 0x8000000000000000ull;
}
}  // namespace

unsigned int SL_GetStringOfSize(const char *str, unsigned int user, unsigned int len)
{
	if (!slMod)
		return 0;
	unsigned h = len * 31 + user;
	for (unsigned i = 0; i + 1 < len; ++i)
		h = h * 131 + (unsigned char)str[i];
	return 1 + h % slMod;
}

void Com_Error(errorParm_t code, const char *fmt, ...)
{
	++errors;
	if (jumpOnError)
		std::longjmp(errorJump, 1);
}

void WINAPI Sleep(DWORD)
{
	++sleeps;
	if (activeLock && activeLock->readCount > 0)
		--activeLock->readCount;
}

static unsigned MS HookSL(const char *s, unsigned u, unsigned l) { return SL_GetStringOfSize(s, u, l); }
static void MS HookError(int code, const char *fmt, const char *name, int n) { Com_Error((errorParm_t)code, fmt); }
static void MS HookSleep(unsigned ms) { Sleep(ms); }
static int MS HookToLower(int c) { return tolower(c); }

extern "C" void *DvarNewHook(unsigned i)
{
	void *h[] = {(void *)HookSL, (void *)HookError, (void *)HookSleep, (void *)HookToLower};
	return h[i];
}

struct Out
{
	U result, errors, sleeps, count, sortedFlag, readCount, writeCount;
	U sortedAt, hashHead, hashOther;
	unsigned char dvar[sizeof(dvar_t)];
	U nextIndex;
};

// The previous dvar in the chain; the starting count; the value's and the domain's bytes
extern "C" void DvarNewRun(unsigned char *image, unsigned seed, int count, const char *name, int type, unsigned flags,
                           const unsigned char *value, const unsigned char *domain, const char *desc, unsigned mod,
                           int chainPrev, int jump, int readers, Out *out)
{
	State s = image ? Image(image) : Mine();
	std::memset(s.pool, 0, sizeof(dvar_t) * 0x1000);
	std::memset(s.sorted, 0, sizeof(dvar_t *) * 0x1000);
	std::memset(s.hash, 0, sizeof(dvar_t *) * 0x400);
	for (int i = 0; i < 0x400; ++i)
		if (chainPrev >= 0 && ((i * 7 + seed) & 3) == 0)
			s.hash[i] = &s.pool[chainPrev];
	*s.count = count;
	*s.sortedFlag = true;
	s.lock->readCount = readers;
	activeLock = s.lock;
	s.lock->writeCount = 0;
	s.tree->mt_buffer = strings;
	slMod = mod;
	errors = sleeps = 0;
	jumpOnError = jump;
	DvarValue v;
	DvarLimits d;
	std::memcpy(&v, value, sizeof(v));
	std::memcpy(&d, domain, sizeof(d));
	if (type == 8)
		v.string = name ? name + 1 : "";  // a string value: a real pointer
	const dvar_t *r = nullptr;
	std::memset(out, 0, sizeof(*out));
	if (!setjmp(errorJump))
	{
		if (image)
		{
			using F = const dvar_t *(MS *)(const char *, dvarType_t, unsigned, const DvarValue *, const DvarLimits *,
			                              const char *);
			r = reinterpret_cast<F>(image + rva[7])(name, (dvarType_t)type, flags, &v, &d, desc);
		}
		else
			r = Dvar_RegisterNew(name, (dvarType_t)type, flags, v, d, desc);
	}
	out->result = Index(s, r);
	out->errors = errors;
	out->sleeps = sleeps;
	out->count = (U)*s.count;
	out->sortedFlag = *s.sortedFlag;
	out->readCount = (U)s.lock->readCount;
	out->writeCount = (U)s.lock->writeCount;
	const int at = count < 0x1000 ? count : 0xFFF;
	out->sortedAt = Index(s, s.sorted[at]);
	if (r)
	{
		std::memcpy(out->dvar, r, sizeof(dvar_t));
		std::memset(out->dvar + 0x60, 0, 8);
		out->nextIndex = Index(s, r->hashNext);
		out->hashHead = Index(s, s.hash[r->hash & 0x3FF]);
	}
	U other = 0;
	for (int i = 0; i < 0x400; ++i)
		other = other * 3 + Index(s, s.hash[i]);
	out->hashOther = other;
}

extern "C" unsigned DvarNewSize() { return sizeof(Out); }
extern "C" void DvarNewAddresses(const U *addresses) { std::memcpy(rva, addresses, sizeof(rva)); }
