// Store fastfile entry points. The load-object and fastfile choice has folded away in these callers.
#ifdef T6_STORE
#include "database/db_registry.h"

struct Material;
struct GfxLightDef;
struct FxImpactTable;
struct MenuList;
struct DestructibleDef;
struct PhysPreset;
struct TracerDef;
struct WeaponVariantDef;

void *Hunk_AllocAlign(int size, int alignment);

// 00A2A140 gfx_d3d/r_material.cpp:2211 (14071A4E0). Empty-name fallback is in the callers.
Material *Material_RegisterHandle(const char *name, int /*imageTrack*/, bool errorIfMissing, int waitTime)
{
	return static_cast<Material *>(DB_FindXAssetHeader(ASSET_TYPE_MATERIAL, name, errorIfMissing, waitTime).data);
}

// 00A44A90 gfx_d3d/r_light.cpp:128 (140725760)
GfxLightDef *R_RegisterLightDef(const char *name)
{
	return static_cast<GfxLightDef *>(DB_FindXAssetHeader(ASSET_TYPE_LIGHT_DEF, name, true, -1).data);
}

// 00A0E9A0 gfx_d3d/r_model.cpp:58 (140109920)
void *Hunk_AllocXModelPrecache(int size)
{
	return Hunk_AllocAlign(size, 32);
}

// 0081D240 clientscript/cscr_animtree.cpp:947 (1404A4C40)
void *Hunk_AllocXAnimTreePrecache(int size)
{
	return Hunk_AllocAlign(size, 4);
}

// 00441FE0 cgame/cg_effects_load_obj.cpp:465 (1400DE950). All maps use the unnamed table.
FxImpactTable *CG_RegisterImpactEffects_FastFile(const char * /*mapname*/)
{
	return static_cast<FxImpactTable *>(DB_FindXAssetHeader(ASSET_TYPE_IMPACT_FX, "", true, -1).data);
}

// 0069B950 qcommon/cm_load.cpp:181 (140382E60)
void CM_LoadMapData_FastFile(const char *name)
{
	DB_FindXAssetHeader(ASSET_TYPE_CLIPMAP_PVS, name, true, -1);
}

// 006B52E0 qcommon/com_bsp_load_obj.cpp:652 (140393DE0)
void Com_LoadWorld_FastFile(const char *name)
{
	DB_FindXAssetHeader(ASSET_TYPE_COMWORLD, name, true, -1);
}

// 00737FF0 ui/ui_shared_obj.cpp:4751 (140439D60), also UI_LoadMenu_FastFile.
MenuList *UI_LoadMenus_FastFile(const char *menuFile, int /*imageTrack*/)
{
	return static_cast<MenuList *>(DB_FindXAssetHeader(ASSET_TYPE_MENULIST, menuFile, true, -1).data);
}

// 007C7310 physics/destructible.cpp:3234 (1404BD5D0)
DestructibleDef *DestructibleDefPrecache_FastFile(const char *name)
{
	if (!*name)
		return nullptr;
	return static_cast<DestructibleDef *>(DB_FindXAssetHeader(ASSET_TYPE_DESTRUCTIBLEDEF, name, true, -1).data);
}

// 007FC020 physics/physpreset_load_obj.cpp:193 (1404DB8C0)
PhysPreset *PhysPreset_Register_FastFile(const char *name)
{
	return static_cast<PhysPreset *>(DB_FindXAssetHeader(ASSET_TYPE_PHYSPRESET, name, true, -1).data);
}

// 0080B3B0 tracers/tracer_load_obj.cpp:324 (1404E8F10)
TracerDef *Tracer_Register_FastFile(const char *name)
{
	return static_cast<TracerDef *>(DB_FindXAssetHeader(ASSET_TYPE_TRACER, name, true, -1).data);
}

// 00967A60 bgame/bg_weapons.cpp:8289 (140651A00)
WeaponVariantDef *BG_LoadWeaponVariantDef_FastFile(const char *name)
{
	if (!*name)
		return nullptr;
	return static_cast<WeaponVariantDef *>(DB_FindXAssetHeader(ASSET_TYPE_WEAPON, name, true, -1).data);
}
#endif
