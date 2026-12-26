// Store MP DDL buffers. Both sides use the same small database and stop at the converter's structure traversal.
#include "database/db_registry.h"
#include "ddl/ddl_state.h"
#include "qcommon/qcommon.h"
#include "universal/dvar.h"

#include <asm/prctl.h>
#include <cassert>
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <sys/syscall.h>
#include <unistd.h>

#define MS __attribute__((ms_abi))

unsigned char g_largeLocalBuf[0x80000];
int g_largeLocalPos, g_largeLocalRightPos;
const dvar_t *tu3_resetStatsOnFailedValidate;

namespace
{
struct Capture
{
	unsigned char a[160], b[160];
	int result, files, converted, required, ticks, pos, right;
} *out;
ddlStructDef_t structure;
ddlDef_t defs[4], current;
ddlRoot_t root;
bool mainThread;
unsigned char teb[0x100], tls[0x100];
void *slots[] = {tls};
unsigned long previousGS;
}

bool Sys_IsMainThread() { return mainThread; }
int Sys_Milliseconds() { return ++out->ticks; }
bool Dvar_GetBool(const dvar_t *d)
{
	return d && (d->type == DVAR_TYPE_BOOL ? d->current.enabled : std::atoi(d->current.string) != 0);
}

XAssetHeader DB_FindXAssetHeader(XAssetType type, const char *name, bool error, int wait)
{
	assert(type == ASSET_TYPE_DDL && error && wait == -1);
	out->files = out->files * 10 + (*name - '0');
	XAssetHeader asset;
	asset.data = *name == '1' ? &root : nullptr;
	return asset;
}

void DDL_Converter_TraverseStruct(const ddlStructDef_t *def, const ddlState_t *a, const ddlState_t *b,
                                  unsigned char *src, unsigned char *dest)
{
	assert(def == &structure && b->ddl == &current && src == out->a);
	assert(!a->member && !b->member && !a->absoluteOffset && !b->absoluteOffset);
	assert(a->arrayIndex == -1 && b->arrayIndex == -1);
	out->converted = 1 + (int)(a->ddl - defs);
	dest[50] = src[51];
	src[8] ^= 2;
}

void Com_Error(errorParm_t code, const char *fmt, ...)
{
	assert(code == ERR_DROP && std::strstr(fmt, "not large enough"));
	va_list args;
	va_start(args, fmt);
	out->required = va_arg(args, int);
	va_end(args);
}

extern "C" MS XAssetHeader Find(XAssetType type, const char *name, bool error, int wait)
{
	return DB_FindXAssetHeader(type, name, error, wait);
}
extern "C" MS void Traverse(const ddlStructDef_t *def, const ddlState_t *a, const ddlState_t *b,
                            unsigned char *src, unsigned char *dest)
{
	DDL_Converter_TraverseStruct(def, a, b, src, dest);
}
extern "C" MS void Error(errorParm_t code, const char *fmt, int required) { Com_Error(code, fmt, required); }
extern "C" MS int Clock() { return Sys_Milliseconds(); }
extern "C" MS int Parse(const char *s) { return std::atoi(s); }
extern "C" MS void *Clear(void *p, int c, size_t n) { return std::memset(p, c, n); }
extern "C" MS void *Copy(void *p, const void *q, size_t n) { return std::memcpy(p, q, n); }

extern "C" unsigned DDLSize() { return sizeof(Capture); }

extern "C" int DDLThread(int init)
{
	if (!init)
		return syscall(SYS_arch_prctl, ARCH_SET_GS, previousGS);
	if (syscall(SYS_arch_prctl, ARCH_GET_GS, &previousGS))
		return -1;
	*reinterpret_cast<void **>(teb + 0x58) = slots;
	*reinterpret_cast<int *>(tls + 0x3C) = 7;
	return syscall(SYS_arch_prctl, ARCH_SET_GS, teb);
}

