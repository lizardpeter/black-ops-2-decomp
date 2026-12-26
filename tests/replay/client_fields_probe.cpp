// Match the Store's GS TLS lookup to the reconstructed thread-local bgs, including the temporary name reference.
#include "bgame/bg_animation_store.h"
#include "bgame/bg_clientfields_store.h"
#include "clientscript/cscr_internal_store.h"
#include <asm/prctl.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <cstring>
#include <strings.h>

#define MS __attribute__((ms_abi))

T6_THREAD bgs_t *bgs;
scrMemTreePub_t scrMemTreePub;

extern "C" bgs_t level_bgs;
bgs_t level_bgs;
int I_stricmp(const char *a, const char *b)
{
	return a ? strcasecmp(a, b) : -1;
}

static unsigned id, releaseOrder;
static const char *name;
static int gets, frees;
static unsigned size;
static RefString *ref;

unsigned int SL_GetStringOfSize(const char *text, unsigned user, unsigned len)
{
	gets += text == name && !user && size == len ? 1 : 100;
	return id;
}
void SL_FreeString(unsigned stringValue, RefString *entry, unsigned len)
{
	if (releaseOrder)
	{
		releaseOrder = releaseOrder * 131 + stringValue;
		return;
	}
	frees += stringValue == (id & 0xFFFF) && entry == ref && len == size ? 1 : 100;
}
extern "C" MS unsigned GetString(const char *text, unsigned user, unsigned len)
{
	return SL_GetStringOfSize(text, user, len);
}
extern "C" MS void FreeString(unsigned stringValue, RefString *entry, unsigned len)
{
	SL_FreeString(stringValue, entry, len);
}

static int Test(unsigned char *entry, bgsClientFields_s &fields)
{
	auto original = reinterpret_cast<clientField_s *(MS *)(int, const char *)>(entry);
	clientField_s field[160] = {};
	for (int i = 0; i < 160; ++i)
		field[i].nameHash = i + 1;
	for (int n = 0; n <= 160; ++n)
	{
		int system = n % 12;
		auto &set = fields.clientFieldSets[system];
		set.numFields = n;
		for (int i = 0; i < n; ++i)
			set.pFields[i] = &field[i];
		for (unsigned j = 0; j < 6; ++j)
		{
			id = (j % 3 == 0 ? 1 : j % 3 == 1 ? n : n + 1) | (j / 3 << 16);
			size = j * 101 + 3;
			char *buffer = scrMemTreePub.mt_buffer + 24 * (id & 0xFFFF);
			ref = reinterpret_cast<RefString *>(buffer);
			memset(buffer + 4, 'x', size - 1);
			buffer[4 + size - 1] = 0;
			name = buffer + 4;
			ref->u.s.byteLen = size;
			ref->u.s.refCount = 1 + j % 2;
			gets = frees = 0;
			auto *expected = original(system, name);
			int remaining = ref->u.s.refCount;
			if (gets != 1 || frees != (remaining == 0))
				return 1;
			ref->u.s.refCount = 1 + j % 2;
			gets = frees = 0;
			if (BG_GetClientField(system, name) != expected || remaining != ref->u.s.refCount ||
			    gets != 1 || frees != (remaining == 0))
				return 2;
		}
	}
	return 0;
}

static int TestNames(unsigned char *lookup, unsigned char *reverse)
{
	auto getSet = reinterpret_cast<int (MS *)(const char *)>(lookup);
	auto getName = reinterpret_cast<const char *(MS *)(int)>(reverse);
	const char *names[] = {nullptr, "", "WORLD", "aCtor", "vehicle", "allplayers", "ALLPLAYERS", "toplayer",
	                       "scriptMover", "HELICOPTER", "Plane", "turret", "missile", "zbarrier", "unknown",
	                       "allplayer", "worlds"};
	for (auto text : names)
		if (getSet(text) != BG_GetClientFieldSetFromSetName(text))
			return 3;
	if (getName)
		for (int i = -1; i <= 12; ++i)
			if (strcmp(getName(i), BG_GetClientFieldSetName(i)))
				return 4;
	return 0;
}

extern "C" MS void *Clear(void *dst, int value, size_t count)
{
	return memset(dst, value, count);
}

