// universal/surfaceflags.cpp, Store build: the surface types' names.
#pragma once
#ifdef T6_STORE
struct surfaceName_t  // name made up: what a surface type is called, and what the map's compiler makes of it
{
	const char *name;
	unsigned int unknown8[4];
};
static_assert(sizeof(surfaceName_t) == 0x18, "surfaceName_t (Store)");
extern surfaceName_t store_surfaceNames[];  // name made up; the first type, 0, has no entry

// 00791050  universal/surfaceflags.cpp (inlined)
inline const char *Com_SurfaceTypeToName(int surfaceType)
{
	if (surfaceType < 1 || surfaceType > 31)
		return "default";
	return store_surfaceNames[surfaceType - 1].name;
}
#endif
