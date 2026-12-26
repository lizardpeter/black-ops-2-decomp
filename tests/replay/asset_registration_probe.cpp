// Record the actual fastfile and hunk calls, including arguments passed through from the caller.
#include "database/db_registry.h"

#define MS __attribute__((ms_abi))

struct Material *Material_RegisterHandle(const char *, int, bool, int);
struct GfxLightDef *R_RegisterLightDef(const char *);
void *Hunk_AllocXModelPrecache(int);
void *Hunk_AllocXAnimTreePrecache(int);
struct FxImpactTable *CG_RegisterImpactEffects_FastFile(const char *);
void CM_LoadMapData_FastFile(const char *);
void Com_LoadWorld_FastFile(const char *);
struct MenuList *UI_LoadMenus_FastFile(const char *, int);
struct DestructibleDef *DestructibleDefPrecache_FastFile(const char *);
struct PhysPreset *PhysPreset_Register_FastFile(const char *);
struct TracerDef *Tracer_Register_FastFile(const char *);
struct WeaponVariantDef *BG_LoadWeaponVariantDef_FastFile(const char *);

namespace
{
struct Result
{
	void *returned;
	int calls, type, wait, size, alignment;
	bool error, sameName, empty;
} result;
const char *input;
void *answer;
}

XAssetHeader DB_FindXAssetHeader(XAssetType type, const char *name, bool error, int wait)
{
	++result.calls;
	result.type = type;
	result.error = error;
	result.wait = wait;
	result.sameName = name == input;
	result.empty = !*name;
	XAssetHeader asset;
	asset.data = answer;
	return asset;
}

void *Hunk_AllocAlign(int size, int alignment)
{
	++result.calls;
	result.size = size;
	result.alignment = alignment;
	return answer;
}

extern "C" MS void *FindAsset(XAssetType type, const char *name, bool error, int wait)
{
	return DB_FindXAssetHeader(type, name, error, wait).data;
}

extern "C" MS void *Allocate(int size, int alignment) { return Hunk_AllocAlign(size, alignment); }

extern "C" bool CheckRegistration(void *original, int op, const char *name, int size, bool error, int wait, bool missing)
{
	input = name;
	answer = missing ? nullptr : &result;
	result = {};
	if (op == 0)
		result.returned = reinterpret_cast<void *(MS *)(const char *, int, bool, int)>(original)(name, size, error, wait);
	else if (op == 2 || op == 3)
		result.returned = reinterpret_cast<void *(MS *)(int)>(original)(size);
	else if (op == 5 || op == 6)
		reinterpret_cast<void(MS *)(const char *)>(original)(name);
	else if (op == 7)
		result.returned = reinterpret_cast<void *(MS *)(const char *, int)>(original)(name, size);
	else
		result.returned = reinterpret_cast<void *(MS *)(const char *)>(original)(name);

	const Result expected = result;
	result = {};
	switch (op)
	{
	case 0: result.returned = Material_RegisterHandle(name, size, error, wait); break;
	case 1: result.returned = R_RegisterLightDef(name); break;
	case 2: result.returned = Hunk_AllocXModelPrecache(size); break;
	case 3: result.returned = Hunk_AllocXAnimTreePrecache(size); break;
	case 4: result.returned = CG_RegisterImpactEffects_FastFile(name); break;
	case 5: CM_LoadMapData_FastFile(name); break;
	case 6: Com_LoadWorld_FastFile(name); break;
	case 7: result.returned = UI_LoadMenus_FastFile(name, size); break;
	case 8: result.returned = DestructibleDefPrecache_FastFile(name); break;
	case 9: result.returned = PhysPreset_Register_FastFile(name); break;
	case 10: result.returned = Tracer_Register_FastFile(name); break;
	case 11: result.returned = BG_LoadWeaponVariantDef_FastFile(name); break;
	default: return false;
	}
	return result.returned == expected.returned && result.calls == expected.calls && result.type == expected.type &&
	       result.error == expected.error && result.wait == expected.wait && result.sameName == expected.sameName &&
	       result.empty == expected.empty && result.size == expected.size && result.alignment == expected.alignment;
}