static int TestLifetime(unsigned char *version, unsigned char *remove, unsigned char *shutdown)
{
	auto getVersion = reinterpret_cast<unsigned (MS *)(const char *, const char *)>(version);
	auto discard = reinterpret_cast<void (MS *)()>(remove);
	auto close = reinterpret_cast<void (MS *)()>(shutdown);
	bgs->clientFields = nullptr;
	close();
	BG_ShutdownClientFields();

	bgsClientFields_s fields = {};
	bgs->clientFields = &fields;
	clientField_s field[120] = {};
	for (int i = 0; i < 120; ++i)
	{
		auto &set = fields.clientFieldSets[i / 10];
		field[i].nameHash = i + 1;
		field[i].discardOnFinalize = (i % 4 < 2 || i / 10 == 11);
		field[i].version = 0xA0000000u + i;
		set.pFields[set.numFields++] = &field[i];
	}
	name = "test";
	size = 5;
	for (int i = -1; i <= 12; ++i)
	{
		const char *set = BG_GetClientFieldSetName(i);
		for (id = 1; id <= 121; id += 3)
		{
			gets = frees = 0;
			unsigned expected = getVersion(set, name);
			int count = gets;
			gets = 0;
			if (BG_GetClientFieldVersion(set, name) != expected || gets != count || frees)
				return 5;
		}
	}

	// Reuse the same field addresses on both sides so that even the unused tail of the pointer list can be compared.
	bgsClientFields_s before = fields;
	clientField_s saved[120], expected[120];
	memcpy(saved, field, sizeof(saved));
	unsigned short counts[120];
	for (int cleanup = 0; cleanup < 2; ++cleanup)
	{
		bgsClientFields_s after = {};
		unsigned history = 0;
		for (int side = 0; side < 2; ++side)
		{
			memcpy(&fields, &before, sizeof(fields));
			memcpy(field, saved, sizeof(field));
			for (int i = 0; i < 120; ++i)
			{
				auto *entry = reinterpret_cast<RefString *>(scrMemTreePub.mt_buffer + 24 * (i + 1));
				entry->u.s.refCount = 1 + i % 3;
				entry->u.s.byteLen = 2;
				entry->str[0] = 'x';
				entry->str[1] = 0;
			}
			releaseOrder = 1;
			if (cleanup)
				side ? BG_ShutdownClientFields() : close();
			else
				side ? BG_RemoveDiscardedClientFields() : discard();
			if (!side)
			{
				memcpy(&after, &fields, sizeof(after));
				memcpy(expected, field, sizeof(expected));
				history = releaseOrder;
			}
			else if (history != releaseOrder || memcmp(&fields, &after, sizeof(fields)) ||
			         memcmp(field, expected, sizeof(expected)))
				return 6;
			for (int i = 0; i < 120; ++i)
			{
				auto *entry = reinterpret_cast<RefString *>(scrMemTreePub.mt_buffer + 24 * (i + 1));
				if (!side)
					counts[i] = entry->u.s.refCount;
				else if (counts[i] != entry->u.s.refCount)
					return 7;
			}
		}
	}
	return 0;
}

extern "C" int CheckFields(unsigned char *entry, scrMemTreePub_t *tree, unsigned char *lookup, unsigned char *reverse,
                           bgs_t *server, unsigned char *version, unsigned char *remove, unsigned char *shutdown)
{
	static bgs_t game;
	static bgsClientFields_s fields;
	alignas(8) char pool[24 * 162 + 512] = {};
	tree->mt_buffer = scrMemTreePub.mt_buffer = pool;
	bgs = &game;
	bgs->clientFields = &fields;
	void *teb[12] = {}, *block[6] = {}, *slots[] = {block};
	teb[11] = slots;
	*reinterpret_cast<unsigned char *>(&block[1]) = 1;  // TLS already initialized
	block[5] = bgs;
	unsigned long previous;
	if (syscall(SYS_arch_prctl, ARCH_GET_GS, &previous) || syscall(SYS_arch_prctl, ARCH_SET_GS, teb))
		return -1;
	releaseOrder = 0;
	int result = Test(entry, fields);
	if (!result)
		result = TestNames(lookup, reverse);
	if (!result)
		result = TestLifetime(version, remove, shutdown);
	block[5] = server;
	bgs = &level_bgs;
	if (!result)
		result = TestNames(lookup, reverse);
	if (syscall(SYS_arch_prctl, ARCH_SET_GS, previous))
		return -2;
	return result;
}
