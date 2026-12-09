// lui/lui_cod_fileio.cpp (the Xbox 360 client's LUI_CoD_FileIO.obj; the dedicated server has no LUI)
//
// LUI's Lua scripts are raw files in the fastfiles: package.path is "ui_mp/?.lua; ui/?.lua;", and the loader
// (luaL_loadfile, 14069B5A0) takes the file through LUI_CoD_GetRawFile and reads it with LUI_CoD_FFReader.
#define T6_SOURCE "lui/lui_cod_fileio.cpp"

#include "database/db_registry.h"

#include <ctype.h>
#include <string.h>

// Store MP 1406B1680, ZM 1406AED70 (Xbox 360 82A4CCD8; a static there). The file's name lowercased, looked up without
// waiting or an error. The copy has no length check: a name of 1024 characters or more runs past the stack buffer
// (B0052; the Xbox 360's buffer is 1072 bytes, with no check either).
XAssetHeader LUI_CoD_GetRawFile(const char *filename)
{
	char lowered[1024];
	const size_t len = strlen(filename);
	for (size_t i = 0; i < len; i++)
		lowered[i] = (char)tolower(filename[i]);
	lowered[len] = 0;
	return DB_FindXAssetHeader(ASSET_TYPE_RAWFILE, lowered, false, 0);
}
