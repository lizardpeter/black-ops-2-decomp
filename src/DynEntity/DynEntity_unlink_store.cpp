// DynEntity/DynEntity_client.cpp, Store build: a dynamic entity taken out of the world (on its own for the renderer's
// headers). Each comment gives the server's address and line
// and the Store MP's address.
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"

enum DynEntityCollType : int;
void DynEnt_UnlinkEntity(DynEntityCollType collType, unsigned short dynEntId);

struct GfxWorldDpvsPlanes  // only its head
{
	int cellCount;
};
struct GfxWorldDpvsDynamicHead  // name made up: GfxWorldDpvsDynamic, up to its cells' bits
{
	unsigned int dynEntClientWordCount[2];
	unsigned int dynEntClientCount[2];
	unsigned int *dynEntCellBits[2];
};

// 0056B0B0  DynEntity/DynEntity_client.cpp (14022B8B0; R_UnlinkDynEnt inlined: R_UnfilterDynEntFromCells and
// R_UnlinkDynEntFromPrimaryLights)
void DynEntCl_Unlink(unsigned short dynEntId, int drawType)
{
	DynEnt_UnlinkEntity(static_cast<DynEntityCollType>(drawType), dynEntId);

	const GfxWorldDpvsDynamicHead &dpvsDyn = reinterpret_cast<const GfxWorldDpvsDynamicHead &>(store_world->dpvsDyn);
	const unsigned int cellCount = reinterpret_cast<const GfxWorldDpvsPlanes &>(store_world->dpvsPlanes).cellCount;
	unsigned int *cellBits = dpvsDyn.dynEntCellBits[drawType];
	unsigned int word = dynEntId >> 5;
	for (unsigned int i = 0; i < cellCount; ++i)
	{
		cellBits[word] &= ~(0x80000000 >> (dynEntId & 31));
		word += dpvsDyn.dynEntClientWordCount[drawType];
	}
	for (unsigned int light = store_world->sunPrimaryLightIndex + 1; light < store_world->primaryLightCount; ++light)
	{
		const unsigned int first = store_world->sunPrimaryLightIndex + 1;
		const int bit = static_cast<int>((store_world->primaryLightCount - first) * dynEntId - first + light);
		store_world->primaryLightDynEntShadowVis[drawType][bit >> 5] &= ~(1u << (bit & 31));
	}
}
#endif
