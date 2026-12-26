// Store xanim queries. Give the mapped executable and the reconstruction the same assets and record
// each asset lookup. Pointers to names and assets returned directly must agree as well as their contents.
#include "database/db_registry.h"
#include "xanim/xanim_store.h"
#include "xanim/xmodel_store.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

#define MS __attribute__((ms_abi))

int DObjGetContents(const DObj *);
float XModelGetLodOutDist(const XModel *);
XModel *XModelPrecache(const char *, void *(*)(int), void *(*)(int));
const char *XAnimGetAnimDebugName(const XAnim_s *, unsigned int);

namespace
{
XModel models[4];
const char partName[] = "walk";
const char debugName[] = "walk_left";
const char modelName[] = "model";
bool missing;
struct Result
{
	int type, wait, count, allocations;
	bool expectedName, error;
	const void *returned;
	char text[64];
} result;

// The hand viewmodel path passes the same Hunk allocator in both slots.
// Catch unexpected use on both a hit and a miss, even if both versions do it.
void *CountAllocation(int)
{
	++result.allocations;
	return nullptr;
}

void *MS CountOriginalAllocation(int size)
{
	return CountAllocation(size);
}

bool SameResult(const Result &expected)
{
	return result.type == expected.type && result.wait == expected.wait && result.count == expected.count &&
	       result.expectedName == expected.expectedName && result.error == expected.error &&
	       result.returned == expected.returned && !strcmp(result.text, expected.text);
}
}

bool DB_IsXAssetDefault(XAssetType type, const char *name)
{
	++result.count;
	result.type = type;
	result.expectedName = name == partName;
	return missing;
}

XAssetHeader DB_FindXAssetHeader(XAssetType type, const char *name, bool error, int wait)
{
	++result.count;
	result.type = type;
	result.expectedName = name == modelName;
	result.error = error;
	result.wait = wait;
	XAssetHeader header;
	header.data = missing ? nullptr : &models[0];
	return header;
}

char *va(const char *format, ...)
{
	va_list args;
	va_start(args, format);
	vsnprintf(result.text, sizeof(result.text), format, args);
	va_end(args);
	return result.text;
}

extern "C" MS bool Check(XAssetType type, const char *name) { return DB_IsXAssetDefault(type, name); }
extern "C" MS void *Find(XAssetType type, const char *name, bool error, int wait)
{
	return DB_FindXAssetHeader(type, name, error, wait).data;
}
extern "C" MS char *Format(const char *format, size_t arg)
{
	return !strcmp(format, "%i") ? va(format, (int)arg) : va(format, (const char *)arg);
}

extern "C" int RunQueries(unsigned char *base, unsigned int seed)
{
	unsigned int random = seed;
	auto next = [&]() { return random = 1664525u * random + 1013904223u; };
	XModel *ptrs[] = {models, models + 1, models + 2, models + 3};
	PhysGeomList geoms[4][4] = {};
	Collmap maps[4][4] = {};
	DObj obj = {};
	obj.numModels = seed % 5;
	obj.models = ptrs;
	for (int i = 0; i < 4; ++i)
	{
		models[i].contents = next() & next();
		models[i].numCollmaps = next() % 5;
		models[i].collmaps = maps[i];
		for (int j = 0; j < 4; ++j)
		{
			geoms[i][j].contents = next() & next();
			if (next() & 0x100)
				maps[i][j].geomList = &geoms[i][j];
		}
	}
	if (DObjGetContents(&obj) != ((int(MS *)(const DObj *))(base + 0x4A2A50))(&obj))
		return 1;

	models[0].numLods = 1 + seed % 4;
	const float distances[] = {-0.0f, 0.0f, -7.0f, 1.0f, 700.0f, __builtin_nanf("")};
	for (auto &lod : models[0].lodInfo)
		lod.dist = distances[next() % 6];
	float original = ((float(MS *)(const XModel *))(base + 0x4B0D00))(models);
	float rebuilt = XModelGetLodOutDist(models);
	if (memcmp(&original, &rebuilt, sizeof(float)))
		return 2;

	missing = seed & 1;
	result = {};
	using Allocator = void *(MS *)(int);
	using Precache = XModel *(MS *)(const char *, Allocator, Allocator);
	result.returned = reinterpret_cast<Precache>(base + 0x4AF740)(modelName, CountOriginalAllocation, CountOriginalAllocation);
	Result expected = result;
	result = {};
	result.returned = XModelPrecache(modelName, CountAllocation, CountAllocation);
	if (expected.allocations || result.allocations || result.count != 1 || !result.expectedName ||
	    result.type != ASSET_TYPE_XMODEL || !result.error || result.wait != -1 ||
	    result.returned != (missing ? nullptr : &models[0]) || !SameResult(expected))
		return 3;

	struct { XAnim_s anims; XAnimEntry extra[3]; } tree = {};
	unsigned int index = (seed >> 3) % 4;
	XAnimParts parts = {};
	parts.name = partName;
	const char *names[4] = {};
	names[index] = debugName;
	tree.anims.debugAnimNames = (seed & 2) ? names : nullptr;
	tree.anims.size = 4;
	XAnimEntry *entry = index ? &tree.extra[index - 1] : tree.anims.entries;
	entry->numAnims = (seed & 4) ? 2 : 0;
	if (!entry->numAnims)
		entry->parts = &parts;
	result = {};
	result.returned = ((const char *(MS *)(const XAnim_s *, unsigned int))(base + 0x4A7670))(&tree.anims, index);
	expected = result;
	result = {};
	result.returned = XAnimGetAnimDebugName(&tree.anims, index);
	return SameResult(expected) ? 0 : 4;
}
