// qcommon/cm_load.cpp and com_bsp.cpp (CoDMPServer_PC: cm_load.obj, com_bsp.obj), the Store build's functions.
#ifdef T6_STORE
#define T6_SOURCE "qcommon/cm_load.cpp"

#include <stdio.h>
#include <string.h>

#include "client/cl_parse.h"
#include "gfx_d3d/r_store_local.h"
#include "qcommon/qcommon.h"
#include "t6_static.h"

struct ComWorldUse  // ComWorld's first fields
{
	const char *name;
	int isInUse;
};
extern ComWorldUse comWorld;
void Sys_Error(const char *error, ...);
bool Com_IsAddonMap(const char *mapName, const char **pBaseMapName);

struct cmodel_t
{
	unsigned char unknown0[0x58];
};

// 0069BC50  qcommon/cm_load.cpp:372 (1402111D0)
void CM_Unload()
{
	if (cm.isInUse)
		Sys_Error("Cannot unload collision while it is in use");
}

// 006B44D0  qcommon/com_bsp.cpp:90 (1402111F0)
void Com_UnloadWorld()
{
	if (comWorld.isInUse)
		Sys_Error("Cannot unload world while it is in use");
}

// 0069BA00  qcommon/cm_load.cpp:229 (140382F60): the addon's brush models take the map's place, which are copied before
// them
void CM_LoadAddonMapEnts_FastFile(const char *name)
{
	g_addonMapEnts = (AddonMapEnts *)DB_FindXAssetHeader(0x34, name, false, -1);
	if (!g_addonMapEnts || !g_addonMapEnts->numSubModels)
		return;
	memcpy(g_addonMapEnts->cmodels, cm.cmodels, cm.numSubModels * sizeof(cmodel_t));
	cm.cmodels = (cmodel_t *)g_addonMapEnts->cmodels;
	cm.numSubModels = g_addonMapEnts->numSubModels;
}

// 0069BAB0  qcommon/cm_load.cpp:254 (140382FD0). The Store's asks for the addon's prefix itself.
void CM_LoadAddonMapEnts(const char *mapName)
{
	if (!Com_IsAddonMap(mapName, nullptr))
	{
		g_addonMapEnts = nullptr;
		return;
	}
	char mapEntsFileName[64];
	sprintf(mapEntsFileName, Com_SessionMode_IsMode(SESSIONMODE_ZOMBIES) ? "maps/mp/%s.mapents" : "maps/%s.mapents",
		mapName);
	CM_LoadAddonMapEnts_FastFile(mapEntsFileName);
}
#endif
