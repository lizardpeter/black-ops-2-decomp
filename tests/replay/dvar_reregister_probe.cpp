// Replay probe: universal/dvar.cpp's Dvar_Reregister against the Store MP and ZM originals. Every callee is a fake
// both sides share, recording its call; the fakes change the dvar as the real ones would where Dvar_Reregister reads
// the result back (the type and flags after Dvar_MakeExplicitType, the reset string after Dvar_AssignResetStringValue).
// verify_dvar_reregister.py.
#include "qcommon/qcommon.h"
#include "clientscript/cscr_memorytree.h"
#include "universal/dvar.h"

#include <cstdint>
#include <cstring>
#include <initializer_list>

#define MS __attribute__((ms_abi))
using U = std::uint64_t;

scrMemTreePub_t scrMemTreePub;
dvar_t *dvar_cheats;

namespace
{
char strings[0x10000];
const char *texts[] = {"0", "1", "65", "", "cg_fovScale 1.6"};
dvar_t target, cheats;
unsigned slMod, explicitType, explicitFlags;
bool assignNull;

struct Event
{
	U kind, a, b, c;
	unsigned char v[16], d[16];
};
struct Capture
{
	U count;
	Event events[12];
	unsigned char dvar[sizeof(dvar_t)];
} cap;

// Pointers into the shared objects compare as they are; anything else (an argument's stack copy) as a mark
U Ptr(const void *p)
{
	const char *c = (const char *)p;
	if (!p || (c >= strings && c < strings + sizeof(strings)) || p == (const void *)&target)
		return (U)p;
	for (const char *t : texts)
		if (c == t)
			return (U)p;
	return 1;
}

Event &Emit(U kind, const void *a, U b, U c)
{
	Event &e = cap.events[cap.count++ % 12];
	e = {};
	e.kind = kind, e.a = Ptr(a), e.b = b, e.c = c;
	return e;
}
}  // namespace

unsigned int SL_GetStringOfSize(const char *str, unsigned int user, unsigned int len)
{
	Emit(1, str, user, len);
	if (!slMod)
		return 0;
	unsigned h = len;
	for (unsigned i = 0; i + 1 < len; ++i)
		h = h * 131 + (unsigned char)str[i];
	return 1 + h % slMod;
}

void FreeString(const char *str) { Emit(2, str, 0, 0); }

const char *Dvar_ValueToString(const dvar_t *dvar, DvarValue value)
{
	Event &e = Emit(3, dvar, dvar->type, 0);
	std::memcpy(e.v, &value, 16);
	return texts[(value.unsignedInt + dvar->type) % 5];
}

void Dvar_AssignResetStringValue(dvar_t *dvar, DvarValue *dest, const char *string)
{
	Event &e = Emit(4, dvar, Ptr(dest) == 1 ? 1 : (U)dest, Ptr(string));
	std::memcpy(e.v, dest, 16);
	dest->string = assignNull ? nullptr : strings + 0x8000 + (std::strlen(string) & 0xFF);
}

void Dvar_MakeExplicitType(dvar_t *dvar, const char *dvarName, dvarType_t type, unsigned int flags,
                           DvarValue resetValue, DvarLimits domain)
{
	Event &e = Emit(5, dvar, type, flags);
	std::memcpy(e.v, &resetValue, 16);
	std::memcpy(e.d, &domain, 16);
	if (explicitType)
		dvar->type = type;
	dvar->flags = (dvar->flags & ~explicitFlags) | (explicitFlags & 0xA5);
}

void Dvar_SetVariant(dvar_t *dvar, DvarValue value, DvarSetSource source)
{
	Event &e = Emit(6, dvar, source, 0);
	std::memcpy(e.v, &value, 16);
}

void Dvar_SetLatchedValue(dvar_t *dvar, DvarValue value)
{
	Event &e = Emit(7, dvar, 0, 0);
	std::memcpy(e.v, &value, 16);
}

static unsigned MS HookSL(const char *s, unsigned u, unsigned l) { return SL_GetStringOfSize(s, u, l); }
static void MS HookFree(const char *s) { FreeString(s); }
static const char *MS HookToString(const dvar_t *d, const DvarValue *v) { return Dvar_ValueToString(d, *v); }
static void MS HookAssign(dvar_t *d, DvarValue *dest, const char *s) { Dvar_AssignResetStringValue(d, dest, s); }
static void MS HookExplicit(dvar_t *d, const char *n, dvarType_t t, unsigned f, const DvarValue *v, const DvarLimits *l)
{
	Dvar_MakeExplicitType(d, n, t, f, *v, *l);
}
static void MS HookSet(dvar_t *d, const DvarValue *v, DvarSetSource s) { Dvar_SetVariant(d, *v, s); }
static void MS HookLatched(dvar_t *d, const DvarValue *v) { Dvar_SetLatchedValue(d, *v); }

extern "C" void *DvarReregisterHook(unsigned i)
{
	void *h[] = {(void *)HookSL, (void *)HookFree, (void *)HookToString, (void *)HookAssign, (void *)HookExplicit,
	             (void *)HookSet, (void *)HookLatched};
	return h[i];
}

// image: the mapped exe and its RVAs of Dvar_Reregister, scrMemTreePub and dvar_cheats (null: the reconstruction).
// state: the dvar's fields as raw bytes; the strings in it are chosen by the driver as offsets into strings
extern "C" void DvarReregisterRun(unsigned char *image, const U *rva, const unsigned char *state, const char *name,
                                  int type, unsigned flags, const unsigned char *value, const unsigned char *domain,
                                  const char *desc, unsigned mod, unsigned how, void *out)
{
	cap = {};
	std::memcpy(&target, state, sizeof(dvar_t));
	for (U *field : {(U *)&target.name, (U *)&target.current, (U *)&target.latched, (U *)&target.reset})
		if (*field & 1)  // a string: an offset into the shared buffer
			*field = (U)(strings + ((*field >> 1) & 0x7FF0));
	cheats = {};
	cheats.current.enabled = how & 1;
	dvar_t *cheatsDvar = (how & 2) ? &cheats : nullptr;
	slMod = mod;
	explicitType = how & 4;
	explicitFlags = (how >> 3) & 0xFFFF;
	assignNull = how & (1u << 20);
	DvarValue v;
	DvarLimits d;
	std::memcpy(&v, value, 16);
	std::memcpy(&d, domain, 16);
	if (image)
	{
		*(char **)(image + rva[1]) = strings;
		*(dvar_t **)(image + rva[2]) = cheatsDvar;
		using F = void(MS *)(dvar_t *, const char *, dvarType_t, unsigned, const DvarValue *, const DvarLimits *,
		                     const char *);
		reinterpret_cast<F>(image + rva[0])(&target, name, (dvarType_t)type, flags, &v, &d, desc);
	}
	else
	{
		scrMemTreePub.mt_buffer = strings;
		dvar_cheats = cheatsDvar;
		Dvar_Reregister(&target, name, (dvarType_t)type, flags, v, d, desc);
	}
	std::memcpy(cap.dvar, &target, sizeof(dvar_t));
	std::memcpy(out, &cap, sizeof(cap));
}

extern "C" unsigned DvarReregisterSize() { return sizeof(Capture); }