extern "C" void DDLRun(unsigned char *image, unsigned rva, unsigned seed, Capture *capture)
{
	out = capture;
	*out = {};
	auto *a = out->a, *b = out->b;
	auto pick = [&seed](unsigned n) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) % n; };
	for (unsigned i = 0; i < sizeof(out->a); ++i)
		a[i] = pick(256), b[i] = pick(256);

	if (rva == 0x51EC60 || rva == 0x51F240)
	{
		const int widths[] = {0, 1, 7, 8, 16, 31, 32, 33, 63, 64, 71};
		ddlMemberDef_t m = {}, n = {};
		const int bits = widths[pick(11)];
		m.arraySize = 1 + pick(5);
		n.arraySize = pick(3) ? m.arraySize : 1 + pick(5);
		m.size = bits * m.arraySize;
		n.size = (bits + (pick(10) == 0)) * n.arraySize;
		m.type = pick(10);
		n.type = pick(10) ? m.type : m.type + 1;
		n.externalIndex = pick(10) == 0;
		ddlState_t s = {}, t = {};
		s.member = &m;
		t.member = &n;
		s.ddl = &current;
		t.ddl = pick(8) ? &current : defs;
		s.arrayIndex = pick(2) ? -1 : 0;
		t.arrayIndex = pick(2) ? -1 : 0;
		s.absoluteOffset = pick(80);
		t.absoluteOffset = pick(80);
		if (pick(3) == 0)
			b = a;
		if (rva == 0x51EC60)
		{
			using Fn = int(MS *)(ddlState_t *, ddlState_t *, unsigned char *, unsigned char *);
			out->result = image ? Fn(image + rva)(&s, &t, a, b) : DDL_BitwiseCopy(&s, &t, a, b);
		}
		else
		{
			if (pick(2))
			{
				t.absoluteOffset = s.absoluteOffset;
				memcpy(out->b, a, sizeof(out->a));
				if (pick(2) && bits)
				{
					int last = t.absoluteOffset + (s.arrayIndex == -1 ? m.size : bits) - 1;
					out->b[48 + last / 8] ^= 1 << (last % 8);
				}
			}
			if (!pick(10))
				t.absoluteOffset = -1;
			using Fn = int(MS *)(ddlState_t *, unsigned char *, ddlState_t *, unsigned char *);
			out->result = image ? Fn(image + rva)(&s, a, &t, b) : DDL_AreStateValuesSame(&s, a, &t, b);
		}
		return;
	}

	const int versions[] = {4, 9, 2, 9};
	for (int i = 0; i < 4; ++i)
	{
		defs[i].version = versions[i];
		defs[i].structList = &structure;
		defs[i].next = i == 3 ? nullptr : &defs[i + 1];
	}
	root.ddlDef = pick(6) ? defs : nullptr;
	const char *name = pick(3) ? "1" : "2";
	const int version = pick(11);
	if (rva == 0x51E680)
	{
		using Fn = ddlDef_t *(MS *)(const char *, int);
		const auto *d = image ? Fn(image + rva)(name, version) : DDL_LoadAssetWithVersion(name, version);
		out->result = d ? 1 + (int)(d - defs) : 0;
		return;
	}

	current.version = pick(3) ? 2 : 0x12345678;
	current.size = pick(250);
	const int len = 52 + pick(59);
	a[4] = a[5] = a[6] = 0;
	a[7] = pick(3) ? version : 2;
	a[10] = 0;
	a[11] = pick(4) ? 2 : 1;
	mainThread = pick(2);
	dvar_t reset = {};
	reset.type = pick(2) ? DVAR_TYPE_BOOL : DVAR_TYPE_STRING;
	if (reset.type == DVAR_TYPE_BOOL)
		reset.current.enabled = pick(2);
	else
		reset.current.string = pick(2) ? "0" : "-3";
	tu3_resetStatsOnFailedValidate = pick(3) ? &reset : nullptr;
	int &pos = image ? *reinterpret_cast<int *>(image + 0x41B24F8) : g_largeLocalPos;
	int &right = image ? *reinterpret_cast<int *>(image + 0xA63A58) : g_largeLocalRightPos;
	pos = 32;
	right = 0x80000;
	if (image)
	{
		*reinterpret_cast<int *>(image + 0x406FBF0) = mainThread ? 7 : 8;
		*reinterpret_cast<int *>(image + 0x449E974) = 1;
		*reinterpret_cast<const dvar_t **>(image + 0x25A1EC0) = tu3_resetStatsOnFailedValidate;
	}

	if (rva == 0x51EBA0)
	{
		auto *ddl = pick(5) ? &current : nullptr;
		using Fn = void(MS *)(unsigned char *, int, const ddlDef_t *);
		image ? Fn(image + rva)(a, len, ddl) : DDL_ResetAndAssociateBuffer(a, len, ddl);
	}
	else if (rva == 0x51E6F0)
	{
		using Fn = int(MS *)(unsigned char *, const ddlDef_t *, const char *, unsigned char *, int);
		out->result = image ? Fn(image + rva)(a, &current, name, b, len) : DDL_FixBufferVersion(a, &current, name, b, len);
	}
	else
	{
		const char *names[] = {nullptr, "", "1", "2"};
		name = names[pick(4)];
		const char *archive = names[pick(4)];
		using Fn = int(MS *)(unsigned char *, int, const ddlDef_t *, const char *, const char *);
		auto fn = rva == 0x51E810 ? DDL_ValidateHeader :
		          rva == 0x51EA00 ? DDL_AssociateBufferNonDestructive : DDL_AssociateBuffer;
		out->result = image ? Fn(image + rva)(a, len, &current, name, archive) : fn(a, len, &current, name, archive);
	}
	out->pos = pos;
	out->right = right;
}
