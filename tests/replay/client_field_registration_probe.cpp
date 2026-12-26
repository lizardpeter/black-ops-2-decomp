// Client field order, bit allocation, field hash input and publication at registration time.
#include "bgame/bg_animation_store.h"
#include "bgame/bg_clientfields_store.h"
#include "clientscript/cscr_internal_store.h"
#include <asm/prctl.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>

#define MS __attribute__((ms_abi))
T6_THREAD bgs_t *bgs;
scrMemTreePub_t scrMemTreePub;
static unsigned int dedicatedCalls, errorCount, published;

int I_stricmp(const char *a, const char *b)
{
	int result = strcasecmp(a, b);
	return (result > 0) - (result < 0);
}
bool Com_IsDedicatedServer()
{
	return (++dedicatedCalls & 1) != 0;
}
extern "C" MS bool Dedicated() { return Com_IsDedicatedServer(); }
void Com_Error(errorParm_t code, const char *fmt, ...)
{
	errorCount += code == ERR_DROP && !strcmp(fmt, "Re-finalization of clientfield registration not allowed.") ? 1 : 100;
}
extern "C" MS void Failure(errorParm_t code, const char *fmt) { Com_Error(code, fmt); }

// The original checksum function is shared by several subsystems. Feed both sides the same stand-in.
unsigned int LUI_ChecksumContinue(const char *data, int length, unsigned int hash)
{
	for (int i = 0; i < length; ++i)
		hash = hash * 33 + static_cast<unsigned char>(data[i]);
	return hash * 17 + length;
}
extern "C" MS unsigned int Continue(const char *data, int length, unsigned int hash)
{
	return LUI_ChecksumContinue(data, length, hash);
}
using Compare = int (MS *)(const void *, const void *);
static Compare compareFields;
static int CompareNative(const void *a, const void *b) { return compareFields(a, b); }
extern "C" MS void Sort(void *base, size_t count, size_t size, Compare compare)
{
	compareFields = compare;
	qsort(base, count, size, CompareNative);
}
static void Publish(unsigned int hash) { published = hash; }
static MS void PublishOriginal(unsigned int hash) { Publish(hash); }

struct State
{
	bgsClientFields_s system;
	clientField_s fields[12][8];
	clientFieldNetfield_s net[12][8];
	unsigned int callback, calls, errors;
};

static int Test(unsigned char *entry, unsigned char *order, unsigned char *hash)
{
	auto original = reinterpret_cast<void (MS *)()>(entry);
	auto comparator = reinterpret_cast<Compare>(order);
	auto checksum = reinterpret_cast<unsigned (MS *)(bgsClientFields_s *)>(hash);
	static State context, initial, expected;
	memset(&context, 0, sizeof(context));
	bgs->clientFields = &context.system;
	for (int i = 0; i < 12; ++i)
	{
		auto &set = context.system.clientFieldSets[i];
		set.numNetFields = 8;
		set.pNetFields = context.net[i];
		for (int j = 0; j < 8; ++j)
		{
			auto &field = context.fields[i][j];
			set.pFields[j] = &field;
			field.nameHash = i * 8 + j + 1;
			auto *text = scrMemTreePub.mt_buffer + field.nameHash * 24 + 4;
			snprintf(text, 20, "%c_field_%d", (j & 1 ? 'A' : 'a') + (7 - j), i);
			field.fieldType = (i + j) % 3;
			field.floatMin = -(i + 0.25f);
			field.floatMax = j + 0.5f;
			context.net[i][j].netFieldOffset = i * 64 + j * 4;
			for (int k = 0; k <= j; ++k)
				if (comparator(&set.pFields[j], &set.pFields[k]) != BG_SortClientFields(&set.pFields[j], &set.pFields[k]))
					return 1;
		}
	}
	memcpy(&initial, &context, sizeof(initial));
	for (unsigned seed = 0; seed < 96; ++seed)
	{
		for (int side = 0; side < 2; ++side)
		{
			memcpy(&context, &initial, sizeof(context));
			for (int i = 0; i < 12; ++i)
			{
				context.system.clientFieldSets[i].numFields = (seed + i) % 9;
				for (int j = 0; j < 8; ++j)
					context.fields[i][j].numBits = (seed + 11 * i + 19 * j) % 33;
			}
			if (checksum(&context.system) != BG_BuildHashFromClientFieldSystem(&context.system))
				return 2;
			bgs->clientFieldAPI.CompareHashToGameState = seed % 2 ? Publish : nullptr;
			if (!side && seed % 2)
				bgs->clientFieldAPI.CompareHashToGameState = reinterpret_cast<void (*)(unsigned)>(PublishOriginal);
			dedicatedCalls = published = errorCount = 0;
			// A second finalization must report the error without changing the registration.
			for (int repeat = 0; repeat < 2; ++repeat)
				side ? BG_FinalizeClientFieldRegistration() : original();
			context.calls = dedicatedCalls;
			context.callback = published;
			context.errors = errorCount;
			if (!side)
				memcpy(&expected, &context, sizeof(expected));
			else if (memcmp(&expected, &context, sizeof(expected)))
				return seed + 3;
		}
	}
	return 0;
}

extern "C" int CheckRegistration(unsigned char *entry, unsigned char *order, unsigned char *hash, scrMemTreePub_t *tree)
{
	static bgs_t game;
	char pool[24 * 97] = {};
	scrMemTreePub.mt_buffer = tree->mt_buffer = pool;
	bgs = &game;
	void *teb[12] = {}, *block[6] = {}, *slots[] = {block};
	teb[11] = slots;
	*reinterpret_cast<unsigned char *>(&block[1]) = 1;
	block[5] = bgs;
	unsigned long previous;
	if (syscall(SYS_arch_prctl, ARCH_GET_GS, &previous) || syscall(SYS_arch_prctl, ARCH_SET_GS, teb))
		return -1;
	int result = Test(entry, order, hash);
	if (syscall(SYS_arch_prctl, ARCH_SET_GS, previous))
		return -2;
	return result;
}
