// qcommon/files.cpp (CoDMPServer_PC: files.obj), the Store build's functions.
#ifdef T6_STORE
#define T6_SOURCE "qcommon/files.cpp"

#include <string.h>

#include "t6_static.h"
#include "universal/q_shared.h"

extern char fs_mapBaseName[];  // name made up: FS_GetMapBaseName's static "basename"

// 006C57F0  qcommon/files.cpp:1712 (1403AB990): a map's name without its directory and extension. Whatever ends in "bsp"
// counts as having ".d3dbsp"'s seven letters: a shorter name (B0440) is copied with a negative length.
const char *FS_GetMapBaseName(const char *mapname)
{
	if (!I_strnicmp(mapname, "maps/mp/", 8))
		mapname += 8;
	int count = strlen(mapname);
	if (!I_stricmp(mapname + count - 3, "bsp"))
		count -= 7;
	memcpy(fs_mapBaseName, mapname, (size_t)count);
	fs_mapBaseName[count] = '\0';
	for (int i = 0; i < count; ++i)
	{
		if (fs_mapBaseName[i] == '%')
			fs_mapBaseName[i] = '_';
	}
	return fs_mapBaseName;
}
#endif
