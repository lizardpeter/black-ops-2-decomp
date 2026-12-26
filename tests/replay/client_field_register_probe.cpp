// Run each registration against identical TLS state and version callbacks. Compare return pointers,
// allocated and reused fields, set membership, reference acquisition and exact error text.
#include "bgame/bg_animation_store.h"
#include "bgame/bg_clientfields_store.h"
#include <asm/prctl.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#define MS __attribute__((ms_abi))

T6_THREAD bgs_t *bgs;
static bgs_t game;
struct State
{
	bgsClientFields_s system;
	alignas(32) clientField_s existing;
	alignas(32) clientField_s allocated;
	clientField_t *returned;
	unsigned calls;
	unsigned fieldVersion;
	unsigned serverVersion;
	int size;
	int alignment;
	int code;
	char message[256];
};
static State state, expected;
static int seed, systemIndex;
static const char fieldName[] = "test_field";

static void Call(unsigned n) { state.calls = state.calls * 10 + n; }
static bool Allow()
{
	Call(1);
	return seed & 2;
}
static bool CheckServer(unsigned version)
{
	Call(2);
	state.serverVersion = version;
	return !(seed & 4);
}
static bool CheckField(clientField_s *field, unsigned version)
{
	Call(field == &state.existing ? 3 : 0);
	state.fieldVersion = version;
	return !(seed & 8);
}
static MS bool AllowOriginal() { return Allow(); }
static MS bool ServerOriginal(unsigned version) { return CheckServer(version); }
static MS bool FieldOriginal(clientField_s *field, unsigned version) { return CheckField(field, version); }

clientField_s *BG_GetClientField(int system, const char *name)
{
	Call(system == systemIndex && name == fieldName ? 4 : 0);
	return seed & 1 ? &state.existing : nullptr;
}
const char *BG_GetClientFieldSetName(int system)
{
	Call(system == systemIndex ? 5 : 0);
	return "set";
}
void *Hunk_AllocAlign(int size, int alignment)
{
	Call(6);
	state.size = size;
	state.alignment = alignment;
	return seed & 16 ? nullptr : &state.allocated;
}
unsigned SL_GetStringOfSize(const char *name, unsigned user, unsigned len)
{
	Call(name == fieldName && !user && len == sizeof(fieldName) ? 7 : 0);
	return 0x23456;
}
void Com_Error(errorParm_t code, const char *format, ...)
{
	Call(8);
	state.code = code;
	va_list args;
	va_start(args, format);
	vsnprintf(state.message, sizeof(state.message), format, args);
	va_end(args);
}
extern "C" MS clientField_s *Find(int system, const char *name) { return BG_GetClientField(system, name); }
extern "C" MS const char *Name(int system) { return BG_GetClientFieldSetName(system); }
extern "C" MS void *Allocate(int size, int alignment) { return Hunk_AllocAlign(size, alignment); }
extern "C" MS unsigned Intern(const char *name, unsigned user, unsigned n) { return SL_GetStringOfSize(name, user, n); }
extern "C" MS void Failure(errorParm_t code, const char *format, const char *a, const char *b, const char *c)
{
	Com_Error(code, format, a, b, c);
}

using Register = clientField_t *(MS *)(int, const char *, int, unsigned, unsigned, unsigned long long, int, int);
static int Test(Register original)
{
	static const unsigned widths[] = {1, 32, 0, 33, 8, ~0u};
	const int versions[] = {0, -1, 19, -22, 0x7fffffff, static_cast<int>(0x80000000u)};
	for (seed = 0; seed < 1024; ++seed)
	{
		systemIndex = seed % 12;
		int version = versions[(seed / 5) % 6];
		unsigned width = widths[(seed / 7) % 6];
		for (int side = 0; side < 2; ++side)
		{
			auto &api = bgs->clientFieldAPI;
			api.AllowVersionReRegistration = side ? Allow : reinterpret_cast<decltype(&Allow)>(AllowOriginal);
			api.ServerVersionAllowsRegistration = side ? CheckServer : reinterpret_cast<decltype(&CheckServer)>(ServerOriginal);
			api.FieldVersionAllowsRegistration = side ? CheckField : reinterpret_cast<decltype(&CheckField)>(FieldOriginal);
			memset(&state, 0, sizeof(state));
			memset(&state.existing, 0xB7, sizeof(state.existing));
			memset(&state.allocated, 0xA5, sizeof(state.allocated));
			auto &set = state.system.clientFieldSets[systemIndex];
			set.numFields = seed & 32 ? 160 : seed & 64 ? 159 : 3;
			set.pFields[0] = &state.existing;
			state.system.bRegistrationFinished = seed % 11 == 0;
			state.system.highestVersionUsed = 10;
			const unsigned long long callback = 0x12345678000000ULL + seed;
			if (!side)
			{
				state.returned = original(systemIndex, fieldName, version, width, seed % 3, callback, seed, seed + 1);
				memcpy(&expected, &state, sizeof(state));
			}
			else
			{
				state.returned = BG_RegisterClientField(systemIndex, fieldName, version, width, seed % 3, callback, seed, seed + 1);
				if (memcmp(&expected, &state, sizeof(state)))
					return seed + 1;
			}
		}
	}
	return 0;
}

extern "C" int CheckRegister(Register original)
{
	bgs = &game;
	bgs->clientFields = &state.system;
	void *teb[12] = {}, *block[6] = {}, *slots[] = {block};
	teb[11] = slots;
	*reinterpret_cast<unsigned char *>(&block[1]) = 1;
	block[5] = bgs;
	unsigned long previous;
	if (syscall(SYS_arch_prctl, ARCH_GET_GS, &previous) || syscall(SYS_arch_prctl, ARCH_SET_GS, teb))
		return -1;
	int result = Test(original);
	if (syscall(SYS_arch_prctl, ARCH_SET_GS, previous))
		return -2;
	return result;
}
